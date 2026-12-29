package fr.popov.homerun

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.concurrent.thread

class HwPolicyTest {
    /** Côte à côte : la seconde image prend le décodeur, la principale passe à ffmpeg puis le reprend à la fermeture. */
    @Test fun stolenByPip() {
        val h = HwPolicy()
        val m = h.enter(0, 0) { true }; h.works()
        val p = h.enter(1, 0) { true }
        assertTrue(h.failed(m)); h.leave(m)
        assertFalse(h.ready(0))
        h.leave(p)
        assertTrue(h.pipClosed())
        assertTrue(h.ready(0))
        assertFalse(h.ready(1))                 // ne le reprend plus
        assertFalse(h.pipClosed())
    }

    /** Décodeur refusé à la seconde image : la principale le garde. */
    @Test fun refusedToPip() {
        val h = HwPolicy()
        h.enter(0, 0) { true }; h.works()
        val p = h.enter(1, 0) { true }
        assertTrue(h.failed(p)); h.leave(p)
        assertTrue(h.ready(0)); assertFalse(h.ready(1))
        assertFalse(h.pipClosed())              // rien à relancer
        h.left()
        assertTrue(h.ready(1))
    }

    /** Décodeur qui n'a jamais marché, seul : ffmpeg jusqu'à la fermeture, ou jusqu'au changement du réglage. */
    @Test fun neverWorks() {
        val h = HwPolicy()
        val m = h.enter(0, 0) { true }
        assertFalse(h.failed(m)); h.leave(m)
        assertFalse(h.pipClosed()); h.left()
        assertFalse(h.ready(0)); assertFalse(h.ready(1))
        h.reset()
        assertTrue(h.ready(0))
    }

    /** Zapping : l'ancienne chaîne rend le décodeur avant que la nouvelle l'ouvre. */
    @Test fun waitsForPreviousChannel() {
        val h = HwPolicy()
        val old = h.enter(0, 0) { false }
        var freed = false
        val t = thread { Thread.sleep(150); freed = true; h.leave(old) }
        h.enter(0, 3000) { true }
        assertTrue(freed)
        t.join()
    }

    /** Une chaîne encore regardée ne fait pas attendre ; une ancienne bloquée, pas plus que prévu. */
    @Test fun waitIsBounded() {
        val h = HwPolicy()
        h.enter(0, 0) { true }
        var t = System.nanoTime()
        h.enter(1, 5000) { true }
        assertTrue(System.nanoTime() - t < 1_000_000_000)
        h.enter(0, 0) { false }
        t = System.nanoTime()
        h.enter(0, 200) { true }
        assertTrue(System.nanoTime() - t in 150_000_000..2_000_000_000)
    }
}
