#!/bin/sh
# Essai de bout en bout, sans écran ni vrai tuner (utilisé par .github/workflows/linux.yml) :
# faux HDHomeRun servant un flux .ts de test → l'appli doit charger la playlist, reprendre
# la dernière chaîne et afficher des images ; capture d'écran dans $OUT/smoke.png.
# Puis essai du relais AC-4 (ac4.c) : la chaîne 3 n'a que l'image (aucun son lisible par VLC, comme une
# chaîne ATSC 3.0) → l'appli doit la noter, la relire par ffmpeg (FFMPEG_AC4, défaut : ffmpeg du système)
# via son serveur local et afficher les images du relais ; capture dans $OUT/ac4.png.
# Enfin détection du HDHomeRun (discover.c) : sans adresse choisie, l'adresse par défaut ne répond pas →
# l'appli diffuse la requête UDP 65001, le faux tuner (--udp) répond, sa lineup est adoptée et chargée.
# Pour finir, pause en différé (timeshift.c) : libVLC lit le serveur local, qui copie le flux du tuner dans
# des segments temporaires (~/.cache/homerun-player/timeshift) ; les images doivent s'afficher.
#
#   tests/smoke.sh <binaire> [dossier de sortie]      (nécessite xvfb-run, ffmpeg, python3)
set -eu
BIN=$(realpath "$1")
OUT=${2:-/tmp/hr-smoke}
HERE=$(cd "$(dirname "$0")" && pwd)
PORT=8090
mkdir -p "$OUT"

# flux de test : mire 720×576 (pixels non carrés, comme la TNT SD) + son, piste audio « fra »
ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=720x576:rate=25 -f lavfi -i sine=frequency=440 -t 30 \
  -c:v mpeg2video -b:v 4M -aspect 16:9 -c:a mp2 -metadata:s:a:0 language=fra -f mpegts "$OUT/test.ts"
# « chaîne ATSC 3.0 » : image seule (VLC n'y trouve aucune piste son qu'il sait décoder)
ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=720x576:rate=25 -t 60 \
  -c:v mpeg2video -b:v 4M -aspect 16:9 -f mpegts "$OUT/ac4.ts"

python3 "$HERE/fake_tuner.py" --port $PORT --ts "$OUT/test.ts" --ts-ac4 "$OUT/ac4.ts" --udp --bad-ac4 "$OUT/bad_ac4" > "$OUT/fake_tuner.log" 2>&1 &
FAKE=$!
trap 'kill $FAKE 2>/dev/null || true' EXIT
sleep 1

