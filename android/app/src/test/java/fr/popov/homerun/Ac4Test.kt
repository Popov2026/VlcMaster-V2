package fr.popov.homerun

import org.junit.Assert.assertEquals
import org.junit.Test

/** Erreur de ffmpeg affichée quand le relais AC-4 échoue (↔ Ac4LastFfError de src/ac4.h). */
class Ac4Test {
    @Test fun firstErrorOfLastLaunch() {
        val log = """
=== 2026-12-06 10:00:00  HomeRun Player 3.13 — ffmpeg -i http://a
[in#0 @ 0x7f00] [error] Error opening input: Old launch
=== 2026-12-06 10:01:00  HomeRun Player 3.13 — ffmpeg -i http://b
[tcp @ 0x7b2c] [verbose] Starting connection attempt to 10.0.2.2 port 9
[tcp @ 0x7b2c] [error] Connection to tcp://10.0.2.2:9 failed: Connection refused
[in#0 @ 0x7b00] [error] Error opening input: Connection refused
[fatal] Error opening input file http://10.0.2.2:9/auto/v1.
"""
        assertEquals("Connection to tcp://10.0.2.2:9 failed: Connection refused", Ac4.usefulError(log))
    }

    @Test fun lastUsefulLineWithoutError() {
        val log = """
=== 2026-12-06 10:01:00  HomeRun Player 3.13 — ffmpeg
[h264 @ 0x1] [warning] non-existing PPS 0 referenced
[mpegts @ 0x2] [warning] Packet corrupt (stream = 0, dts = 12)
    Last message repeated 3 times
frame=  250 fps= 25 q=-1.0 size=    1024KiB time=00:00:10.00 bitrate= 838.9kbits/s speed=   1x
[info] Exiting normally, received signal 15.
"""
        assertEquals("Packet corrupt (stream = 0, dts = 12)", Ac4.usefulError(log))
    }

    /** Langues lues dans le journal de ffmpeg (chaîne 106.1 d'un testeur), et piste à convertir. */
    @Test fun languages() {
        val u = "http://10.0.0.2:5004/auto/v106.1"
        val head = """
=== 2026-12-31 12:21:06  HomeRun Player 3.23 — ffmpeg -i $u -map 0:v:0?
[info] Input #0, mpegts, from '$u':
[info]   Program 3
[info]   Stream #0:0[0x31]: Video: hevc (Main), 1 reference frame ([36][0][0][0] / 0x0024), none, 1920x1080
[info]   Stream #0:1[0x32](eng): Audio: ac4 (AC-4 / 0x342D4341), 42294 Hz, 5.1(side), fltp
[info]   Stream #0:2[0x39](eng): Data: bin_data (STPP / 0x50505453)
[info]   Stream #0:3[0x33](spa): Audio: ac4 (AC-4 / 0x342D4341), 42294 Hz, stereo, fltp
"""
        val all = head + "[info] Stream mapping:\n[info]   Stream #0:1 -> #0:1 (ac4 (native) -> ac3 (native))\n" +
            "[info]   Stream #0:1(eng): Audio: ac3, 48000 Hz\n"
        assertEquals(listOf("eng", "spa"), Ac4.parseLangs(all, u))
        assertEquals(emptyList<String>(), Ac4.parseLangs(head, u))            // analyse pas finie
        assertEquals(emptyList<String>(), Ac4.parseLangs(all, u + "0"))       // autre chaîne
        assertEquals(listOf("und"), Ac4.parseLangs("from 'x':\n  Stream #0:1[0x32]: Audio: ac4\nStream mapping", "x"))
        val l = listOf("eng", "spa", "eng")
        assertEquals(0, Ac4.pickTrack(emptyList(), ""))
        assertEquals(-1, Ac4.pickTrack(emptyList(), "spanish"))
        assertEquals(1, Ac4.pickTrack(l, "spanish"))
        assertEquals(2, Ac4.pickTrack(l, "english|2"))
        assertEquals(0, Ac4.pickTrack(l, "french"))
        assertEquals("es", Tracks.code("spanish"))
        assertEquals(null, Tracks.code(""))
    }

    @Test fun causes() {
        val st = """[{"Resource":"tuner0","VctNumber":"105.1","VctName":"X","SignalStrengthPercent":88,"SignalQualityPercent":55,"SymbolQualityPercent":100,"TargetIP":"10.0.0.2"},
            {"Resource":"tuner1","VctNumber":"5.1","SignalStrengthPercent":90},{"Resource":"tuner2"}]"""
        assertEquals("tuner0 (105.1) : signal 88 %, qualité 55 %, symboles 100 %", Ac4.tunerText(st, "105.1"))
        assertEquals("", Ac4.tunerText("[{\"Resource\":\"tuner0\"}]", "1"))
        assertEquals(listOf("[ac4 @ 0x1] [error] bad", "[in#0] [warning] corrupt input packet"),
            Ac4.ffErrors("[info] ok\n[ac4 @ 0x1] [error] bad\r\n[in#0] [warning] corrupt input packet\n"))
    }

    @Test fun plainLinesAndEmpty() {
        assertEquals("", Ac4.usefulError(""))
        assertEquals("", Ac4.usefulError("=== x\n\n   \n"))
        assertEquals("http://x: Invalid data found when processing input",
            Ac4.usefulError("=== x\r\nhttp://x: Invalid data found when processing input\r\n"))
    }
}
