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