export XDG_CONFIG_HOME="$OUT/config"
mkdir -p "$XDG_CONFIG_HOME/homerun-player"
cat > "$XDG_CONFIG_HOME/homerun-player/settings.ini" <<EOF
[main]
playlist_url=http://127.0.0.1:$PORT/lineup.m3u
last_channel=http://127.0.0.1:$PORT/stream/2.ts
check_updates=false
show_guide=false
lang=fr
EOF
# chaînes renommée (2 → « Ma Deux », mise en tête) et masquée (5), clés = hash de l'URL comme sous Windows
key() { python3 -c 'import sys
h = 1469598103934665603
for b in sys.argv[1].encode(): h = ((h ^ b) * 1099511628211) % 2**64
print("%016x" % h)' "$1"; }
K2=$(key "http://127.0.0.1:$PORT/stream/2.ts"); K5=$(key "http://127.0.0.1:$PORT/stream/5.ts")
cat > "$XDG_CONFIG_HOME/homerun-player/channels.ini" <<EOF
[names]
$K2=Ma Deux

[hidden]
$K5=true

[order]
$K2=0
EOF

export HR_DEBUG=1 GSK_RENDERER=cairo GDK_BACKEND=x11 NO_AT_BRIDGE=1
# run <journal> <capture> <secondes>
run() {
  xvfb-run -a -s "-screen 0 1280x800x24" sh -c '
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep "$3"
    ffmpeg -loglevel error -y -f x11grab -video_size 1280x800 -i "$DISPLAY" -frames:v 1 "$2" || true
    if ! kill -0 $pid 2>/dev/null; then wait $pid; echo "l appli s est arretee (code $?)"; exit 3; fi
    kill $pid
    wait $pid || true
  ' "$BIN" "$1" "$2" "$3"
}

run "$OUT/app.log" "$OUT/smoke.png" 15
cat "$OUT/app.log"
grep -q "playlist : 6 chaînes" "$OUT/app.log" || { echo "ÉCHEC : playlist non chargée"; exit 1; }
grep -q "images affichées" "$OUT/app.log" || { echo "ÉCHEC : aucune image affichée"; exit 1; }
grep -q "/stream/2.ts" "$OUT/fake_tuner.log" || { echo "ÉCHEC : dernière chaîne non reprise"; exit 1; }
grep -q "AC-4 : chaîne" "$OUT/app.log" && { echo "ÉCHEC : chaîne avec son lisible notée comme AC-4"; exit 1; }
grep -q "chaînes : 1 renommée(s), 1 masquée(s), 1 avec un ordre ; première : Ma Deux" "$OUT/app.log" ||
  { echo "ÉCHEC : channels.ini (nom, masquage, ordre) non appliqué"; exit 1; }
echo "Essai de lecture réussi."

# ---- relais AC-4
export XDG_RUNTIME_DIR="$OUT/run"                # journaux HomeRunPlayer-ac4.log et HomeRunPlayer-ffmpeg.log
mkdir -p "$XDG_RUNTIME_DIR" && chmod 700 "$XDG_RUNTIME_DIR"
ACLOG="$XDG_RUNTIME_DIR/HomeRunPlayer-ac4.log" FFLOG="$XDG_RUNTIME_DIR/HomeRunPlayer-ffmpeg.log"
FF=$(command -v "${FFMPEG_AC4:-ffmpeg}")
export HR_AC4_DIR="$OUT/ffmpeg-ac4"
mkdir -p "$HR_AC4_DIR"
ln -sf "$FF" "$HR_AC4_DIR/ffmpeg"
sed -i -e "s#^last_channel=.*#last_channel=http://127.0.0.1:$PORT/stream/3.ts#" "$XDG_CONFIG_HOME/homerun-player/settings.ini"
echo "ac4=true" >> "$XDG_CONFIG_HOME/homerun-player/settings.ini"
: > "$OUT/fake_tuner.log.ac4"
tail -f -n 0 "$OUT/fake_tuner.log" > "$OUT/fake_tuner.log.ac4" &
TAIL=$!
run "$OUT/ac4.log" "$OUT/ac4.png" 25
kill $TAIL 2>/dev/null || true
cat "$OUT/ac4.log"
cat "$OUT/fake_tuner.log.ac4"
grep -q "AC-4 : chaîne « France 3 » notée" "$OUT/ac4.log" || { echo "ÉCHEC AC-4 : chaîne sans son lisible non détectée"; exit 1; }
grep -q "relais AC-4 : connexion de libVLC" "$OUT/ac4.log" || { echo "ÉCHEC AC-4 : libVLC n'a pas lu le relais"; exit 1; }
grep -q "relais AC-4 : ffmpeg lancé" "$OUT/ac4.log" || { echo "ÉCHEC AC-4 : ffmpeg non lancé"; exit 1; }
grep -q "/stream/3.ts pour Lavf" "$OUT/fake_tuner.log.ac4" || { echo "ÉCHEC AC-4 : ffmpeg n'a pas lu le flux du tuner"; exit 1; }
# des images affichées après le passage au relais
awk '/relais AC-4 : connexion de libVLC/{r=1} r && /images affichées/{ok=1} END{exit !ok}' "$OUT/ac4.log" ||
  { echo "ÉCHEC AC-4 : aucune image du relais"; exit 1; }
test -s "$XDG_CONFIG_HOME/homerun-player/ac4.ini" || { echo "ÉCHEC AC-4 : ac4.ini absent"; exit 1; }
echo "--- journal de l'appli ($ACLOG)"; cat "$ACLOG"
grep -q "=== HomeRun Player .* option son AC-4 ACTIVÉE ; ffmpeg présent" "$ACLOG" || { echo "ÉCHEC AC-4 : en-tête du journal"; exit 1; }
grep -q "pistes de « France 3 » : .*AUCUN son lisible" "$ACLOG" || { echo "ÉCHEC AC-4 : pistes non journalisées"; exit 1; }
grep -q "ffmpeg lancé, pid [0-9]* : .*'level+verbose'" "$ACLOG" || { echo "ÉCHEC AC-4 : lancement non journalisé"; exit 1; }
grep -q "premiers octets de ffmpeg après" "$ACLOG" || { echo "ÉCHEC AC-4 : premiers octets non journalisés"; exit 1; }
grep -q "libVLC : Playing" "$ACLOG" || { echo "ÉCHEC AC-4 : événements de libVLC non journalisés"; exit 1; }
grep -q "^=== .* HomeRun Player .* — .*ffmpeg" "$FFLOG" || { echo "ÉCHEC AC-4 : en-tête du journal de ffmpeg"; exit 1; }
echo "Essai du relais AC-4 réussi."

# ---- relais AC-4 en échec : la chaîne 3 sert des octets illisibles → ffmpeg s'arrête et sa cause s'affiche
touch "$OUT/bad_ac4"
run "$OUT/ac4err.log" "$OUT/ac4err.png" 20
rm -f "$OUT/bad_ac4"
cat "$OUT/ac4err.log"
echo "--- fin du journal de l'appli"; tail -n 40 "$ACLOG"
echo "--- fin du journal de ffmpeg"; tail -n 30 "$FFLOG"
grep -q "relais terminé : fin de la sortie de ffmpeg .*code de sortie de ffmpeg [1-9]" "$ACLOG" ||
  { echo "ÉCHEC AC-4 (échec) : fin de ffmpeg non journalisée"; exit 1; }
grep -q "message à l'écran : Son AC-4 : ffmpeg s'est arrêté — .*Invalid data found when processing input (code [1-9]" "$OUT/ac4err.log" ||
  { echo "ÉCHEC AC-4 (échec) : l'erreur de ffmpeg n'est pas affichée"; exit 1; }
grep -q "^Flux interrompu — nouvelle tentative" "$OUT/ac4err.log" || { echo "ÉCHEC AC-4 (échec) : plus de nouvelle tentative"; exit 1; }
test "$(grep -c '^=== ' "$FFLOG")" -ge 2 || { echo "ÉCHEC AC-4 (échec) : journal de ffmpeg écrasé"; exit 1; }
echo "Essai du relais AC-4 en échec réussi (erreur de ffmpeg affichée)."

# ---- détection du HDHomeRun au démarrage (aucune adresse saisie, 192.168.1.90 injoignable ici)
unset HR_AC4_DIR
cat > "$XDG_CONFIG_HOME/homerun-player/settings.ini" <<EOF
[main]
check_updates=false
show_guide=false
lang=fr
EOF
: > "$OUT/fake_tuner.log.disc"
tail -f -n 0 "$OUT/fake_tuner.log" > "$OUT/fake_tuner.log.disc" &
TAIL=$!
run "$OUT/disc.log" "$OUT/disc.png" 35
kill $TAIL 2>/dev/null || true
cat "$OUT/disc.log"
cat "$OUT/fake_tuner.log.disc"
grep -q "découverte UDP de .* valide" "$OUT/fake_tuner.log.disc" || { echo "ÉCHEC détection : aucune requête UDP reçue"; exit 1; }
grep -q "HDHomeRun trouvé : Faux HDHomeRun" "$OUT/disc.log" || { echo "ÉCHEC détection : tuner non adopté"; exit 1; }
grep -q "playlist : 6 chaînes (http://.*:$PORT/lineup.m3u)" "$OUT/disc.log" || { echo "ÉCHEC détection : lineup non chargée"; exit 1; }
grep -q "^playlist_user=true" "$XDG_CONFIG_HOME/homerun-player/settings.ini" || { echo "ÉCHEC détection : adresse non enregistrée"; exit 1; }
grep "^playlist_url=" "$XDG_CONFIG_HOME/homerun-player/settings.ini"
echo "Essai de la détection réussi."

# ---- pause en différé : lecture via le serveur local et les segments temporaires
export XDG_CACHE_HOME="$OUT/cache"
cat > "$XDG_CONFIG_HOME/homerun-player/settings.ini" <<EOF
[main]
playlist_url=http://127.0.0.1:$PORT/lineup.m3u
last_channel=http://127.0.0.1:$PORT/stream/2.ts
check_updates=false
show_guide=false
lang=fr
timeshift=true
EOF
: > "$OUT/fake_tuner.log.ts"
tail -f -n 0 "$OUT/fake_tuner.log" > "$OUT/fake_tuner.log.ts" &
TAIL=$!
run "$OUT/ts.log" "$OUT/ts.png" 15
kill $TAIL 2>/dev/null || true
cat "$OUT/ts.log"
cat "$OUT/fake_tuner.log.ts"
ls -la "$XDG_CACHE_HOME/homerun-player/timeshift" || true
grep -q "différé : connexion de libVLC" "$OUT/ts.log" || { echo "ÉCHEC différé : libVLC n'a pas lu le serveur local"; exit 1; }
grep -q "différé : premières données du tuner" "$OUT/ts.log" || { echo "ÉCHEC différé : flux du tuner non copié"; exit 1; }
grep -q "/stream/2.ts pour HomeRunPlayer-Linux" "$OUT/fake_tuner.log.ts" || { echo "ÉCHEC différé : flux non demandé par le serveur local"; exit 1; }
grep -q "images affichées" "$OUT/ts.log" || { echo "ÉCHEC différé : aucune image affichée"; exit 1; }
echo "Essai de la pause en différé réussi."

# ---- manette (pad.c) : manette Xbox virtuelle (uinput) → liste des chaînes au bouton Start, croix, A ; guide
sudo -n modprobe uinput 2>/dev/null || true
if sudo -n test -w /dev/uinput 2>/dev/null; then
  sed -i -e '/^timeshift=/d' "$XDG_CONFIG_HOME/homerun-player/settings.ini"
  : > "$OUT/fake_tuner.log.pad"
  tail -f -n 0 "$OUT/fake_tuner.log" > "$OUT/fake_tuner.log.pad" &
  TAIL=$!
  sudo -n python3 "$HERE/virtual_pad.py" 8 start down down down a right y y back > "$OUT/pad_dev.log" 2>&1 &
  HR_PAD_BG=1 run "$OUT/pad.log" "$OUT/pad.png" 24
  kill $TAIL 2>/dev/null || true
  cat "$OUT/pad_dev.log" "$OUT/pad.log" "$OUT/fake_tuner.log.pad"
  grep -q "manette : /dev/input/event.* (045e:028e)" "$OUT/pad.log" || { echo "ÉCHEC manette : non détectée"; exit 1; }
  grep -q "choix de chaîne : ouvert" "$OUT/pad.log" || { echo "ÉCHEC manette : liste non ouverte"; exit 1; }
  grep -q "choix de chaîne : 4$" "$OUT/pad.log" || { echo "ÉCHEC manette : sélection aux flèches"; exit 1; }
  test "$(grep -o '/stream/[0-9]*.ts' "$OUT/fake_tuner.log.pad" | uniq | wc -l)" -ge 3 || { echo "ÉCHEC manette : chaînes non lues"; exit 1; }
  echo "Essai de la manette réussi."
else
  echo "Essai de la manette sauté : /dev/uinput indisponible."
fi

# ---- fenêtre aux proportions de l'image : on tire le coin bas droit de l'image à la souris (xdotool)
if command -v xdotool >/dev/null; then
  xvfb-run -a -s "-screen 0 1600x1000x24" sh -c '
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep 12
    w=$(xdotool search --name "HomeRun" | tail -1)
    eval "$(xdotool getwindowgeometry --shell "$w")"
    echo "fenêtre avant : $X,$Y ${WIDTH}x${HEIGHT}"
    # coin bas droit de la zone vidéo : bord droit de la fenêtre, au-dessus de la barre de commandes
    for dy in 40 46 52 58 64 70 76 82 88; do
      x=$((X + WIDTH - 12)); y=$((Y + HEIGHT - dy))
      xdotool mousemove $x $y; sleep 0.2
      xdotool mousedown 1; sleep 0.1
      for k in 1 2 3 4 5 6; do xdotool mousemove $((x + 15 * k)) $((y + 4 * k)); sleep 0.1; done
      xdotool mouseup 1; sleep 0.8
      grep -q "fenêtre ajustée" "$1" && break
    done
    xdotool getwindowgeometry "$w"
    sleep 1
    ffmpeg -loglevel error -y -f x11grab -video_size 1600x1000 -i "$DISPLAY" -frames:v 1 "$2" || true
    kill $pid; wait $pid || true
  ' "$BIN" "$OUT/fit.log" "$OUT/fit.png"
  cat "$OUT/fit.log"
  grep -q "fenêtre ajustée : image .*(1.778)" "$OUT/fit.log" || { echo "ÉCHEC fenêtre : pas aux proportions de l'image"; exit 1; }
  echo "Essai du redimensionnement par le coin de l'image réussi."
fi

# ---- ⚙ Paramètres › Manette / télécommande : essai d'un bouton, d'une touche, puis affectation (settings_ui.c, keymap.c)
if command -v xdotool >/dev/null && command -v openbox >/dev/null && sudo -n test -w /dev/uinput 2>/dev/null; then
  sudo -n python3 "$HERE/virtual_pad.py" 13 x 4 l3 6 l3 > "$OUT/km_dev.log" 2>&1 &
  xvfb-run -a -s "-screen 0 1280x800x24" sh -c '
    openbox > /dev/null 2>&1 &
    wm=$!
    sleep 1
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep 8
    xdotool key p; sleep 2
    eval "$(xdotool getactivewindow getwindowgeometry --shell)"
    xdotool mousemove --window $WINDOW 208 19 click 1; sleep 1        # onglet Manette / télécommande
    xdotool key m; sleep 3                                   # vers 14 s : bouton X
    xdotool mousemove --window $WINDOW $((WIDTH / 3)) $((HEIGHT / 2)) click --repeat 2 --delay 80 1
    sleep 4                                                  # vers 19 s : L3, affecté
    ffmpeg -loglevel error -y -f x11grab -video_size 1280x800 -i "$DISPLAY" -frames:v 1 "$2" || true
    xdotool key --clearmodifiers alt+F4; sleep 5             # vers 26 s : L3 dans la fenêtre principale
    kill $pid; wait $pid || true
    kill $wm
  ' "$BIN" "$OUT/km.log" "$OUT/km.png"
  cat "$OUT/km_dev.log" "$OUT/km.log"; grep -A3 "^\[keys\]" "$XDG_CONFIG_HOME/homerun-player/settings.ini" || true
  grep -q "touches : Reçu : M → Couper le son" "$OUT/km.log" || { echo "ÉCHEC touches : essai du clavier"; exit 1; }
  grep -q "touches : Reçu : X / □ → Enregistrer / arrêter" "$OUT/km.log" || { echo "ÉCHEC touches : essai de la manette"; exit 1; }
  grep -q "touches : L3 : « .* » (avant : « Couper le son »)" "$OUT/km.log" || { echo "ÉCHEC touches : affectation"; exit 1; }
  grep -q "^80000006=" "$XDG_CONFIG_HOME/homerun-player/settings.ini" || { echo "ÉCHEC touches : affectation non enregistrée"; exit 1; }
  echo "Essai de l'onglet Manette / télécommande réussi."
fi

# ---- liste : avancement des émissions (guide XMLTV local), encart rouvert au démarrage et ses repères ; barre en icônes ;
#      bordure fine : barre au survol, bord droit tiré à la souris, fenêtre déplacée en glissant l'image
if command -v xdotool >/dev/null && command -v openbox >/dev/null; then
  python3 - "$OUT/guide.xml" $PORT <<'EOF'
import sys, time
now = time.time()
f = lambda t: time.strftime("%Y%m%d%H%M%S +0000", time.gmtime(t))
n = ["TF1", "France 2", "France 3", "France 5", "M6", "Arte"]
x = ['<?xml version="1.0" encoding="UTF-8"?><tv>']
x += [f'<channel id="{i}"><display-name>{c}</display-name><icon src="http://127.0.0.1:{sys.argv[2]}/logo{i}.png"/></channel>' for i, c in enumerate(n)]
x += [f'<programme start="{f(now - 1800 + k * 3600)}" stop="{f(now + 1800 + k * 3600)}" channel="{i}"><title>Émission {k} de {c}</title>' + (f'<icon src="http://127.0.0.1:{sys.argv[2]}/mini{i}.png"/>' if i != 2 else '') + '</programme>'
      for i, c in enumerate(n) for k in range(8)]
open(sys.argv[1], "w", encoding="utf-8").write("".join(x) + "</tv>")
EOF
  cat > "$XDG_CONFIG_HOME/homerun-player/settings.ini" <<EOF
[main]
playlist_url=http://127.0.0.1:$PORT/lineup.m3u
last_channel=http://127.0.0.1:$PORT/stream/2.ts
check_updates=false
lang=fr
pl1_epg=$OUT/guide.xml
pip_open=true
pip_channel=http://127.0.0.1:$PORT/stream/3.ts
thin_border=true
win_w=700
win_h=420
EOF
  xvfb-run -a -s "-screen 0 1280x800x24" sh -c '
    openbox > /dev/null 2>&1 &
    wm=$!
    sleep 1
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep 12
    geo() { eval "$(xdotool getactivewindow getwindowgeometry --shell)"; echo "fenêtre $1 : $X,$Y ${WIDTH}x${HEIGHT}"; }
    shot() { ffmpeg -loglevel error -y -f x11grab -video_size 1280x800 -i "$DISPLAY" -frames:v 1 "$1" || true; }
    # tire de ($1, $2) vers la droite de $3 et le bas de $4
    drag() { xdotool mousemove $1 $2; sleep 0.3; xdotool mousedown 1; sleep 0.2
             for k in 1 2 3 4 5 6 7 8; do xdotool mousemove $(($1 + $3 * k / 8)) $(($2 + $4 * k / 8)); sleep 0.1; done
             xdotool mouseup 1; sleep 1.2; }
    geo "au départ"
    xdotool mousemove $((X + WIDTH - 60)) $((Y + HEIGHT - 60)); sleep 0.3; xdotool mousemove $((X + WIDTH - 70)) $((Y + HEIGHT - 30)); sleep 1
    shot "$2"
    xdotool mousemove $((X + WIDTH - 100)) $((Y + 100)); sleep 4
    drag $((X + WIDTH - 2)) $((Y + HEIGHT / 2)) 200 0
    geo "tirée par le bord droit"
    drag $((X + WIDTH - 200)) $((Y + HEIGHT / 2)) 60 80
    geo "déplacée"
    shot "$3"
    xdotool key g; sleep 4
    shot "$4"
    kill $pid; wait $pid || true
    kill $wm
  ' "$BIN" "$OUT/par.log" "$OUT/par1.png" "$OUT/par2.png" "$OUT/logos.png" | tee "$OUT/par_geo.txt"
  cat "$OUT/par.log"
  grep -q "liste : avancement affiché sur [1-9]" "$OUT/par.log" || { echo "ÉCHEC liste : avancement des émissions"; exit 1; }
  grep -q "miniature : 128x72" "$OUT/par.log" || { echo "ÉCHEC liste : miniatures des émissions"; exit 1; }
  grep -q "miniature : 128x64" "$OUT/par.log" || { echo "ÉCHEC liste : logo de la chaîne à défaut de miniature"; exit 1; }
  grep -q "encart rouvert : France 3" "$OUT/par.log" || { echo "ÉCHEC encart : non rouvert au démarrage"; exit 1; }
  grep -q "repère « ♪ TV » : " "$OUT/par.log" || { echo "ÉCHEC liste : repère TV"; exit 1; }
  grep -q "repère « PIP » : France 3" "$OUT/par.log" || { echo "ÉCHEC liste : repère PIP"; exit 1; }
  grep -q "barre de commandes affichée au survol" "$OUT/par.log" || { echo "ÉCHEC bordure fine : barre au survol"; exit 1; }
  test "$(grep -oE "barre de commandes (affichée au survol|masquée), image [0-9]+" "$OUT/par.log" | head -2 | grep -oE "[0-9]+$" | uniq | wc -l)" = 1 || { echo "ÉCHEC bordure fine : l'image bouge quand la barre apparaît"; exit 1; }
  grep -q "barre de commandes : icônes" "$OUT/par.log" || { echo "ÉCHEC barre : pas en icônes"; exit 1; }
  test "$(grep -c "logo : 112x56" "$OUT/par.log")" = 6 || { echo "ÉCHEC guide : logos des chaînes"; exit 1; }
  python3 - "$OUT/par.log" <<'EOF' || { echo "ÉCHEC encart : taille demandée non respectée"; exit 1; }
import re, sys
v = [tuple(map(int, m)) for m in re.findall(r"encart : (\d+) px sur (\d+) \((\d+) % demandés", open(sys.argv[1], encoding="utf-8", errors="replace").read())]
sys.exit(not v or any(abs(a - max(160, b * p // 100)) > 4 for a, b, p in v))
EOF
  grep -q "fenêtre tirée par un bord (4)" "$OUT/par.log" || { echo "ÉCHEC bordure fine : bord droit"; exit 1; }
  grep -q "bordure fine : déplacement" "$OUT/par.log" || { echo "ÉCHEC bordure fine : déplacement"; exit 1; }
  python3 - "$OUT/par_geo.txt" <<'EOF' || { echo "ÉCHEC bordure fine : la fenêtre n'a pas suivi la souris"; exit 1; }
import re, sys
g = [tuple(map(int, m)) for m in re.findall(r": (-?\d+),(-?\d+) (\d+)x(\d+)", open(sys.argv[1], encoding="utf-8").read())]
sys.exit(not (len(g) == 3 and g[1][2] > g[0][2] + 100 and g[2][0] > g[1][0] + 20 and g[2][1] > g[1][1] + 20))
EOF
  echo "Essai de la liste, de l'encart rouvert et de la bordure fine réussi."

  # ---- barre masquée : tout au clic droit sur l'image (chaîne suivante), menu Enregistrer au clavier à l'endroit de la souris
  cat > "$XDG_CONFIG_HOME/homerun-player/settings.ini" <<EOF
[main]
playlist_url=http://127.0.0.1:$PORT/lineup.m3u
last_channel=http://127.0.0.1:$PORT/stream/2.ts
check_updates=false
show_guide=false
panel=false
lang=fr
control_bar=2
thin_border=true
win_w=1100
win_h=700
EOF
  before=$(wc -l < "$OUT/fake_tuner.log")
  xvfb-run -a -s "-screen 0 1280x800x24" sh -c '
    openbox > /dev/null 2>&1 &
    wm=$!
    sleep 1
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep 10
    eval "$(xdotool getactivewindow getwindowgeometry --shell)"
    shot() { ffmpeg -loglevel error -y -f x11grab -video_size 1280x800 -i "$DISPLAY" -frames:v 1 "$1" || true; }
    xdotool mousemove $((X + 500)) $((Y + 60)); sleep 0.5; xdotool click 3; sleep 1.5
    shot "$2"
    xdotool mousemove $((X + 500)) $((Y + 155)); sleep 0.5; xdotool click 1; sleep 4      # 3e ligne : chaîne suivante
    xdotool mousemove $((X + 400)) $((Y + 200)); sleep 0.3; xdotool mousemove $((X + 410)) $((Y + 210)); sleep 0.5
    xdotool key r; sleep 1.5
    shot "$3"
    kill $pid; wait $pid || true
    kill $wm
  ' "$BIN" "$OUT/clic.log" "$OUT/clic1.png" "$OUT/clic2.png"
  cat "$OUT/clic.log"
  tail -n +$((before + 1)) "$OUT/fake_tuner.log"
  grep -q "clic droit sur l'image, barre masquée, menu complet" "$OUT/clic.log" || { echo "ÉCHEC clic droit : pas de menu, ou barre visible"; exit 1; }
  tail -n +$((before + 1)) "$OUT/fake_tuner.log" | grep -q "/stream/1.ts" || { echo "ÉCHEC clic droit : chaîne suivante"; exit 1; }
  echo "Essai du clic droit réussi."

  # ---- arrêt auto (sleep.c) : barre automatique, clic droit (menu court) › Arrêt auto › À la fin de l'émission (dans moins d'une minute) ; Entrée ajoute
  #      15 minutes ; réglé à nouveau, l'appli se ferme seule.  Bus système inexistant : rien n'est éteint ici.
  python3 - "$OUT/soir.xml" <<'EOF'
import sys, time
now = time.time()
f = lambda t: time.strftime("%Y%m%d%H%M%S +0000", time.gmtime(t))
n = ["TF1", "France 2", "France 3"]
open(sys.argv[1], "w", encoding="utf-8").write('<?xml version="1.0" encoding="UTF-8"?><tv>'
    + "".join(f'<channel id="{i}"><display-name>{c}</display-name></channel>' for i, c in enumerate(n))
    + "".join(f'<programme start="{f(now - 1800)}" stop="{f(now + 50)}" channel="{i}"><title>Film</title></programme>' for i in range(3)) + "</tv>")
EOF
  sed -i "s/^show_guide=false/show_guide=true/; s/^control_bar=.*/control_bar=0/" "$XDG_CONFIG_HOME/homerun-player/settings.ini"
  echo "pl1_epg=$OUT/soir.xml" >> "$XDG_CONFIG_HOME/homerun-player/settings.ini"
  DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent xvfb-run -a -s "-screen 0 1280x800x24" sh -c '
    openbox > /dev/null 2>&1 &
    wm=$!
    sleep 1
    "$0" > "$1" 2>&1 &
    pid=$!
    sleep 9
    eval "$(xdotool getactivewindow getwindowgeometry --shell)"
    shot() { ffmpeg -loglevel error -y -f x11grab -video_size 1280x800 -i "$DISPLAY" -frames:v 1 "$1" || true; }
    prog() { xdotool mousemove $((X + 500)) $((Y + 60)); sleep 0.5; xdotool click 3; sleep 1.2
             [ -z "$1" ] || shot "${1%.png}0.png"
             xdotool mousemove $((X + 500)) $((Y + 199)); sleep 0.3; xdotool click 1; sleep 1.2
             [ -z "$1" ] || shot "$1"
             xdotool mousemove $((X + 500)) $((Y + 302)); sleep 0.3; xdotool click 1; sleep 2.5; }
    prog "$2"
    shot "$3"
    xdotool key Return; sleep 1.5
    prog ""
    n=0; while kill -0 $pid 2>/dev/null && [ $n -lt 70 ]; do sleep 1; n=$((n + 1)); done
    if kill -0 $pid 2>/dev/null; then echo "toujours ouverte"; shot "$3"; kill $pid; else echo "appli fermée seule"; fi
    wait $pid || true
    kill $wm
  ' "$BIN" "$OUT/arret.log" "$OUT/arret1.png" "$OUT/arret2.png" | tee "$OUT/arret.txt"
  cat "$OUT/arret.log"
  grep -q "menu court" "$OUT/arret.log" || { echo "ÉCHEC clic droit : menu complet alors que la barre existe"; exit 1; }
  grep -q "arrêt auto : message affiché" "$OUT/arret.log" || { echo "ÉCHEC arrêt auto : pas de message"; exit 1; }
  grep -qE "arrêt auto : dans 9[0-9][0-9] s" "$OUT/arret.log" || { echo "ÉCHEC arrêt auto : Entrée n'ajoute pas 15 minutes"; exit 1; }
  grep -q "arrêt auto : extinction refusée" "$OUT/arret.log" || { echo "ÉCHEC arrêt auto : extinction non demandée"; exit 1; }
  grep -q "appli fermée seule" "$OUT/arret.txt" || { echo "ÉCHEC arrêt auto : appli non fermée"; exit 1; }
  echo "Essai de l'arrêt auto réussi."
fi
