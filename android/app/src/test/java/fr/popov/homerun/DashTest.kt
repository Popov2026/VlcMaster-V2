package fr.popov.homerun

import org.junit.Assert.*
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.io.File

/** Chaînes ATSC 3.0 chiffrées : lineup.json, archive « dashstream », manifeste et choix de la licence. */
class DashTest {
    private fun tar(name: String, data: ByteArray, type: Char = '0', prefix: String = ""): ByteArray {
        val h = ByteArray(512)
        fun put(o: Int, s: String) = s.toByteArray().copyInto(h, o)
        put(0, name); put(100, "0000644\u0000"); put(124, "%011o ".format(data.size)); put(136, "00000000000 ")
        h[156] = type.code.toByte(); put(257, "ustar\u000000"); put(345, prefix); put(148, "        ")
        put(148, "%06o\u0000 ".format(h.sumOf { it.toInt() and 0xFF }))
        val o = ByteArrayOutputStream()
        o.write(h); o.write(data); o.write(ByteArray((512 - data.size % 512) % 512))
        return o.toByteArray()
    }
    private val mpd = "<?xml version=\"1.0\"?><MPD type=\"dynamic\" profiles=\"x\"><Period/></MPD>"

    @Test fun archive() {
        val dir = File(System.getProperty("java.io.tmpdir"), "dash-" + System.nanoTime()).apply { mkdirs() }
        val seg = ByteArray(300_000) { (it * 7).toByte() }
        val o = ByteArrayOutputStream()
        o.write(tar("./video/", ByteArray(0), '5'))
        o.write(tar("video/init.mp4", byteArrayOf(1, 2, 3)))
        o.write(tar("1.m4s", seg, prefix = "video"))
        o.write(ByteArray(512) { 0x55 })                          // bloc abîmé : on repart sur l'en-tête suivant
        o.write(ByteArray(1024))                                  // fin d'archive au milieu du flux
        o.write(tar("manifest.mpd", mpd.toByteArray()))
        o.write(tar("video/2.m4s", ByteArray(512) { 9 }))         // taille multiple de 512 : pas de bourrage
        o.write(tar("video/init.mp4", byteArrayOf(4, 5, 6)))
        val s = DashStream("", dir)
        s.read(o.toByteArray().inputStream())
        assertEquals("manifest.mpd", s.waitManifest(10))
        fun get(n: String) = s.open(n).let { (i, size) -> i.use { it.readBytes() }.also { assertEquals(size, it.size.toLong()) } }
        assertArrayEquals(seg, get("video/1.m4s"))
        assertArrayEquals(ByteArray(512) { 9 }, get("video/2.m4s"))
        assertArrayEquals(byteArrayOf(4, 5, 6), get("video/init.mp4"))   // le dernier reçu
        assertArrayEquals(byteArrayOf(4, 5, 6), get("ailleurs/init.mp4"))  // manifeste rangé dans un autre dossier
        assertTrue(get("manifest.mpd").toString(Charsets.UTF_8).contains("<MPD type=\"dynamic\" profiles=\"x\" minimumUpdatePeriod=\"PT1S\">"))
        assertEquals(1, dir.listFiles()!!.size)                   // seul le gros segment est sur le disque
        s.close(); dir.deleteRecursively()
    }

    @Test fun truncated() {
        val s = DashStream("", File("."))
        s.read(tar("a.mp4", ByteArray(2000)).copyOf(1500).inputStream())
        assertEquals("", s.waitManifest(1))
    }

    @Test fun manifestAndLicense() {
        assertEquals(mpd, mpd.replace("dynamic", "static").let { DashStream.patch(it) }.replace("static", "dynamic"))
        val m = "<ContentProtection><x>file://atsc_group2_profile2.lic</x></ContentProtection>"
        assertTrue(DashStream.encrypted(m)); assertFalse(DashStream.encrypted(mpd))
        assertEquals("group2_profile2", DashStream.group(m))
        for (n in listOf("atsc_group2_profile2", "atscksid_group2_profile2", "atscksid_atsc_group2_profile2", "atscksid_atsc3_group2_profile2"))
            assertEquals(n, String(AtscDrm.pick(listOf("ksid1234".toByteArray(), "atsc_group2_profile1".toByteArray(), "atsc_group2_profile22".toByteArray(), n.toByteArray()), "group2_profile2")!!))
        assertNull(AtscDrm.pick(emptyList(), "group2_profile2"))
        assertNull(AtscDrm.pick(null, null))
        assertEquals("atsc_group2_profile2", String(AtscDrm.pick(null, "group2_profile2")!!))
    }

    /** Ordre des appels à Widevine : session, licence restaurée, puis réponse vide tolérée. */
    @Test fun drmSession() {
        val calls = ArrayList<String>()
        val fake = java.lang.reflect.Proxy.newProxyInstance(javaClass.classLoader, arrayOf(androidx.media3.exoplayer.drm.ExoMediaDrm::class.java)) { _, m, a ->
            calls += m.name + if (m.name == "restoreKeys") ":" + String(a[1] as ByteArray) else ""
            when (m.name) {
                "openSession" -> byteArrayOf(7)
                "provideKeyResponse" -> throw IllegalArgumentException("vide")
                else -> null
            }
        } as androidx.media3.exoplayer.drm.ExoMediaDrm
        val d = AtscDrm.Atsc(fake, "atsc_group2_profile2".toByteArray())
        assertArrayEquals(byteArrayOf(7), d.openSession())
        assertNull(d.provideKeyResponse(byteArrayOf(7), ByteArray(0)))
        d.removeOfflineLicense(byteArrayOf(1))
        assertEquals(listOf("openSession", "restoreKeys:atsc_group2_profile2", "provideKeyResponse"), calls)
        assertThrows(IllegalArgumentException::class.java) { d.provideKeyResponse(byteArrayOf(7), byteArrayOf(1)) }
    }

    @Test fun lineup() {
        val l = Playlist.parse("#EXTM3U\n#EXTINF:-1 channel-number=\"5.1\",5.1 KTVU\nhttp://10.0.0.5:5004/auto/v5.1\n" +
            "#EXTINF:-1 channel-number=\"107.1\",107.1 KGO\nhttp://10.0.0.5:5004/auto/v107.1\n")
        val j = """[{"GuideNumber":"5.1","GuideName":"KTVU","URL":"http://hdhr-1.local:5004/auto/v5.1"},
            {"GuideNumber":"105.1","GuideName":"KPIX","DRM":1,"DashStreamURL":"http://hdhr-1.local:5004/auto/v105.1?format=dashstream"},
            {"GuideNumber":"105.2","DashStreamURL":"http://10.0.0.5:5004/auto/v105.2?format=dashstream"},
            {"GuideNumber":"107.1","GuideName":"KGO","URL":"http://x/auto/v107.1","DashStreamURL":"http://x/auto/v107.1?format=dashstream"}]"""
        val r = Playlist.addEncrypted(l, j, "10.0.0.5")
        assertEquals(listOf("5.1", "105.1", "105.2", "107.1"), r.map { it.num })
        assertEquals(listOf(false, true, true, false), r.map { it.drm })
        assertEquals("http://10.0.0.5:5004/auto/v105.1?format=dashstream", r[1].url)
        assertEquals("105.1  🔒 KPIX", r[1].label)
        assertEquals(l[1], r[3])                                  // la version en clair ne change pas
        assertTrue(Playlist.isLineup("http://192.168.1.90/lineup.m3u"))
        assertFalse(Playlist.isLineup("http://iptv.example/list.m3u"))
    }
}
