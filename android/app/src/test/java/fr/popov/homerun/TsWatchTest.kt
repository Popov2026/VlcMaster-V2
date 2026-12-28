package fr.popov.homerun

import org.junit.Assert.*
import org.junit.Test

class TsWatchTest {
    private val out = java.io.ByteArrayOutputStream()
    private val ccs = HashMap<Int, Int>()
    private fun pes(pid: Int, id: Int, ms: Long, skip: Int = 0) {
        val p = ByteArray(188) { 0xff.toByte() }
        val c = ((ccs[pid] ?: 0) + skip) and 15; ccs[pid] = (c + 1) and 15
        val t = (ms * 90) and ((1L shl 33) - 1)
        val h = byteArrayOf(0x47, (0x40 or (pid shr 8)).toByte(), pid.toByte(), (0x10 or c).toByte(), 0, 0, 1, id.toByte(), 0, 0,
            0x84.toByte(), 0x80.toByte(), 5, (0x21 or ((t shr 30).toInt() shl 1)).toByte(), (t shr 22).toByte(),
            (((t shr 15).toInt() and 0x7f shl 1) or 1).toByte(), (t shr 7).toByte(), (((t.toInt() and 0x7f) shl 1) or 1).toByte())
        System.arraycopy(h, 0, p, 0, h.size); out.write(p)
    }
    private fun run(w: TsWatch, step: Int = 1000): Boolean {
        val b = out.toByteArray(); out.reset(); var ev = false; var i = 0
        while (i < b.size) { val n = minOf(step, b.size - i); ev = w.feed(b, n, 0, 0, i) || ev; i += n }
        return ev
    }

    @Test fun clean() {
        val l = ArrayList<String>(); val w = TsWatch(true, true) { l += it }
        // passage par la fin des 33 bits de l'horloge
        val t0 = (1L shl 33) / 90 - 500
        for (k in 0 until 100) { pes(0x31, 0xe0, t0 + k * 32L + 900); pes(0x34, 0xbd, t0 + k * 32L) }
        assertFalse(run(w)); assertTrue(l.toString(), l.isEmpty())
        assertTrue(w.summary(3200), w.summary(3200).startsWith("son sans coupure"))
    }
    @Test fun hole() {
        val l = ArrayList<String>(); val w = TsWatch(true, true) { l += it }
        for (k in 0 until 50) if (k !in 20..29) pes(0x34, 0xbd, k * 32L)
        assertTrue(run(w)); assertEquals(1, w.holes); assertEquals(320L, w.holeMs); assertEquals(0, w.lost)
        assertTrue(l.single(), "COUPURE DU SON : 320 ms" in l.single())
    }
    /** Plusieurs trames par paquet, ou découpage irrégulier du décodeur de l'appareil : pas de fausse coupure. */
    @Test fun otherPace() {
        val l = ArrayList<String>(); val w = TsWatch(true, true) { l += it }
        for (k in 0 until 60) if (k != 40) pes(0x34, 0xc0, k * 371L)
        run(w); assertEquals(l.toString(), 1, w.holes); assertEquals(371L, w.holeMs)
        val w2 = TsWatch(true, true) { l += it }
        for (k in 0 until 60) { pes(0x35, 0xbd, k * 33L); pes(0x35, 0xbd, k * 33L + 32) }
        run(w2); assertEquals(0, w2.holes)
    }
    @Test fun soundGone() {
        val l = ArrayList<String>(); val w = TsWatch(false, true) { l += it }
        pes(0x34, 0xbd, 0)
        for (k in 0 until 200) pes(0x31, 0xe0, k * 33L)
        run(w); assertEquals(1, l.count { "SON ABSENT" in it })
    }
    @Test fun lostPackets() {
        val l = ArrayList<String>(); val w = TsWatch(true, false) { l += it }
        pes(0x34, 0xbd, 0); pes(0x34, 0xbd, 32, skip = 3); pes(0x34, 0xbd, 64)
        assertTrue(run(w, 188 * 9)); assertEquals(3, w.lost)
        assertTrue("3 paquet(s)" in w.summary(1))
    }
    @Test fun waitAndFlood() {
        val l = ArrayList<String>(); val w = TsWatch(false, true) { l += it }
        pes(0x34, 0xbd, 0); run(w)
        pes(0x34, 0xbd, 32); val b = out.toByteArray()
        assertTrue(w.feed(b, b.size, 2000, 1500)); assertEquals(1, w.waits)
        out.reset(); for (k in 0 until 100) pes(0x34, 0xbd, 64 + k * 32L + k / 5 * 400L)
        run(w); assertTrue(l.size <= 12); assertTrue("non détaillé" in w.summary(9))
    }
}
