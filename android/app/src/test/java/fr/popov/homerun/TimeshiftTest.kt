package fr.popov.homerun

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.ServerSocket
import java.net.URL
import kotlin.concurrent.thread

/** Pause en différé : le serveur local recopie le flux du tuner et efface ses segments (↔ src/timeshift.h). */
class TimeshiftTest {
    @Test fun relayAndCleanup() {
        val data = ByteArray(3 * 1024 * 1024) { (it * 31 + it / 7).toByte() }
        // faux tuner : un flux de 3 Mo puis fin
        val tuner = ServerSocket(0, 4, InetAddress.getByName("127.0.0.1"))
        thread(isDaemon = true) {
            tuner.accept().use { c ->
                val i = c.getInputStream(); val r = StringBuilder()
                while (!r.endsWith("\r\n\r\n")) r.append(i.read().toChar())
                val o = c.getOutputStream()
                o.write("HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\n\r\n".toByteArray())
                o.write(data); o.flush()
            }
        }
        val dir = File(System.getProperty("java.io.tmpdir"), "ts-test-" + System.nanoTime()).apply { mkdirs() }
        assertTrue(Timeshift.start(dir))
        val u = Timeshift.playUrl("http://127.0.0.1:${tuner.localPort}/auto/v5.1")

        // ancienne adresse (autre génération) : refusée
        val old = u.substringBeforeLast('/') + "/0"
        assertEquals(404, (URL(old).openConnection() as HttpURLConnection).responseCode)

        val c = URL(u).openConnection() as HttpURLConnection
        assertEquals(200, c.responseCode)
        val got = c.inputStream.use { it.readBytes() }
        assertArrayEquals(data, got)
        Thread.sleep(300)
        assertEquals(0, dir.listFiles()!!.size)          // segments effacés une fois lus
        assertEquals("05:12", Timeshift.fmt(312_000))
        assertEquals("1:02:03", Timeshift.fmt(3_723_000))
        tuner.close(); dir.delete()
    }

    private fun packets(from: Int, to: Int, mark: Int): ByteArray {
        val b = ByteArray((to - from) * 188)
        for (i in 0 until to - from) {
            b[i * 188] = 0x47; b[i * 188 + 1] = mark.toByte()
            for (k in 2 until 188) b[i * 188 + k] = ((from + i) * 7 + k).toByte()
        }
        return b
    }

    /** Un seul tuner : lecture du fichier de l'enregistrement en cours, puis le tuner à sa fin, sans trou. */
    @Test fun recordingThenTuner() {
        val tunerData = packets(0, 50, 0xEE)
        val tuner = ServerSocket(0, 4, InetAddress.getByName("127.0.0.1"))
        thread(isDaemon = true) {
            tuner.accept().use { c ->
                val i = c.getInputStream(); val r = StringBuilder()
                while (!r.endsWith("\r\n\r\n")) r.append(i.read().toChar())
                val o = c.getOutputStream()
                o.write("HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\n\r\n".toByteArray())
                o.write(tunerData); o.flush()
            }
        }
        val dir = File(System.getProperty("java.io.tmpdir"), "ts-rec-" + System.nanoTime()).apply { mkdirs() }
        val f = File(dir, "rec.ts")
        val first = packets(0, 5000, 0x11)
        val more = packets(5000, 5100, 0x11)
        f.writeBytes(first)
        val rec = object : Timeshift.RecSource {
            override val file = f
            @Volatile var done = false
            override val alive get() = !done
        }
        thread(isDaemon = true) {                                  // l'enregistrement continue, puis s'arrête
            Thread.sleep(500); f.appendBytes(more); Thread.sleep(500); rec.done = true
        }
        assertTrue(Timeshift.start(File(dir, "seg")))
        val u = Timeshift.playUrl("http://127.0.0.1:${tuner.localPort}/auto/v5", rec)
        val c = URL(u).openConnection() as HttpURLConnection
        assertEquals(200, c.responseCode)
        val got = c.inputStream.use { it.readBytes() }
        val start = 188 * (5000 - 4096)                            // ≈ 0,5 s avant la fin du fichier
        val want = first.copyOfRange(start, first.size) + more + tunerData
        assertEquals("octets reçus (fichier ${first.size - start + more.size} + tuner ${tunerData.size})", want.size, got.size)
        assertArrayEquals(want, got)
        tuner.close(); dir.deleteRecursively()
    }
}
