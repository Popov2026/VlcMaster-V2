package fr.popov.homerun

import org.junit.Assert.*
import org.junit.Test
import java.io.File
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.URL

class LogSendTest {
    private fun tmp(t: String) = File.createTempFile("homerun", ".log").apply { writeText(t); deleteOnExit() }

    @Test fun reunitLesJournaux() {
        val out = tmp("")
        assertFalse(LogSend.build(out, "x", listOf(File("absent"), tmp(""))))
        val a = tmp("première é\nligne deux\nligne trois\n"); val b = tmp("ffmpeg\n")
        assertTrue(LogSend.build(out, "tête", listOf(a, b)))
        val t = out.readText()
        assertTrue(t.startsWith("tête\n${LogSend.MAIL}\n")); assertTrue("première é" in t); assertTrue(t.endsWith("ffmpeg\n"))
        // journal coupé : reprend au début d'une ligne
        assertTrue(LogSend.build(out, "tête", listOf(a), 16))
        val c = out.readText()
        assertTrue(c.endsWith("— fin\nligne trois\n")); assertFalse("deux" in c)
    }

    @Test fun faussesMessageries() {
        assertFalse(LogSend.realMail("com.android.tv.frameworkpackagestubs"))
        assertFalse(LogSend.realMail("com.android.fallback"))
        assertTrue(LogSend.realMail("com.google.android.gm"))
    }

    @Test fun serveurLocal() {
        val f = tmp("contenu é\n")
        val s = LogServer(f, LogServer.page("1 <a>", "2 & b", "sujet é", "corps"), InetAddress.getLoopbackAddress(), 0)
        try {
            fun get(p: String) = (URL(s.url + p).openConnection() as HttpURLConnection)
            val p = get("/").inputStream.bufferedReader().readText()
            assertTrue("1 &lt;a&gt;" in p); assertTrue("mailto:${LogSend.MAIL}?subject=sujet%20%C3%A9&amp;body=corps" in p)
            val c = get("/${LogSend.FILE}")
            assertTrue("attachment" in c.getHeaderField("Content-Disposition")); assertEquals("contenu é\n", c.inputStream.bufferedReader().readText())
            assertEquals(404, get("/../HomeRunPlayer.xml").responseCode)
        } finally { s.close() }
        assertTrue(runCatching { URL(s.url).openStream().close() }.isFailure)
    }
}
