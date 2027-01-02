"""Fabrique le zip Windows : HomeRunPlayer.exe, les README, la licence et ffmpeg AC-4 (dossier ffmpeg-ac4-3).

    python package_win.py 3.25.1

ffmpeg-ac4-win64.zip (workflow ffmpeg-ac4.yml, pré-release ffmpeg-ac4-3) est gardé dans build/ffmpeg/ ;
son empreinte SHA-256 est vérifiée avant d'entrer dans le zip.  Rien n'est exécuté.
"""
import hashlib, io, os, sys, urllib.request, zipfile

URL = "https://github.com/Popov2026/VlcMaster-V2/releases/download/ffmpeg-ac4-3/ffmpeg-ac4-win64.zip"
SHA = "ed47789fe4a4638e3e15af2fea9a0257a986a0714b357675f376065b9e292a5b"
FILES = ("ffmpeg.exe", "LICENSE.txt", "SOURCE.txt")
R = os.path.dirname(os.path.abspath(__file__))

ver = sys.argv[1]
cache = os.path.join(R, "build", "ffmpeg", "ffmpeg-ac4-win64.zip")
if not os.path.exists(cache):
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    data = urllib.request.urlopen(URL).read()
    open(cache, "wb").write(data)
data = open(cache, "rb").read()
if hashlib.sha256(data).hexdigest() != SHA:
    sys.exit("ECHEC : empreinte de ffmpeg-ac4-win64.zip différente")

top = "HomeRunPlayer-%s-win64" % ver
out = os.path.join(R, "build", top + ".zip")
with zipfile.ZipFile(io.BytesIO(data)) as src, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.write(os.path.join(R, "build", "HomeRunPlayer.exe"), top + "/HomeRunPlayer.exe")
    for f in ("README.md", "README.en.md", "LICENSE"):
        z.write(os.path.join(R, f), top + "/" + f)
    for f in FILES:
        z.writestr(zipfile.ZipInfo(top + "/ffmpeg-ac4-3/" + f, src.getinfo(f).date_time), src.read(f), zipfile.ZIP_DEFLATED)
print("OK :", out, os.path.getsize(out), "octets")
