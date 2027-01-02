# HomeRun Player — Linux

🇫🇷 Français · 🇬🇧 [English version](README.en.md)

Version Linux native (C + GTK 4 + libVLC 3) du lecteur TV pour tuners HDHomeRun.
Fonctionne sous X11 et Wayland (l'image de libVLC est rendue en mémoire puis affichée par GTK).
Les fonctions et les textes reprennent la version Windows (`src/`) et la version Android (branche `android`).

## Fonctions

- **Animation de lancement** : au démarrage, l'icône s'anime 2 s (antennes, écran qui s'allume, nom et version), puis
  disparaît en fondu ; la lecture démarre dessous et un clic la ferme (`src/splash.c` ; `HR_NO_SPLASH=1` la désactive).
- **Lecture** : playlist `http://<ip>/lineup.m3u` (⚙ Paramètres, défaut `http://192.168.1.90/lineup.m3u` ;
  un fichier `.m3u` local est aussi accepté), liste des chaînes avec le programme en cours et son avancement, zapping
  (◀ ▶, ← →, Page ↑/↓, chiffres), volume (barre, ↑ ↓, molette, M = muet), plein écran (F11, double-clic),
  pause (Espace), stop (S : « Lecture arrêtée », Espace ou double-clic pour reprendre), reprise de la dernière
  chaîne et lecture automatique au démarrage (sinon la première de la liste ; option « Lancer la lecture
  automatiquement »), nouvelle tentative automatique si le flux coupe (délai croissant, 12 essais),
  synchro audio en ms (⚙ › Lecture).
- **Playlists IPTV** : attributs `group-title`, `tvg-id`, `tvg-name`, `tvg-country` ; menu des groupes au-dessus
  de la liste (premier choix : le groupe du pays de l'utilisateur), liens YouTube / Dailymotion / Twitch masqués
  sauf option (clic droit sur la liste › « ✓ »), flux mort signalé au lieu de réessayer sans fin.
- **Chaînes à son goût** (⚙ Paramètres › Chaînes, comme l'onglet « Chaînes » de Windows) : toutes les chaînes
  avec une case (décochée = masquée de la liste), ▲ Monter / ▼ Descendre (Alt+↑/↓), Renommer (F2), Nom d'origine,
  Tout afficher ; double-clic = regarder.  Aussi au clic droit sur la liste : Renommer…, Masquer de la liste.
  Enregistré dans `~/.config/homerun-player/channels.ini` ([names] [hidden] [order]), clé = hash FNV-1a de
  l'adresse du flux comme [Noms] [Masquees] [Ordre] de Windows ; le guide reste relié par le nom d'origine.
- **5 playlists mémorisées** (⚙ › Lecture, nom libre ; Ctrl+1…5, aussi sur clavier AZERTY) avec, pour chacune,
  un **guide XMLTV** facultatif (adresse ou fichier, `.xml`, `.gz` ou `.zip`), relu toutes les 6 h ; les chaînes
  sont reliées au guide par `tvg-id`, puis par le nom (accents et majuscules ignorés).
- **Pause en différé** (option, ⚙ › Lecture) : pendant la pause, le flux continue d'être copié dans des segments
  temporaires (`~/.cache/homerun-player/timeshift`, 32 Mo chacun) ; Espace reprend là où l'émission s'était
  arrêtée, D ou le badge du différé en haut à droite revient au direct.
- **Un seul tuner pour regarder et enregistrer** : la chaîne regardée en cours d'enregistrement est lue depuis le
  fichier de l'enregistrement (≈ 0,5 s derrière le direct), la pause garde le différé même sans l'option ; à la fin
  de l'enregistrement, le tuner prend le relais sans trou (pas sur le relais AC-4).
- **Fenêtre** : L = afficher / masquer la liste des chaînes, H = masquer toute l'interface, B = bordure fine
  (fenêtre sans barre de titre), T = taille prédéfinie suivante de l'image (« 1080p, 720p, 480p, 240p » par
  défaut, ⚙ › Interface ; aussi au clic droit sur l'image) : la fenêtre est redimensionnée pour que l'image ait
  exactement cette taille, sans dépasser l'écran.  Tirer le coin bas droit de l'image à la souris
  redimensionne la fenêtre aux proportions de l'image affichée ; par les autres coins ou les bords de l'image (le curseur se change en flèches sur chacun) ou de la fenêtre, la fenêtre prend ces
  proportions dès que la souris s'arrête (GTK 4 ne permet pas de les imposer pendant le geste).  Une fenêtre ainsi
  ajustée le reste quand le format de l'image, la liste ou le cadre changent.  HUD (I) affiché 3 s à chaque chaîne, durée réglable (0 = jamais).
  En bordure fine, les bords de la fenêtre restent utilisables à la souris, glisser l'image la déplace, et la barre de
  commandes se masque (elle revient en approchant la souris du bas ; option ⚙ › Interface).  Fenêtre étroite : les
  boutons de la barre passent en icônes.  Clic droit sur l'image : format d'image et désentrelacement, et toutes les fonctions de la barre quand elle est masquée.
  **Barre de commandes** au choix (⚙ › Interface) : automatique (masquée en plein écran, de retour près du bas de
  l'image), toujours visible, ou masquée (clic droit sur l'image, fenêtre en bordure fine).  Elle apparaît par-dessus
  l'image, qui ne bouge pas.
- **Encart PIP** : laissé ouvert, il est rouvert au démarrage sur sa chaîne ; dans la liste, les repères **TV** et **PIP**
  montrent les deux chaînes, ♪ celle dont on entend le son.
- **Détection du HDHomeRun** : ⚙ Paramètres › « Détecter le HDHomeRun » diffuse la requête de découverte de
  SiliconDust (UDP, port 65001) vers 255.255.255.255 et l'adresse de diffusion de chaque carte réseau, deux fois,
  puis confirme chaque réponse par `http://IP/discover.json`.  Un tuner : sa `lineup.m3u` devient la playlist
  (rechargée) ; plusieurs : choix dans un menu ; aucun : message (même réseau ; pare-feu : laisser entrer l'UDP
  venant du port 65001, ex. `sudo ufw allow proto udp from any port 65001` ou
  `sudo firewall-cmd --add-source-port=65001/udp`).  Au démarrage, si aucune adresse n'a jamais été saisie et que
  l'adresse par défaut ne répond pas, la détection est lancée sans rien demander et un tuner seul est adopté.
- **Guide TV** (G) : `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php`, pages `&Start=`
  jusqu'à ~24 h ; grille horaire (souris ou flèches), logos des chaînes (guide HDHomeRun ou `<icon>` d'un guide XMLTV), colonne des chaînes et heures fixes ;
  une case → détails, Regarder, Enregistrer (émission en cours), Programmer.  Actualisé toutes les 3 h.
  Heures au format du système, 24 h ou 12 h (⚙ › Interface).
- **Enregistrements programmés** : clic droit (ou R) sur une émission à venir du guide › « Programmer
  l'enregistrement » ; case encadrée de rouge.  Démarre et s'arrête selon deux marges réglables en secondes (⚙, 60 s avant
  par défaut) ; liste et
  annulation en haut de la fenêtre Enregistrements (`~/.config/homerun-player/schedules.ini`).  L'appli doit
  rester ouverte : la mise en veille automatique est bloquée tant qu'une programmation attend, et la fermeture
  demande confirmation ; une émission ratée est signalée.
- **Langues** (bouton ♫, V = audio suivant, U = sous-titres) : VF, VO (qaa), audiodescription (qad), sous-titres DVB ;
  le choix est mémorisé et réappliqué sur les autres chaînes.
- **Enregistrement** (R) : copie du flux en `.ts` « AAAA-MM-JJ HHhMM - Chaîne - Émission.ts », jusqu'à la fin
  de l'émission + marge, 30 min…3 h ou sans limite. Liste (E) : arrêter, lire avec reprise de la position,
  lire depuis le début, supprimer (mis à la Corbeille), ouvrir le dossier (par défaut `~/Vidéos/HomeRun`).
- **PIP** (X) : seconde chaîne en encart ; clic sur l'encart (ou Tab) = son de l'encart ; W = échanger les images ;
  déplacer, fermer ; taille 15…50 % de la largeur de l'image (⚙ › Interface).
  **À la souris** : tirer l'encart le cale dans le coin le plus proche ; au survol, la barre « ◀ chaîne ▾ ▶ » change sa
  chaîne sans toucher au son (clic sur le nom = liste).
- **Côte à côte** (J, bouton ◫) : les deux chaînes à la même taille, liseré orange sur celle qui a le son ; J revient à
  l'encart. Choix gardé au démarrage.
- **À propos et contact** (en bas de ⚙) : version, page du projet, adresse pour les questions et les bugs.
- **Tuner** (⚙ › Tuner HDHomeRun) : nom, modèle, firmware, mise à jour disponible (elle s'installe
  depuis la page du tuner, bouton « Page du tuner »), scan des chaînes (`lineup.post?scan=start`, suivi
  `lineup_status.json`, arrêt) ; la playlist est relue à la fin.
- **Mises à jour** : bandeau si la dernière release GitHub (`Popov2026/VlcMaster-V2`) est plus récente et
  contient un paquet Linux (`.deb`, `.AppImage` ou `*linux*.tar.gz`) ; « ✕ » = ne plus signaler cette version.
- **Chaînes ATSC 3.0 chiffrées** (États-Unis) : montrées avec un cadenas 🔒 d'après `lineup.json`, mais illisibles ici : elles
  ne sont lisibles que sur un appareil qui a les licences ATSC 3.0.  La version Android sait les lire sur un tel appareil (à l'essai).
  Le zapping les saute ; ⚙ › Chaînes permet de les masquer.
- **Son des chaînes ATSC 3.0 (AC-4, États-Unis)** : VLC 3 ne décode pas le Dolby AC-4 (image sans son).
  Pourquoi un ffmpeg séparé ? Le décodage du Dolby AC-4 est soumis à une licence Dolby payante : si HomeRun Player intégrait ce décodeur, il ne pourrait pas rester gratuit. L'appli n'en contient donc aucun : c'est l'outil ffmpeg, programme séparé
  installé seulement à la demande, qui décode l'AC-4.
  ⚙ Paramètres › Lecture › « Son des chaînes ATSC 3.0 » : le bouton télécharge `ffmpeg-ac4-linux-x86_64.tar.gz`
  (ffmpeg statique compilé depuis [librempeg](https://github.com/librempeg/librempeg), qui contient un décodeur AC-4,
  licence AGPL v3+) depuis la pré-release `ffmpeg-ac4-3`, vérifie son SHA-256 (constante de `src/ac4.c`) et
  l'installe dans `~/.local/share/homerun-player/ffmpeg-ac4/`.  4 s après le début d'une chaîne, si VLC voit
  l'image mais aucune piste son qu'il sait décoder, la chaîne est notée (`~/.config/homerun-player/ac4.ini`) puis
  relue par un relais : ffmpeg lit le flux du tuner, copie l'image et convertit le son en AC-3, servi à libVLC
  par un petit serveur HTTP local (127.0.0.1).  Sans l'option ou sans ffmpeg : message « Son AC-4 (ATSC 3.0)
  illisible par VLC ».
  Seconde image (encart ou côte à côte) : son converti seulement quand on l'écoute ; elle redémarre alors une fois.
  ffmpeg s'arrête au zapping et avec l'appli.
  Langues : une seule langue est convertie, celle choisie avec ♫ Langue (sinon la première) : deux fois moins de travail pour le processeur quand la chaîne en a deux. En choisir une autre relit la chaîne ; les enregistrements gardent toutes les langues.
  **Enregistrements** : une chaîne AC-4 est enregistrée par ffmpeg avec le son converti en AC-3 (image copiée, piste
  AC-4 d'origine non gardée) ; la regarder pendant l'enregistrement lit ce fichier (un seul tuner, un seul ffmpeg),
  le relais reprend à la fin de l'enregistrement.
  Si ffmpeg s'arrête, l'image affiche sa cause à la place du seul « Flux interrompu » : « Son AC-4 : ffmpeg s'est
  arrêté — <première erreur de ffmpeg> (code N) », ou « Son AC-4 : ffmpeg n'a pas pu démarrer (<raison>) » ; les
  nouvelles tentatives continuent.
  **Journaux** (⚙ Paramètres › Lecture › « Journaux AC-4… » les ouvre), dans `$XDG_RUNTIME_DIR` (souvent
  `/run/user/1000`, sinon `/tmp`), bornés à 4 Mo (l'ancien est gardé en `.old`) ;
    bouton *Envoyer au développeur…* : réunit la fin des deux journaux dans `HomeRunPlayer-log.txt` et ouvre un e-mail à
    contact.popovradio@gmail.com ; le fichier à joindre
    est dans le dossier Téléchargements, rien ne part sans vous :
  - `HomeRunPlayer-ac4.log` : ce que fait l'appli, horodaté à la milliseconde — en-tête (version, option, ffmpeg
    présent ou non, chemin, taille), pistes vues par la détection, relais (chaîne, source, génération, adresse
    locale), connexions de libVLC, ligne de commande et pid de ffmpeg, délai des premiers octets, octets relayés
    toutes les 30 s, fin du relais (raison, Ko, durée, code de sortie ou signal), événements de libVLC pendant le
    relais, téléchargement et SHA-256 ;
  - `HomeRunPlayer-ffmpeg.log` : la sortie de ffmpeg (`-loglevel level+verbose`, statistiques toutes les 10 s), en
    ajout, chaque lancement précédé d'une ligne `=== date  HomeRun Player version — ligne de commande`.
  - **coupures du son** (`HomeRunPlayer-ac4.log`) : celles que l'appli détecte sont notées avec l'heure et leur cause probable (trou dans le flux, attente du réseau,
    réception du tuner, erreurs de ffmpeg, processeur, son arrivé trop tard), avec un bilan toutes les 30 s.

  Pour les lire : `less "$XDG_RUNTIME_DIR/HomeRunPlayer-ac4.log"`, ou les erreurs seules :
  `grep -E '\[(error|fatal)\]' "$XDG_RUNTIME_DIR/HomeRunPlayer-ffmpeg.log"`.
- **6 langues** (fr, en, es, de, it, pt), langue du système par défaut, ⚙ › Langue.

Réglages : `~/.config/homerun-player/settings.ini` (positions de lecture des enregistrements : `positions.ini`).

## Raccourcis

Les mêmes que sous Windows (`?` ou F1 les affiche) :

| Touche | Action |
|---|---|
| ← / → (ou Page préc./suiv.) | Chaîne précédente / suivante |
| 0-9 | Aller à la chaîne n° (validation auto ou Entrée) · Retour arrière : chaîne d'avant |
| ↑ / ↓, molette sur l'image | Volume |
| Espace | Pause / lecture (avec la pause en différé : l'émission reprend là où elle s'était arrêtée) |
| D | Retour au direct (pause en différé) |
| S | Stop |
| Ctrl+1 … Ctrl+5 | Playlist mémorisée 1 à 5 |
| M | Muet |
| F, F11, double-clic | Plein écran · Échap : quitter le plein écran |
| L | Afficher / masquer la liste des chaînes |
| H | Masquer / afficher toute l'interface |
| P, F2 | Paramètres |
| I | Afficher le HUD |
| V · U | Piste audio suivante · sous-titres suivants |
| X · W · Tab | PIP oui / non · échanger PIP et image principale · donner le son à l'autre image |
| J | Deux images côte à côte / retour à l'encart |
| G | Guide TV (dans le guide : R = programmer / déprogrammer l'émission choisie) |
| R · E | Enregistrer · fenêtre Enregistrements |
| B | Bordure fine / fenêtre normale |
| T | Taille prédéfinie suivante |
| Clic droit sur l'image | Menu (guide, enregistrement, langue, PIP, tailles, format d'image, arrêt auto, paramètres…) ; barre masquée, il contient en plus toutes les fonctions de la barre (chaînes, volume…) |
| Clic droit sur une chaîne | Regarder / enregistrer / encart / renommer / masquer |
| F2 · Alt+↑ / Alt+↓ | Dans ⚙ Paramètres › Chaînes : renommer · monter / descendre la chaîne choisie |

Différences avec Windows : pas de touche A (premier plan) — GTK 4 ne permet pas de garder une fenêtre au-dessus
des autres (sous GNOME : Alt+Espace › « Toujours au premier plan ») ; pas de moteur MPC-HC / MPC-BE ni de
bouton « Télécharger VLC » (libVLC vient des paquets de la distribution).

## Télécommande USB et manette

Une télécommande USB pour PC se présente comme un clavier. **OK** (Entrée) ouvre la liste des chaînes, même en plein écran : ↑ ↓
choisissent, OK regarde, Échap ou Retour annule. Touches multimédias prises en compte : lecture / pause, stop, piste ou chaîne
suivante / précédente, enregistrer, guide, info, retour, couleurs (rouge = enregistrer, vert = PIP, jaune = langue, bleu = guide). Sous
X11, celles dont le code dépasse 255 (CH±, OK, guide, info) n'arrivent pas aux applis : il faut Wayland.

Les manettes (Xbox, PlayStation, Nintendo…) sont lues directement dans `/dev/input/event*` (`src/pad.c`), sans bibliothèque ; le système
en donne l'accès à l'utilisateur de la session. Seule la fenêtre active réagit. Dans un menu ou un dialogue, la croix déplace le choix, A
valide, B ferme.

| Bouton | Action |
|---|---|
| Croix ou manche gauche | ← → : chaîne précédente / suivante · ↑ ↓ : volume |
| A (✕ sur PlayStation) | Pause / lecture ; OK dans une liste ou le guide |
| B (○) | Retour : ferme la liste ou la fenêtre, quitte le plein écran |
| X (□) | Enregistrer / arrêter ; dans le guide : programmer l'émission |
| Y (△) | Ouvrir / fermer le guide TV |
| LB · RB | Chaîne précédente / suivante ; 8 lignes d'un coup dans une liste |
| LT · RT | Image dans l'image · piste audio suivante |
| Start (Menu) | Ouvrir la liste des chaînes |
| Back (View) | Incrustation : chaîne, émission |
| Manche gauche · droit (clic) | Muet · plein écran |

**Choisir le rôle des touches** : Paramètres > onglet **Manette / télécommande**. Chaque appui y est affiché sans agir (« Reçu : X
→ … »), pour vérifier que la manette ou la télécommande est bien reconnue. Choisissez une action puis « Affecter… », et appuyez
sur la touche ou le bouton voulu ; « Effacer » retire les touches de l'action, « Tout rétablir » revient aux rôles d'origine. Les
chiffres restent réservés aux numéros de chaîne, et les flèches, OK et Retour gardent leur rôle dans les listes et le guide.

## Compiler

Debian 13 / Ubuntu 24.04 ou plus récent (GTK ≥ 4.14) :

```sh
sudo apt install meson ninja-build gcc pkg-config libgtk-4-dev libvlc-dev libcurl4-openssl-dev vlc-plugin-base
cd linux
meson setup build
meson compile -C build
meson test -C build          # tests du cœur (playlist, guide, JSON, pistes, noms de fichiers)
./build/homerun-player
```

Fedora : `gtk4-devel vlc-devel libcurl-devel` (VLC depuis RPM Fusion). Arch : `gtk4 vlc curl meson`.

Paquets : `sh packaging/make_dist.sh <version> build dist` → `HomeRunPlayer-<version>-linux-<arch>.tar.gz`
(avec `install.sh`, installe dans `~/.local` par défaut) et `HomeRunPlayer-<version>-linux-<arch>.deb`.

Les textes sont générés par `python3 tools/gen_strings.py` (→ `src/strings_ids.h`, `src/strings_gen.h`) ;
modifier la table du script, pas les fichiers générés.

## Installer

```sh
sudo apt install ./HomeRunPlayer-3.7-linux-amd64.deb
```

ou, depuis l'archive : `tar xzf HomeRunPlayer-3.7-linux-x86_64.tar.gz && ./HomeRunPlayer-3.7-linux-x86_64/install.sh`
(dépendances : `libgtk-4-1 libvlc5 vlc-plugin-base libcurl4t64`).

## Tests

- `tests/test_core.c` (`meson test`) : JSON, playlist M3U, guide paginé (faux réseau), clés de pistes,
  versions, noms de fichiers. Accepte en option un vrai `guide.json` et une vraie `lineup.m3u`.
- `tests/fake_tuner.py` : faux HDHomeRun local (mêmes adresses que `android/tools/fake_tuner.py`, scan
  simulé ~20 s). `--ts fichier.ts` sert un flux de test pour chaque chaîne ; `--real http://192.168.1.90:5004/auto`
  renvoie vers le vrai tuner (lecture seule). Playlist : `http://127.0.0.1:8090/lineup.m3u`.
  **Ne jamais lancer de scan sur le vrai tuner pour tester.**
- `tests/smoke.sh <binaire>` : essai de bout en bout sous Xvfb (faux tuner + flux de test généré par ffmpeg) :
  playlist chargée, dernière chaîne reprise, images affichées, capture d'écran.
  Puis essai du relais AC-4 : la chaîne 3 (image seule, comme une chaîne ATSC 3.0 pour VLC) doit être notée,
  relue par ffmpeg (`FFMPEG_AC4`, sinon celui du système) et ses images affichées.
  Ensuite le faux tuner sert des octets illisibles sur cette chaîne (`--bad-ac4`) : ffmpeg doit échouer et
  l'image afficher « Son AC-4 : ffmpeg s'est arrêté — … Invalid data found when processing input (code N) ».
  Enfin détection : sans adresse saisie, la requête UDP doit atteindre le faux tuner (`--udp`), dont la
  lineup est adoptée et chargée.
- `HR_NO_SPLASH=1` : sans l'animation de lancement (2 s, fondu ; `src/splash.c`).
- `HR_DEBUG=1 ./build/homerun-player` : messages de diagnostic (événements libVLC, taille de l'image, relais AC-4).
  `HR_AC4_DIR=<dossier>` : autre dossier pour le ffmpeg AC-4 (essais).

GitHub Actions : `.github/workflows/linux.yml` (ubuntu-24.04) compile, lance les tests et l'essai sous Xvfb,
construit le `.tar.gz` et le `.deb`, vérifie l'installation du `.deb` et publie l'artefact `HomeRunPlayer-linux`
(+ `smoke-test` : journaux et capture d'écran). Quand une release est publiée sur GitHub, le même workflow
y joint le `.tar.gz` et le `.deb` (il ne crée jamais de release lui-même).

`.github/workflows/ffmpeg-ac4-linux.yml` compile ffmpeg AC-4 (librempeg au commit figé, conteneur Alpine, binaire
entièrement statique), vérifie qu'il a le décodeur `ac4` et qu'il fait la conversion de l'appli (flux HTTP → image
copiée + son AC-3 sur la sortie standard), produit `ffmpeg-ac4-linux-x86_64.tar.gz` (ffmpeg, LICENSE.txt,
SOURCE.txt) et son SHA-256, puis essaie l'appli avec ce ffmpeg (`tests/smoke.sh`).  Lancement manuel avec
`publish` : l'archive est jointe à la pré-release `ffmpeg-ac4-3`.  L'archive publiée doit être celle dont
l'empreinte est dans `src/ac4.c` (`AC4_PKG_SHA`) : sinon l'appli la refuse ; après une nouvelle compilation,
mettre la constante à jour.

## Organisation

| Fichier | Rôle | Windows / Android |
|---|---|---|
| `src/main.c` | fenêtre principale, lecture, zapping, PIP, HUD, clavier | `vlcmaster.c`, `pip.h` / `MainActivity.kt` |
| `src/video.c` | image libVLC (vmem RV32) → `GdkMemoryTexture`, format d'image | — |
| `src/core.c`, `src/json.c` | playlist, guide, pistes, versions, noms de fichiers (sans GTK) | `guide_data.h` / `Net.kt`, `Guide.kt` |
| `src/net.c` | HTTP (libcurl), travaux en arrière-plan | WinINet / `Net.kt` |
| `src/tracks.c` | langues audio / sous-titres | `tracks.h` / `Tracks.kt` |
| `src/guide_ui.c` | grille du guide | `guide_ui.h` / `GuideActivity.kt` |
| `src/rec.c` | enregistrement, liste, lecteur | `record.h` / `RecordService.kt`… |
| `src/tuner_ui.c` | tuner, firmware, scan | `tuner.h` / `TunerActivity.kt` |
| `src/settings_ui.c`, `src/config.c` | Paramètres | `SettingsActivity.kt` |
| `src/update.c` | bandeau de nouvelle version | `update.h` / `Updater.kt` |
| `src/i18n.c`, `tools/gen_strings.py` | 6 langues | `lang.h`, `lang_table.h` / `gen_strings.py` |
| `src/discover.c` | détection des HDHomeRun (UDP 65001) ; paquet et CRC dans `core.c` | `discover.h` / — |
| `src/ac4.c` | son AC-4 (ATSC 3.0) : détection, relais ffmpeg, téléchargement | `ac4.h` / — |
| `src/xmltv.c` | guide XMLTV (`.xml`, `.gz`, `.zip`), lien avec les chaînes (sans GTK) | `xmltv.h` / — |
| `src/timeshift.c` | pause en différé : serveur local, segments temporaires | `timeshift.h` / — |
| `src/sched.c` | enregistrements programmés depuis le guide | `sched.h` / — |
| `src/splash.c` | animation de lancement | `splash.h` / `SplashView.kt` |

## Reste à faire / non vérifié

- Développé sous Windows sans WSL : l'interface GTK est compilée et essayée uniquement en intégration
  continue (Xvfb, flux de test : playlist chargée, dernière chaîne reprise, images affichées). Pas encore
  essayée sur un vrai bureau Linux ni avec le vrai HDHomeRun (le cœur — playlist, guide — a été vérifié sur
  les vraies données du tuner).
- Pas d'AppImage (GTK 4 + libVLC et ses plugins à embarquer) : `.deb` et `.tar.gz` utilisant les paquets du système.
- Décodage matériel : avec le rendu en mémoire, VA-API n'est utilisé que si libVLC sait recopier l'image ;
  sinon décodage logiciel. Désactiver « Décodage matériel » si l'image est verte ou saccadée.
- Enregistrements (programmés ou non) : ils s'arrêtent si l'appli est fermée (confirmation demandée).
- Pas de télécommande infrarouge / LIRC. Manette et télécommande USB : essayées avec une manette virtuelle (uinput), pas avec un
  vrai appareil.
- Bordure fine, tailles prédéfinies et fenêtre aux proportions de l'image : dépendent du gestionnaire de fenêtres (sous Wayland, la position n'est
  pas choisie par l'appli) ; non essayées sur un vrai bureau.
- Son AC-4 : relais essayé en intégration continue seulement (chaîne sans son lisible simulée) ; aucune vraie
  chaîne ATSC 3.0 n'a pu être essayée.  ffmpeg AC-4 fourni pour x86_64 uniquement.
