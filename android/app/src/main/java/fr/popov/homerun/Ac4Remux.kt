package fr.popov.homerun

import java.io.ByteArrayOutputStream

/** Décodeur d'une piste AC-4 : reçoit des trames complètes (avec leur en-tête 0xAC40 / 0xAC41), rend du PCM 16 bits. */
interface Ac4Decoder {
    /** Décode une trame ; [pcm] reçoit ce qui est prêt (souvent une trame d'avant) : échantillons entrelacés, voies, instant en µs. */
    fun decode(buf: ByteArray, off: Int, len: Int, ptsUs: Long, pcm: (ShortArray, Int, Long) -> Unit)
    fun close()
}

class Ac4Exception(msg: String) : Exception(msg)
/** Le lecteur a fermé la connexion (zapping, arrêt) : ce n'est pas une panne du décodeur. */
class Ac4Closed : Exception()

/**
 * Flux MPEG-TS d'une chaîne ATSC 3.0 : l'image et le reste passent tels quels, chaque piste AC-4 est décodée
 * par [open] (le décodeur de l'appareil) et remplacée, sous le même PID, par du PCM au format SMPTE 302M, que
 * libVLC sait lire (aucune nouvelle compression).
 *
 * Le décodeur a du retard sur le flux : la suite attend le son correspondant ([marks]), pour que l'image et le
 * son arrivent ensemble à libVLC.  Rien ne sort avant le premier son décodé : en cas d'échec, l'appelant peut
 * encore passer par ffmpeg sur la même connexion.
 *
 * Aucune dépendance à Android : testé sur l'ordinateur (Ac4RemuxTest).
 */
