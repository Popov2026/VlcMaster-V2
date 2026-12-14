package fr.popov.homerun

import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.io.File

/** Remplacement des pistes AC-4 par du PCM dans le flux du tuner (décodeur simulé). */
class Ac4RemuxTest {
    /** Décodeur simulé : une trame = [n] échantillons stéréo, rendus avec [late] trames de retard comme un vrai. */
    private class Fake(val n: Int, val late: Int = 3, val ch: Int = 2) : Ac4Decoder {
        val q = ArrayDeque<Long>(); var frames = 0; var k = 0; var closed = false
        override fun decode(buf: ByteArray, off: Int, len: Int, ptsUs: Long, pcm: (ShortArray, Int, Long) -> Unit) {
            assertEquals(len, Ac4Remux.frameSize(buf, off, off + len)); frames++
            q.addLast(ptsUs)
            if (q.size > late) {
                val s = ShortArray(n * ch) { (8000 * Math.sin((k + it / ch) * 2 * Math.PI * 440 / 48000)).toInt().toShort() }
                k += n; pcm(s, ch, q.removeFirst())
            }
        }
        override fun close() { closed = true }
    }

    private fun pkt(pid: Int, start: Boolean, cc: Int, pl: ByteArray): ByteArray {
        val p = ByteArray(188) { 0xff.toByte() }; val pad = 184 - pl.size
        p[0] = 0x47; p[1] = ((if (start) 0x40 else 0) or (pid shr 8)).toByte(); p[2] = pid.toByte()
        p[3] = ((if (pad > 0) 0x30 else 0x10) or (cc and 15)).toByte()
        if (pad > 0) { p[4] = (pad - 1).toByte(); if (pad > 1) p[5] = 0 }
        pl.copyInto(p, 4 + pad); return p
    }
    private fun hex(s: String) = s.chunked(2).map { it.toInt(16).toByte() }.toByteArray()
    private fun sec(body: ByteArray): ByteArray {
        val c = Ac4Remux.crc32(body, body.size)
        return byteArrayOf(0) + body + byteArrayOf((c ushr 24).toByte(), (c ushr 16).toByte(), (c ushr 8).toByte(), c.toByte())
    }
    private val pat = sec(hex("00b00d0001c100000001e030"))
    // image 0x31 (HEVC), AC-4 0x32 « eng », comme un flux de HDHomeRun
    private val pmt = sec(hex("02b0230001c10000e031f00024e031f00006e032f00c" + "050441432d340a04656e6700"))

    private fun stream(frames: Int, desc: ByteArray = pmt): ByteArray {
        val o = ByteArrayOutputStream()
        o.write(pkt(0, true, 0, pat)); o.write(pkt(0x30, true, 0, desc))
        for (f in 0 until frames) {
            o.write(pkt(0x31, true, f, byteArrayOf(0, 0, 1, 0xe0.toByte(), 0, 0, f.toByte())))
            val fr = byteArrayOf(0xac.toByte(), 0x40, 1, 0x2c) + ByteArray(300) { it.toByte() }
            val pts = 900_000L + f * 3003L
            val pes = byteArrayOf(0, 0, 1, 0xbd.toByte(), ((fr.size + 8) shr 8).toByte(), (fr.size + 8).toByte(), 0x84.toByte(), 0x80.toByte(), 5,
                (0x21 or ((pts shr 30).toInt() shl 1)).toByte(), (pts shr 22).toByte(), (((pts shr 15).toInt() and 127 shl 1) or 1).toByte(),
                (pts shr 7).toByte(), ((pts.toInt() and 127 shl 1) or 1).toByte()) + fr
            o.write(pkt(0x32, true, 2 * f, pes.copyOfRange(0, 184))); o.write(pkt(0x32, false, 2 * f + 1, pes.copyOfRange(184, pes.size)))
        }
        return o.toByteArray()
    }

    private fun run(src: ByteArray, chunk: Int, open: (Int) -> Ac4Decoder?): ByteArray {
        val o = ByteArrayOutputStream(); var t = 1L
        val r = Ac4Remux(open, {}, { t }) { b, off, n -> o.write(b, off, n) }
        var i = 0
        while (i < src.size) { val n = minOf(chunk, src.size - i); r.feed(src.copyOfRange(i, i + n), n); i += n; t++ }
        r.close(); return o.toByteArray()
    }

    private fun u(b: ByteArray, i: Int) = b[i].toInt() and 0xff

