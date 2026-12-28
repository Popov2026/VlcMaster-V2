package fr.popov.homerun

/**
 * Surveille un flux MPEG-TS relayé et note chaque coupure du son avec ce qui l'explique : trou dans les
 * horodatages du son, son absent alors que l'image continue, paquets perdus, attente sans aucune donnée.
 * Ne change rien au flux.  [now] en ms.  Aucune dépendance à Android (TsWatchTest).    (↔ src/tswatch.h)
 */
class TsWatch(private val packets: Boolean, private val sound: Boolean, private val log: (String) -> Unit) {
    private val carry = ByteArray(188); private var carryN = 0
    private val cc = ByteArray(8192) { -1 }
    private var aPid = -1; private var aPts = -1L; private var vPts = -1L
    private var away = false
    private val gap = LongArray(9); private var gapN = 0        // derniers écarts entre paquets de son (ms)
    private var lines = 0; private var hidden = 0

    /** Depuis le début, pour les tests et le bilan. */
    var holes = 0; private set
    var holeMs = 0L; private set
    var lost = 0; private set
    var waits = 0; private set

    // période du bilan
    private var pT = -1L; private var pMedia = 0L
    private var pHoles = 0; private var pHoleMs = 0L; private var pLost = 0; private var pWaits = 0

    /** Analyse [n] octets ; [waited] = attente (ms) avant leur arrivée.  Vrai si quelque chose d'anormal a été noté. */
    fun feed(b: ByteArray, n: Int, now: Long, waited: Long, off: Int = 0): Boolean {
        val h0 = holes; val l0 = lost; var ev = false
        if (pT < 0) pT = now
        else if (waited >= WAIT) { waits++; ev = true; say("aucune donnée reçue pendant $waited ms") }
        var i = off; val end = off + n
        if (carryN > 0) {
            val k = minOf(188 - carryN, n)
            System.arraycopy(b, i, carry, carryN, k); carryN += k; i += k
            if (carryN < 188) return ev
            carryN = 0; packet(carry, 0)
        }
        while (i < end) {
            if (b[i] != 0x47.toByte()) { i++; continue }
            if (end - i < 188) { carryN = end - i; System.arraycopy(b, i, carry, 0, carryN); break }
            packet(b, i); i += 188
        }
        if (lost > l0) say("${lost - l0} paquet(s) perdu(s) ou abîmé(s) à la réception")
        return ev || holes > h0 || lost > l0
    }

    private fun say(s: String) { if (lines < MAX_LINES) { lines++; log("  ! $s") } else hidden++ }

    private fun packet(b: ByteArray, o: Int) {
        val b1 = b[o + 1].toInt() and 0xff; val b3 = b[o + 3].toInt() and 0xff
        val pid = ((b1 and 0x1f) shl 8) or (b[o + 2].toInt() and 0xff)
        if (pid == 0x1fff) return
        val afc = (b3 shr 4) and 3
        val al = b[o + 4].toInt() and 0xff
        if (packets) {
            if (b1 and 0x80 != 0) { lost++; return }                          // paquet marqué abîmé par le tuner
            if (afc and 1 != 0) {
                val c = b3 and 15; val p = cc[pid].toInt()
                val disc = afc == 3 && al > 0 && b[o + 5].toInt() and 0x80 != 0
                if (p >= 0 && !disc && c != p && c != (p + 1) and 15) lost += (c - p - 1) and 15
                cc[pid] = c.toByte()
            }
        }
        if (!sound || b1 and 0x40 == 0 || afc and 1 == 0) return
        val p = o + 4 + if (afc == 3) al + 1 else 0
        if (p + 14 > o + 188 || b[p].toInt() != 0 || b[p + 1].toInt() != 0 || b[p + 2].toInt() != 1) return
        val id = b[p + 3].toInt() and 0xff
        val video = id in 0xe0..0xef
        if (!video && id != 0xbd && id !in 0xc0..0xdf) return
        if (b[p + 7].toInt() and 0x80 == 0) return
        fun u(k: Int) = b[p + k].toLong() and 0xff
        val pts = ((u(9) shr 1 and 7) shl 30) or (u(10) shl 22) or ((u(11) shr 1) shl 15) or (u(12) shl 7) or (u(13) shr 1)
        if (video) {
            vPts = pts
            if (aPts >= 0 && !away && diff(vPts, aPts) in 3 * 90_000L..60 * 90_000L) {
                away = true; say("SON ABSENT du flux alors que l'image continue")
            }
            return
        }
        if (aPid < 0) aPid = pid
        if (pid != aPid) return
        if (aPts >= 0) {
            val d = diff(pts, aPts)
            if (d < -90_000L / 2 || d > 60 * 90_000L) say("saut de l'horloge du flux : ${d / 90} ms")
            else {
                pMedia += d / 90
                val u = usual()
                gap[gapN % 9] = d / 90; gapN = if (gapN >= 1_000_008) 9 else gapN + 1
                if (u > 0 && d > (u + MORE) * 90) {
                    val ms = d / 90 - u
                    holes++; holeMs += ms
                    say("COUPURE DU SON : $ms ms manquantes dans le flux")
                }
            }
        }
        aPts = pts; away = false
    }

    /** Écart habituel entre deux paquets de son (médiane des derniers, 32 ms au moins) ; 0 = pas encore connu. */
    private fun usual(): Long {
        val n = minOf(gapN, 9)
        return if (n < 4) 0 else maxOf(32L, gap.copyOf(n).also { it.sort() }[n / 2])
    }

    private fun diff(a: Long, b: Long): Long { val d = (a - b) and MASK; return if (d > MASK / 2) d - MASK - 1 else d }

    /** Bilan depuis le précédent (toutes les 30 s environ). */
    fun summary(now: Long): String {
        val s = ArrayList<String>()
        if (sound) {
            s += if (holes == pHoles) "son sans coupure" else "${holes - pHoles} coupure(s) du son, ${holeMs - pHoleMs} ms"
            if (pT >= 0) s += "%.1f s de son en %.1f s".format(java.util.Locale.ROOT, pMedia / 1000.0, (now - pT) / 1000.0)
        }
        if (packets) s += if (lost == pLost) "aucun paquet perdu" else "${lost - pLost} paquet(s) perdu(s)"
        if (waits > pWaits) s += "${waits - pWaits} attente(s) sans donnée"
        if (hidden > 0) s += "$hidden autre(s) incident(s) non détaillé(s)"
        pT = now; pMedia = 0; pHoles = holes; pHoleMs = holeMs; pLost = lost; pWaits = waits; lines = 0; hidden = 0
        return s.joinToString(" ; ")
    }

    companion object {
        private const val MASK = (1L shl 33) - 1
        private const val WAIT = 700L        // ms sans aucune donnée
        private const val MORE = 28L         // ms de plus que l'écart habituel entre deux paquets de son
        private const val MAX_LINES = 12     // par période
    }
}
