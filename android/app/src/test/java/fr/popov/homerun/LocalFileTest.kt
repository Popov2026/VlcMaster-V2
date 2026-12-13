package fr.popov.homerun

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File

/** Playlist lue dans un fichier de l'appareil. */
class LocalFileTest {
    @Test fun names() {
        assertTrue(Prefs.isFile("content://com.android.externalstorage.documents/document/primary%3ADownload%2Ftv.m3u"))
        assertTrue(Prefs.isFile("/sdcard/tv.m3u"))
        assertFalse(Prefs.isFile("http://192.168.1.90/lineup.m3u"))
        assertEquals("tv été+.m3u", Prefs.fileName("content://x/document/primary%3ADownload%2Ftv%20%C3%A9t%C3%A9+.m3u"))
        assertEquals("tv.m3u", Prefs.fileName("content://x/document/primary%3Atv.m3u"))
    }

    @Test fun encodings() {
        val m = "#EXTM3U\n#EXTINF:-1,Télé\nhttp://h/1.ts\n"
        assertEquals(m, Playlist.decode(m.toByteArray(Charsets.UTF_8)))
        assertEquals(m, Playlist.decode(("\uFEFF" + m).toByteArray(Charsets.UTF_8)))
        assertEquals(m, Playlist.decode(m.toByteArray(charset("windows-1252"))))
    }

    @Test fun load() {
        val f = File.createTempFile("playlist", ".m3u")
        f.writeText("#EXTM3U\n#EXTINF:-1,Une\nhttp://h/1.ts\n#EXTINF:-1,Deux\nhttp://h/2.ts\n")
        assertEquals(listOf("Une", "Deux"), Playlist.loadFull(f.absolutePath.let { if (it.startsWith("/")) it else "file://$it" }).channels.map { it.name })
        f.delete()
    }
}