class Ac4Remux(
    private val open: (index: Int) -> Ac4Decoder?,
    private val log: (String) -> Unit,
    private val now: () -> Long,                                  // ms
    private val write: (ByteArray, Int, Int) -> Unit,
) {
    private class Track(val pid: Int, val dec: Ac4Decoder, val main: Boolean) {
        val pes = ByteArrayOutputStream()
        var active = false                                        // PES en cours d'assemblage
        var inCc = -1
        var outCc = 0
        var fed = 0
        var got = false
        var dead = false
        var lastPts = -1L                                         // dernier PTS du flux, déroulé (90 kHz)
        var nextPts = -1L                                         // PTS attendu du prochain son (µs)
    }
    private class Mark(val at: Int, val ptsUs: Long, val t: Long)     // place du son ptsUs dans la file

    private var pmtPid = -1
    private val section = ByteArrayOutputStream()
    private var sectionOn = false
    private var pmtCc = 0
    private var lastPmt: ByteArray? = null
    private var newPmt: ByteArray? = null
    private val tracks = HashMap<Int, Track>()
    private var dropped = emptySet<Int>()
    private val carry = ByteArray(188); private var carryN = 0
    private var firstAt = 0L

    /** File de sortie ; [head] = début de ce qui n'est pas encore écrit. */
    private var q = ByteArray(1 shl 20); private var head = 0; private var tail = 0
    private val marks = ArrayDeque<Mark>()
    private var started = false

    /** Nombre de voies du premier son décodé (0 = rien encore). */
    var channels = 0; private set

    fun feed(b: ByteArray, n: Int) {
        var i = 0
        if (carryN > 0) {
            val k = minOf(188 - carryN, n)
            System.arraycopy(b, 0, carry, carryN, k); carryN += k; i = k
            if (carryN < 188) return
            carryN = 0
            packet(carry, 0)
        }
        while (i < n) {
            if (b[i] != 0x47.toByte()) { i++; continue }              // resynchronisation
            if (n - i < 188) { System.arraycopy(b, i, carry, 0, n - i); carryN = n - i; break }
            packet(b, i); i += 188
        }
        flush()
    }

    fun close() { for (t in tracks.values) runCatching { t.dec.close() }; tracks.clear() }

    // ------------------------------------------------------------------ entrée

    private fun u(b: ByteArray, i: Int) = b[i].toInt() and 0xff

    private fun packet(b: ByteArray, o: Int) {
        val pid = ((u(b, o + 1) and 0x1f) shl 8) or u(b, o + 2)
        val start = u(b, o + 1) and 0x40 != 0
        val afc = (u(b, o + 3) shr 4) and 3
        val off = o + 4 + if (afc and 2 != 0) u(b, o + 4) + 1 else 0
        val len = if (afc and 1 != 0) o + 188 - off else 0
        if (pid == 0) {
            if (start && len > 12 && pmtPid < 0) pat(b, off, len)
            put(b, o, 188); return
        }
        if (pid == pmtPid) { if (len > 0) pmt(b, off, len, start); return }
        if (pid in dropped) return
        val t = tracks[pid] ?: run { put(b, o, 188); return }
        // PCR porté par la piste son (rare) : gardé dans un paquet sans données
        if (afc and 2 != 0 && u(b, o + 4) >= 7 && u(b, o + 5) and 0x10 != 0) {
            val p = ByteArray(188) { 0xff.toByte() }
            p[0] = 0x47; p[1] = (pid shr 8).toByte(); p[2] = pid.toByte()
            p[3] = (0x20 or ((t.outCc - 1) and 15)).toByte(); p[4] = 183.toByte(); p[5] = 0x10
            System.arraycopy(b, o + 6, p, 6, 6)
            put(p, 0, 188)
        }
        if (len <= 0) return
        val cc = u(b, o + 3) and 15
        if (cc == t.inCc) return                                      // paquet répété
        if (t.inCc >= 0 && cc != (t.inCc + 1) and 15) t.active = false  // paquet perdu : trame incomplète abandonnée
        t.inCc = cc
        if (start) { if (t.active) endPes(t); t.pes.reset(); t.active = true }
        if (!t.active) return
        t.pes.write(b, off, len)
        val p = t.pes.size()
        if (p >= 6) {
            val h = if (start && len >= 6) ((u(b, off + 4) shl 8) or u(b, off + 5)) else t.pes.toByteArray().let { (u(it, 4) shl 8) or u(it, 5) }
            if (h != 0 && p >= h + 6) endPes(t)                       // complet : sans attendre le suivant
        }
    }

    private fun pat(b: ByteArray, off: Int, len: Int) {
        val s = off + 1 + u(b, off)
        if (s + 12 > off + len || u(b, s) != 0) return
        val end = minOf(s + 3 + (((u(b, s + 1) and 15) shl 8) or u(b, s + 2)) - 4, off + len)
        var k = s + 8
        while (k + 4 <= end) {
            if ((u(b, k) shl 8) or u(b, k + 1) != 0) { pmtPid = ((u(b, k + 2) and 0x1f) shl 8) or u(b, k + 3); return }
            k += 4
        }
    }

    private fun pmt(b: ByteArray, off: Int, len: Int, start: Boolean) {
        var o = off; var n = len
        if (start) { val skip = 1 + u(b, off); o += skip; n -= skip; section.reset(); sectionOn = true }
        if (!sectionOn || n <= 0) return
        section.write(b, o, n)
        val s = section.toByteArray()
        if (s.size < 3) return
        val total = 3 + (((u(s, 1) and 15) shl 8) or u(s, 2))
        if (s.size < total) return
        sectionOn = false
        if (u(s, 0) != 2 || total < 16) return
        val sec = s.copyOf(total)
        if (lastPmt?.contentEquals(sec) != true) { lastPmt = sec; newPmt = rebuild(sec) }
        section(newPmt!!)
    }

    /** Descripteurs [from, to[ : annoncent-ils de l'AC-4 ?  (ATSC 3.0 converti par le tuner, ou DVB) */
    private fun isAc4(s: ByteArray, from: Int, to: Int): Boolean {
        var d = from
        while (d + 2 <= to) {
            val l = u(s, d + 1)
            if (d + 2 + l > to) break
            if (u(s, d) == 5 && l >= 4 && String(s, d + 2, 4, Charsets.ISO_8859_1) == "AC-4") return true
            if (u(s, d) == 0x7f && l >= 1 && u(s, d + 2) == 0x15) return true
            d += 2 + l
        }
        return false
    }

    private fun rebuild(s: ByteArray): ByteArray {
        val end = s.size - 4
        val o = ByteArrayOutputStream()
        val esAt = 12 + (((u(s, 10) and 15) shl 8) or u(s, 11))
        o.write(s, 0, minOf(esAt, end))
        val seen = HashSet<Int>(); val drop = HashSet<Int>()
        var k = esAt
        while (k + 5 <= end) {
            val pid = ((u(s, k + 1) and 0x1f) shl 8) or u(s, k + 2)
            val dl = ((u(s, k + 3) and 15) shl 8) or u(s, k + 4)
            val dEnd = minOf(k + 5 + dl, end)
            if (!isAc4(s, k + 5, dEnd)) { o.write(s, k, dEnd - k); k = dEnd; continue }
            seen += pid
            val t = tracks[pid] ?: run {
                val main = tracks.isEmpty()
                // deux pistes au plus ; la seconde est facultative (l'appareil peut n'avoir qu'un décodeur)
                val d = if (tracks.size >= 2) null else open(tracks.size)
                if (d == null && main) throw Ac4Exception("décodeur non ouvert")
                d?.let { Track(pid, it, main).also { x -> tracks[pid] = x } }
            }
            if (t == null) { drop += pid; log("  piste AC-4 0x${pid.toString(16)} laissée de côté") }
            else {
                val ds = ByteArrayOutputStream()
                ds.write(byteArrayOf(5, 4)); ds.write("BSSD".toByteArray(Charsets.ISO_8859_1))     // SMPTE 302M
                var d = k + 5
                while (d + 2 <= dEnd) {                                // langue et autres : gardées
                    val l = u(s, d + 1); val tag = u(s, d)
                    if (d + 2 + l > dEnd) break
                    if (tag != 5 && tag != 0x7f) ds.write(s, d, 2 + l)
                    d += 2 + l
                }
                o.write(6); o.write(0xe0 or (pid shr 8)); o.write(pid)
                o.write(0xf0 or (ds.size() shr 8)); o.write(ds.size()); o.write(ds.toByteArray())
            }
            k = dEnd
        }
        for (pid in tracks.keys.toList()) if (pid !in seen) tracks.remove(pid)?.let { runCatching { it.dec.close() } }
        dropped = drop
        if (tracks.isEmpty()) throw Ac4Exception("aucune piste AC-4 annoncée dans le flux")
        val r = o.toByteArray()
        val l = r.size - 3 + 4
        r[1] = ((r[1].toInt() and 0xf0) or (l shr 8)).toByte(); r[2] = l.toByte()
        val c = crc32(r, r.size)
        return r + byteArrayOf((c ushr 24).toByte(), (c ushr 16).toByte(), (c ushr 8).toByte(), c.toByte())
    }

    private fun section(s: ByteArray) {
        val data = ByteArray(1 + s.size); System.arraycopy(s, 0, data, 1, s.size)
        var i = 0
        while (i < data.size) {
            val p = ByteArray(188) { 0xff.toByte() }
            p[0] = 0x47; p[1] = ((if (i == 0) 0x40 else 0) or (pmtPid shr 8)).toByte(); p[2] = pmtPid.toByte()
            p[3] = (0x10 or pmtCc).toByte(); pmtCc = (pmtCc + 1) and 15
            val n = minOf(184, data.size - i)
            System.arraycopy(data, i, p, 4, n); i += n
            put(p, 0, 188)
        }
    }

    // ------------------------------------------------------------------ son

    private fun endPes(t: Track) {
        t.active = false
        if (t.dead) return
        val b = t.pes.toByteArray()
        if (b.size < 9 || u(b, 0) != 0 || u(b, 1) != 0 || u(b, 2) != 1) return
        var pts = -1L
        if (u(b, 7) and 0x80 != 0 && b.size >= 14) {
            val raw = ((u(b, 9).toLong() shr 1 and 7) shl 30) or (u(b, 10).toLong() shl 22) or
                ((u(b, 11).toLong() shr 1) shl 15) or (u(b, 12).toLong() shl 7) or (u(b, 13).toLong() shr 1)
            pts = unwrap(raw, t.lastPts); t.lastPts = pts
        }
        val declared = (u(b, 4) shl 8) or u(b, 5)
        val end = if (declared != 0) minOf(b.size, declared + 6) else b.size
        var i = 9 + u(b, 8)
        while (i + 4 <= end) {
            val n = frameSize(b, i, end)
            if (n <= 0) { i++; continue }
            if (i + n > end) break
            if (pts >= 0) frame(t, b, i, n, pts * 100 / 9)
            i += n
        }
    }

    private fun frame(t: Track, b: ByteArray, off: Int, len: Int, us: Long) {
        if (t.main) {
            if (firstAt == 0L) firstAt = now()
            marks.addLast(Mark(tail, us, now()))
        }
        t.fed++
        try {
            t.dec.decode(b, off, len, us) { s, ch, at -> pcm(t, s, ch, at) }
            if (!t.got && t.fed > 45) throw Ac4Exception("aucun son rendu après ${t.fed} trames")
        } catch (e: Ac4Closed) { throw e
        } catch (e: Exception) {
            if (t.main) throw (e as? Ac4Exception ?: Ac4Exception("${e.javaClass.simpleName} ${e.message ?: ""}".trim()))
            t.dead = true
            log("  seconde piste AC-4 : $e")
        }
    }

    private fun pcm(t: Track, s: ShortArray, ch: Int, at: Long) {
        if (s.isEmpty()) return
        if (ch != 1 && ch != 2 && ch != 4 && ch != 6 && ch != 8) throw Ac4Exception("$ch voies non prises en charge")
        t.got = true
        if (t.main && channels == 0) { channels = ch; started = true }
        // suite exacte du son précédent, sauf saut du flux
        var us = if (t.nextPts >= 0 && Math.abs(at - t.nextPts) < 60_000) t.nextPts else at
        if (t.main) {
            // ce qui précède ce son dans le flux d'abord
            while (marks.isNotEmpty() && marks.first().ptsUs <= at + 1000) { out(marks.first().at); marks.removeFirst() }
        }
        val total = s.size / ch
        var i = 0
        while (i < total) {
            val n = minOf(1536, total - i)         // 8 blocs AES3
            val ts = pesTs(t, pes302(s, i * ch, n, ch, us * 9 / 100))
            if (t.main) write(ts, 0, ts.size) else put(ts, 0, ts.size)
            i += n; us += n * 1_000_000L / 48000
        }
        t.nextPts = (if (t.nextPts >= 0 && Math.abs(at - t.nextPts) < 60_000) t.nextPts else at) + total * 1_000_000L / 48000
    }

    private fun pesTs(t: Track, pes: ByteArray): ByteArray {
        val o = ByteArrayOutputStream(pes.size + pes.size / 40 + 188)
        var i = 0
        while (i < pes.size) {
            val n = minOf(184, pes.size - i)
            val p = ByteArray(188) { 0xff.toByte() }
            p[0] = 0x47; p[1] = ((if (i == 0) 0x40 else 0) or (t.pid shr 8)).toByte(); p[2] = t.pid.toByte()
            val pad = 184 - n
            p[3] = ((if (pad > 0) 0x30 else 0x10) or t.outCc).toByte(); t.outCc = (t.outCc + 1) and 15
            if (pad > 0) { p[4] = (pad - 1).toByte(); if (pad > 1) p[5] = 0 }
            System.arraycopy(pes, i, p, 4 + pad, n); i += n
            o.write(p, 0, 188)
        }
        return o.toByteArray()
    }

    // ------------------------------------------------------------------ file de sortie

    private fun put(b: ByteArray, off: Int, n: Int) {
        if (tail + n > q.size) {
            val used = tail - head
            val dst = if (used + n > q.size / 2) ByteArray(q.size * 2) else q
            System.arraycopy(q, head, dst, 0, used); q = dst
            if (head > 0) { val m = marks.map { Mark(it.at - head, it.ptsUs, it.t) }; marks.clear(); marks.addAll(m) }
            head = 0; tail = used
        }
        System.arraycopy(b, off, q, tail, n); tail += n
    }

    /** Écrit la file jusqu'à [to]. */
    private fun out(to: Int) { if (to > head) { write(q, head, to - head); head = to } }

    private fun flush() {
        if (!started) {
            if (firstAt != 0L && now() - firstAt > 5000) throw Ac4Exception("aucun son décodé en 5 s")
            if (tail - head > 48 shl 20) throw Ac4Exception("aucun son décodé dans les premiers Mo du flux")
            return
        }
        // son trop en retard (trame abîmée…) : la suite passe sans lui
        while (marks.isNotEmpty() && (now() - marks.first().t > 800 || tail - marks.first().at > 12 shl 20)) { out(marks.first().at); marks.removeFirst() }
        out(marks.firstOrNull()?.at ?: tail)
    }

    companion object {
        /** Taille de la trame AC-4 qui commence en [i] (en-tête et CRC compris), ou 0. */
        fun frameSize(b: ByteArray, i: Int, end: Int): Int {
            fun u(k: Int) = b[k].toInt() and 0xff
            if (i + 4 > end || u(i) != 0xac || (u(i + 1) != 0x40 && u(i + 1) != 0x41)) return 0
            var n = (u(i + 2) shl 8) or u(i + 3); var h = 4
            if (n == 0xffff) { if (i + 7 > end) return 0; n = (u(i + 4) shl 16) or (u(i + 5) shl 8) or u(i + 6); h = 7 }
            if (n == 0) return 0
            return n + h + if (u(i + 1) == 0x41) 2 else 0
        }

        private const val WRAP = 1L shl 33
        /** PTS de 33 bits déroulé au plus près du précédent. */
        fun unwrap(raw: Long, last: Long): Long {
            if (last < 0) return raw
            var v = last - Math.floorMod(last, WRAP) + raw
            if (v - last > WRAP / 2) v -= WRAP else if (last - v > WRAP / 2) v += WRAP
            return if (v < 0) raw else v
        }

        private val REV = IntArray(256) { Integer.reverse(it) ushr 24 }

        /** PES contenant [n] échantillons par voie en SMPTE 302M 16 bits ; la mono est doublée. */
        fun pes302(s: ShortArray, off: Int, n: Int, ch: Int, pts90: Long): ByteArray {
            val och = if (ch == 1) 2 else ch
            val data = n * och / 2 * 5
            val o = ByteArray(14 + 4 + data)
            val len = o.size - 6
            o[2] = 1; o[3] = 0xbd.toByte(); o[4] = (len shr 8).toByte(); o[5] = len.toByte()
            o[6] = 0x84.toByte(); o[7] = 0x80.toByte(); o[8] = 5
            val p = Math.floorMod(pts90, WRAP)
            o[9] = (0x21 or ((p shr 30).toInt() and 7 shl 1)).toByte(); o[10] = (p shr 22).toByte()
            o[11] = (((p shr 15).toInt() and 0x7f shl 1) or 1).toByte(); o[12] = (p shr 7).toByte()
            o[13] = (((p.toInt() and 0x7f) shl 1) or 1).toByte()
            o[14] = (data shr 8).toByte(); o[15] = data.toByte(); o[16] = ((och / 2 - 1) shl 6).toByte(); o[17] = 0
            var w = 18
            for (i in 0 until n) {
                val v = if (i % 192 == 0) 0x10 else 0                  // début de bloc AES3
                var c = 0
                while (c < och) {
                    val a = s[off + i * ch + if (ch == 1) 0 else c].toInt() and 0xffff
                    val b = s[off + i * ch + if (ch == 1) 0 else c + 1].toInt() and 0xffff
                    o[w] = REV[a and 0xff].toByte(); o[w + 1] = REV[a shr 8].toByte()
                    o[w + 2] = (REV[(b and 0x0f) shl 4] or v).toByte()
                    o[w + 3] = REV[(b shr 4) and 0xff].toByte(); o[w + 4] = REV[b shr 12].toByte()
                    w += 5; c += 2
                }
            }
            return o
        }

        fun crc32(b: ByteArray, n: Int): Int {
            var c = -1
            for (i in 0 until n) {
                c = c xor ((b[i].toInt() and 0xff) shl 24)
                repeat(8) { c = if (c < 0) (c shl 1) xor 0x04c11db7 else c shl 1 }
            }
            return c
        }
    }
}
