#!/usr/bin/env python3
"""Chaînes ATSC 3.0 « dashstream » du faux tuner (fake_tuner.py --dash) : archive TAR sans fin, comme un vrai tuner.

Segments fabriqués une fois avec ffmpeg (mire et son de 5 min) dans [dossier], puis envoyés au rythme du direct :
fichier d'initialisation, segment, manifest.mpd des 12 dernières secondes.  [crypt] : manifeste déclaré chiffré
(l'image ne l'est pas) pour voir le message des appareils sans licence ATSC 3.0.
"""
import os
import re
import subprocess
import time

SEG = 2


def make(d, ffmpeg="ffmpeg"):
    if os.path.exists(os.path.join(d, "ok")):
        return
    os.makedirs(d, exist_ok=True)
    subprocess.run([ffmpeg, "-v", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=1280x720:rate=30:duration=300",
                    "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=300", "-c:v", "libx264",
                    "-preset", "ultrafast", "-pix_fmt", "yuv420p", "-g", str(30 * SEG), "-sc_threshold", "0", "-c:a", "aac",
                    "-ac", "2", "-f", "dash", "-seg_duration", str(SEG), "-use_timeline", "1", "-use_template", "1",
                    "all.mpd"], check=True, cwd=d)
    open(os.path.join(d, "ok"), "w").close()


def tar(name, data):
    h = bytearray(512)

    def put(o, s):
        h[o:o + len(s)] = s

    put(0, name.encode()); put(100, b"0000644\0"); put(124, b"%011o " % len(data)); put(136, b"%011o " % int(time.time()))
    h[156] = 0x30; put(257, b"ustar\x0000"); put(148, b" " * 8)
    put(148, b"%06o\0 " % sum(h))
    return bytes(h) + data + b"\0" * (-len(data) % 512)


def tracks(mpd):
    """Pour chaque piste : le texte avant la chronologie, l'échelle et la liste (t, d) des segments."""
    out = []
    for m in re.finditer(r'(<AdaptationSet.*?)<SegmentTimeline>(.*?)</SegmentTimeline>(.*?</AdaptationSet>)', mpd, re.S):
        segs, t = [], 0
        for s in re.findall(r"<S ([^/]*)/>", m[2]):
            a = {k: int(v) for k, v in re.findall(r'(\w+)="(\d+)"', s)}
            t = a.get("t", t)
            for _ in range(a.get("r", 0) + 1):
                segs.append((t, a["d"])); t += a["d"]
        out.append((m[1], int(re.search(r'timescale="(\d+)"', m[1])[1]), segs, m[3]))
    return out


def stream(d, write, crypt=False):
    tr = tracks(open(os.path.join(d, "all.mpd"), encoding="utf-8").read())
    n = min(len(x[2]) for x in tr)
    t0 = time.time() - 3 * SEG
    start = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(t0))
    for k in range(n):
        time.sleep(max(0, t0 + (k + 1) * SEG - time.time()))
        for i in range(len(tr)):
            for f in ("init-stream%d.m4s" % i, "chunk-stream%d-%05d.m4s" % (i, k + 1)):
                write(tar(f, open(os.path.join(d, f), "rb").read()))
        lo = max(0, k - 12 // SEG + 1)
        sets = ""
        for head, _, segs, tail in tr:
            head = re.sub(r'startNumber="\d+"', 'startNumber="%d"' % (lo + 1), head)
            if crypt:
                head = re.sub(r"(<AdaptationSet[^>]*>)", r'\1<ContentProtection schemeIdUri="urn:uuid:edef8ba9-79d6-4ace-a3c8-27dcd51d21ed">'
                              r'<laurl>file://atsc_group2_profile2.lic</laurl></ContentProtection>', head)
            sets += head + "<SegmentTimeline>" + "".join('<S t="%d" d="%d"/>' % s for s in segs[lo:k + 1]) + "</SegmentTimeline>" + tail
        write(tar("manifest.mpd", ('<?xml version="1.0" encoding="utf-8"?><MPD xmlns="urn:mpeg:dash:schema:mpd:2011" '
              'profiles="urn:mpeg:dash:profile:isoff-live:2011" type="dynamic" availabilityStartTime="%s" minBufferTime="PT2S" '
              'timeShiftBufferDepth="PT12S"><Period id="0" start="PT0S">%s</Period></MPD>' % (start, sets)).encode()))