    @Test fun replacesAc4ByPcm() {
        val fake = Fake(1601)
        val out = run(stream(40), 777) { if (it == 0) fake else null }       // blocs lus sans rapport avec 188
        assertEquals(0, out.size % 188)
        val cc = HashMap<Int, Int>(); var video = 0; var pes: ByteArrayOutputStream? = null; val all = ArrayList<ByteArray>(); var pm: ByteArray? = null
        for (i in out.indices step 188) {
            assertEquals(0x47, u(out, i))
            val pid = (u(out, i + 1) and 31 shl 8) or u(out, i + 2); val c = u(out, i + 3) and 15
            cc[pid]?.let { assertEquals("continuité du PID $pid", (it + 1) and 15, c) }; cc[pid] = c
            val off = i + 4 + if (u(out, i + 3) and 0x20 != 0) u(out, i + 4) + 1 else 0
            val pl = out.copyOfRange(off, i + 188)
            if (pid == 0x31) { assertEquals(video and 255, u(pl, 6)); video++ }
            if (pid == 0x30) pm = pl
            if (pid == 0x32) { if (u(out, i + 1) and 0x40 != 0) { pes?.let { all += it.toByteArray() }; pes = ByteArrayOutputStream() }; pes!!.write(pl) }
        }
        pes?.let { all += it.toByteArray() }
        assertEquals(40, fake.frames); assertTrue(fake.closed)
        val s = String(pm!!, Charsets.ISO_8859_1); assertTrue("BSSD" in s); assertTrue("AC-4" !in s); assertTrue("eng" in s)
        val l = 3 + ((u(pm!!, 2) and 15 shl 8) or u(pm!!, 3)); assertEquals(0, Ac4Remux.crc32(pm!!.copyOfRange(1, 1 + l), l))
        // 37 trames sorties de 1601 échantillons, chacune en deux PES (1536 + 65), PTS continus depuis celui de la première
        assertEquals(74, all.size); var samples = 0L
        for (p in all) {
            assertEquals(p.size - 6, (u(p, 4) shl 8) or u(p, 5)); assertEquals(p.size - 18, (u(p, 14) shl 8) or u(p, 15))
            val pts = ((u(p, 9).toLong() shr 1 and 7) shl 30) or (u(p, 10).toLong() shl 22) or ((u(p, 11).toLong() shr 1) shl 15) or (u(p, 12).toLong() shl 7) or (u(p, 13).toLong() shr 1)
            assertTrue("PTS", Math.abs(pts - (900_000 + samples * 90000 / 48000)) < 200)
            samples += (p.size - 18) / 5
        }
        assertEquals(37L * 1601, samples)
    }

    @Test fun pcm302RoundTrip() {
        val s = shortArrayOf(0x1234, -2, 0x7fff, Short.MIN_VALUE, 5, -300)
        val p = Ac4Remux.pes302(s, 0, 1, 6, 0)
        fun rev(x: Int) = Integer.reverse(x) ushr 24
        val got = ShortArray(6)
        for (k in 0 until 3) { val w = 18 + 5 * k
            got[2 * k] = (rev(u(p, w)) or (rev(u(p, w + 1)) shl 8)).toShort()
            got[2 * k + 1] = ((rev(u(p, w + 2)) shr 4) or (rev(u(p, w + 3)) shl 4) or (rev(u(p, w + 4)) shl 12)).toShort() }
        assertArrayEquals(s, got); assertEquals(2, u(p, 16) shr 6)
    }

    @Test fun failures() {
        assertThrows(Ac4Exception::class.java) { run(stream(5), 1880) { null } }                     // décodeur refusé
        assertThrows(Ac4Exception::class.java) { run(stream(60), 1880) { Fake(1601, late = 999) } }  // muet
        assertThrows(Ac4Exception::class.java) { run(stream(5), 1880) { Fake(1601, ch = 5) } }
    }

    /** Connexion fermée par le lecteur pendant l'écriture du son : pas une panne du décodeur. */
    @Test fun closedIsNotAFailure() {
        val r = Ac4Remux({ Fake(1601) }, {}, { 1L }) { _, _, _ -> throw Ac4Closed() }
        val b = stream(20)
        assertThrows(Ac4Closed::class.java) { r.feed(b, b.size) }
    }

    @Test fun ptsWrap() {
        val w = 1L shl 33
        assertEquals(w + 10, Ac4Remux.unwrap(10, w - 5)); assertEquals(w - 5, Ac4Remux.unwrap(w - 5, w + 10)); assertEquals(7L, Ac4Remux.unwrap(7, -1))
    }

    /** Vrai enregistrement (hors dépôt) : AC4_SAMPLE=fichier.mpg [AC4_OUT=sortie.ts]. */
    @Test fun realRecording() {
        val f = System.getenv("AC4_SAMPLE")?.let(::File); assumeTrue(f != null && f.isFile)
        val d = ArrayList<Fake>()
        val out = run(f!!.readBytes(), 65536) { Fake(3203).also(d::add) }
        println("pistes ${d.size}, trames ${d.map { it.frames }}, sortie ${out.size}")
        assertEquals(2, d.size); assertTrue(d[0].frames > 100)
        System.getenv("AC4_OUT")?.let { File(it).writeBytes(out) }
    }
}
