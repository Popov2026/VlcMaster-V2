# HomeRun Player — macOS

🇫🇷 Français · 🇬🇧 [English version](README.en.md)

Version macOS native (Swift + AppKit + VLCKit 3.7) du lecteur TV pour tuners HDHomeRun.
macOS 11 Big Sur ou plus récent, Mac Apple Silicon et Intel (appli universelle arm64 + x86_64).

## Fonctions

- **Animation de lancement** : au démarrage, l'icône s'anime 2 s (antennes, écran qui s'allume, nom et version), puis
  disparaît en fondu ; la lecture démarre dessous et un clic la ferme (`Sources/App/SplashView.swift`).
- **Détection du HDHomeRun** : bouton « Détecter le HDHomeRun » (⚙ Paramètres, sous l'adresse de la playlist).
  Protocole de SiliconDust : paquet UDP sur le port 65001 (type 0x0002, tous appareils, CRC32) envoyé deux fois à
  255.255.255.255 et à l'adresse de diffusion de chaque interface ; chaque réponse (type 0x0003, CRC vérifié) est
  confirmée par `http://IP/discover.json`. Un tuner : adopté (playlist `http://IP/lineup.m3u` rechargée, message
  « HDHomeRun trouvé : nom (IP) ») ; plusieurs : menu de choix ; aucun : message (même réseau, et autorisation
  *Réseau local* dans Réglages Système › Confidentialité et sécurité, macOS 15 et plus récent). Au démarrage, si aucune
  adresse n'a été saisie et que l'adresse par défaut ne répond pas, la détection est lancée sans rien demander et un
  tuner unique est adopté.
- **Lecture** : playlist `http://<ip>/lineup.m3u` (⚙ Paramètres, par défaut `http://192.168.1.90/lineup.m3u`),
  liste des chaînes avec le programme en cours, zapping (◀ ▶, ↑ ↓, Page préc./suiv., numéro au clavier),
  volume (barre, ← →, + −, M = muet), plein écran (F, double-clic, Échap pour sortir ; la barre réapparaît
  quand la souris bouge), reprise de la dernière chaîne, lecture automatique au démarrage (option ⚙ › Interface :
  sinon la chaîne est seulement sélectionnée), synchro audio (⚙ › Lecture, en ms, −10000 à 10000), nouvelle
  tentative automatique si le flux coupe (5 essais, puis message « tous les tuners sont peut-être occupés »).
  Sous chaque chaîne de la liste, une fine barre montre l'avancement de l'émission en cours.
- **Fenêtre** : ▲ Premier plan / ▽ Arrière-plan (bouton, touche A, menu TV ou ⚙ › Interface) ; **bordure fine**
  (B, menu TV, clic droit sur l'image ou ⚙) : fenêtre sans barre de titre, liseré de 2 points, on la déplace en
  glissant l'image, la barre de commandes se masque et revient en approchant la souris du bas (option ⚙ › Interface) ; **▣ Taille** (bouton ou Z = taille suivante, ⌥-clic ou clic droit sur l'image = liste) :
  l'image prend exactement une taille prédéfinie, en pixels de l'écran (`1080p, 720p, 480p, 240p` par défaut, ou
  `1280x720`…, ⚙ › Interface), dans la limite de l'écran (message « limitée par l'écran »).
  **Barre de commandes** au choix (⚙ › Interface) : automatique (masquée en plein écran, de retour près du bas de
  l'image), toujours visible, ou masquée (clic droit sur l'image, fenêtre en bordure fine). Elle apparaît par-dessus
  l'image, qui ne bouge pas, et seulement si la souris est sur la fenêtre.
  Tirer un **coin ou un bord de l'image** (le curseur se change en flèches), ou un bord de la fenêtre, règle sa taille en gardant les proportions de l'image affichée ;
  la fenêtre ainsi ajustée le reste quand le format de l'image, la liste ou le cadre changent. Fenêtre étroite : les boutons de la barre passent en icônes. **H** masque la
  liste et la barre (H ou C les fait revenir).
- **Guide TV** (G) : `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php`, pages enchaînées
  avec `&Start=` jusqu'à ~24 h, en **IPv4** (framework Network : en IPv6, que macOS préfère, le service ne reconnaît
  pas le tuner ; si l'IPv4 est injoignable, requête ordinaire) ; une réponse qui n'est pas un guide est affichée
  (« réponse inattendue (N octets) : début… ») ; grille horaire (colonne des chaînes et heures fixes), logos des chaînes (guide HDHomeRun ou `<icon>` d'un guide XMLTV) ; un clic sur une chaîne (colonne de gauche) la lance ;
  une case → détails,
  Regarder, Enregistrer (émission en cours) ou Programmer l'enregistrement (émission à venir). Clavier dans la
  grille : flèches (chaîne, émission précédente / suivante), Page préc./suiv., Entrée = regarder, Espace = détails,
  Début = maintenant, Échap = fermer ; à l'ouverture, la case de la chaîne regardée est choisie.
- **Image** : molette = volume ; Espace = pause / lecture ; X ou ⌘. = arrêt (libère le tuner, Espace relance) ;
  ⌫ = dernière chaîne regardée ; I = incrustation (chaîne, programme, heure,
  résolution, volume) ; durée de l'incrustation au zapping et au volume réglable (⚙ › Interface, 0 = aucune) ;
  clic droit = format d'image, désentrelacement, PIP, arrêt auto… et toutes les fonctions de la barre quand elle est masquée.
- **Langues** (L = menu, V = audio suivant, U = sous-titres suivants) : VF, VO (`qaa`), audiodescription
  (`qad`), sous-titres DVB ; le choix est mémorisé et réappliqué sur les autres chaînes.
- **Enregistrement** (R) : copie du flux en `.ts` « AAAA-MM-JJ HHhMM - Chaîne - Émission.ts », jusqu'à la fin
  de l'émission + marge, 30 min…3 h ou sans limite ; nouvelles tentatives si le flux coupe ; la mise en veille
  est empêchée pendant l'enregistrement. Liste (E) : arrêter, lire avec reprise de la position, lire depuis le
  début, mettre à la corbeille (récupérable), ouvrir le dossier. Dossier par défaut : `~/Movies/HomeRun Player`
  (modifiable dans ⚙). Les enregistrements programmés démarrent avant le début selon la marge réglée en secondes (⚙ ; 60 s par
  défaut, ainsi que la marge après la fin) si l'appli est ouverte (elle peut être réduite) ;
  tant qu'une programmation attend, la mise en veille automatique est bloquée ; une émission manquée (appli fermée,
  ordinateur en veille) est signalée, au démarrage suivant le cas échéant ; quitter demande confirmation.
- **PIP** (P) : seconde chaîne en encart (2ᵉ tuner), rouverte au démarrage si elle était restée ouverte ; cliquer une image lui donne le son ; inverser
  (double-clic sur l'encart), déplacer (4 coins), taille de l'encart 15 à 50 % de la largeur de l'image (clic droit
  sur l'encart ou ⚙ › Interface), coin et taille repris au démarrage ; liseré orange quand l'encart a le son ;
  dans la liste, badges « TV » (image principale) et « PIP », « ♪ » = celle qui a le son. « Fenêtre flottante » : l'image principale passe dans une
  petite fenêtre toujours au-dessus, sur tous les espaces (voir limites).
  **À la souris** : tirer l'encart le cale dans le coin le plus proche ; au survol, la barre « ◀ chaîne ▾ ▶ » change sa
  chaîne sans toucher au son (clic sur le nom = liste).
- **Côte à côte** (J, ⇧⌘J, bouton ◫) : les deux chaînes à la même taille, liseré orange sur celle qui a le son ; J revient à
  l'encart, Tab donne le son à l'autre image, W échange les deux. Choix gardé au démarrage.
- **À propos et contact** (menu HomeRun Player, clic droit sur l'image, bas de ⚙) : version, page du projet, adresse pour les
  questions et les bugs.
- **Tuner** (T, ou ⚙ › Tuner HDHomeRun) : nom, modèle, firmware, mise à jour disponible (à installer depuis la
  page du tuner), scan des chaînes (`lineup.post?scan=start`, suivi `lineup_status.json`, arrêt) ; la liste des
  chaînes est rechargée à la fin du scan.
- **Mises à jour** : bandeau si la dernière release GitHub (`Popov2026/VlcMaster-V2`) est plus récente **et**
  contient un `.dmg` ; vérifié au démarrage puis toutes les 12 h ; « Télécharger » ouvre le navigateur,
  « Nouveautés » la page de la release, « Ignorer » masque cette version.
- **Pause en différé** (option, ⚙ › Lecture, désactivée par défaut) : Espace met en pause et garde le direct en
  mémoire ; à la reprise, l'émission continue là où elle s'était arrêtée. Compteur en haut à droite de l'image :
  « En pause · différé −05:12 », puis « Différé −05:12 · Direct ▶ ». Retour au direct : touche D, clic sur le
  compteur, clic droit sur l'image › *Retour au direct*, ⇧⌘D, ou changement de chaîne. Différé limité à 30 min (la
  lecture reprend alors). L'appli lit le flux du tuner en continu et le sert à VLC par un serveur local
  (`127.0.0.1`, `/live/<génération>`), en segments temporaires de 32 Mo dans `$TMPDIR/HomeRunPlayer-timeshift`,
  effacés dès qu'ils sont lus, au retour au direct, au zapping et à la fermeture (et ceux d'une session interrompue
  au démarrage suivant). Un seul tuner utilisé ; chaînes du tuner seulement, pas sur le relais AC-4.
- **Un seul tuner pour regarder et enregistrer** : la chaîne regardée en cours d'enregistrement est lue depuis le
  fichier de l'enregistrement (≈ 0,5 s derrière le direct), la pause garde le différé même sans l'option ; à la fin
  de l'enregistrement, le tuner prend le relais sans trou (pas sur le relais AC-4).
- **Chaînes ATSC 3.0 chiffrées** (États-Unis) : montrées avec un cadenas 🔒 d'après `lineup.json`, mais illisibles ici : elles
  ne sont lisibles que sur un appareil qui a les licences ATSC 3.0.  La version Android sait les lire sur un tel appareil (à l'essai).
  Le zapping les saute ; ⚙ › Chaînes permet de les masquer.
- **Son ATSC 3.0 (AC-4, États-Unis)** : Pourquoi un ffmpeg séparé ? Le décodage du Dolby AC-4 est soumis à une licence Dolby payante : si HomeRun Player intégrait ce décodeur, il ne pourrait pas rester gratuit.
  L'appli n'en contient donc aucun : c'est l'outil ffmpeg, programme séparé installé seulement à la demande, qui
  décode l'AC-4.  VLCKit 3 ne décode pas le Dolby AC-4 (image sans son). 4 s après le
  début d'une chaîne, si l'image est là sans aucune piste son lisible par VLC, la chaîne est notée AC-4.
  Option ⚙ › *Son ATSC 3.0* : « Télécharger ffmpeg AC-4 et activer » installe `ffmpeg-ac4-macos-universal.zip`
  (pré-release `ffmpeg-ac4-3`, SHA-256 vérifié) dans `~/Library/Application Support/HomeRun Player/ffmpeg-ac4-3/`.
  Une chaîne AC-4 est alors relue par un relais : ffmpeg lit le flux du tuner, copie l'image, convertit le son
  en AC-3, et un petit serveur HTTP local (`127.0.0.1`, `/ac4/<génération>`) passe le résultat à VLC.
  ffmpeg est arrêté au zapping, à l'arrêt et à la fermeture.
  Seconde image (encart ou côte à côte) : son converti seulement quand on l'écoute ; elle redémarre alors une fois.
  Langues : une seule langue est convertie, celle choisie avec ♫ Langue (sinon la première) : deux fois moins de travail pour le processeur quand la chaîne en a deux. En choisir une autre relit la chaîne ; les enregistrements gardent toutes les langues.
  Enregistrements : une chaîne AC-4 est enregistrée par ffmpeg avec le son converti en AC-3 (image copiée, piste
  AC-4 d'origine non gardée) ; la regarder pendant l'enregistrement lit ce fichier (un seul tuner, un seul ffmpeg),
  le relais reprend à la fin de l'enregistrement. Sans l'option : message « Son AC-4 (ATSC 3.0) illisible… ».
  Si ffmpeg s'arrête, l'image affiche sa cause à la place du seul « Flux interrompu » :
  « Son AC-4 : ffmpeg s'est arrêté — Connection to tcp://…:5004 failed: Connection refused (code 1) » (première
  erreur `[error]`/`[fatal]` du dernier lancement, sinon sa dernière ligne utile, et le code de sortie ou le signal),
  ou « Son AC-4 : ffmpeg n'a pas pu démarrer (…) » ; les nouvelles tentatives gardent ce message.
- **Journaux AC-4** (⚙ › Son ATSC 3.0 › *Journaux AC-4…*, ouverts dans Console ; bornés à 4 Mo, l'ancien en `.old`) :
  - `$TMPDIR/HomeRunPlayer-ac4.log` : ce que fait l'appli, horodaté à la milliseconde — en-tête de session (version,
    option, ffmpeg présent ou non avec chemin, taille, droits, architectures, quarantaine ; architecture de l'appli,
    Rosetta, modèle du Mac), pistes vues par la détection et décision, relais (chaîne, source, génération, adresse
    locale), chaque connexion de VLC (acceptée ou 404), lancement de ffmpeg (ligne de commande complète et pid, ou
    l'échec de `Process.run`), délai avant les premiers octets, octets relayés toutes les 30 s, fin du relais (raison,
    Ko, durée, code de sortie ou signal de ffmpeg), événements de VLCKit pendant le relais, téléchargement et SHA-256 ;
  - `$TMPDIR/HomeRunPlayer-ffmpeg.log` : la sortie de ffmpeg (`-loglevel level+verbose -stats -stats_period 10`),
    en ajout, chaque lancement précédé de « === date HomeRun Player version — ligne de commande ».
  - **Coupures du son** (`HomeRunPlayer-ac4.log`) : celles que l'appli détecte sont notées avec l'heure et leur cause probable (trou dans le flux,
    attente du réseau, réception du tuner, erreurs de ffmpeg, processeur, son arrivé trop tard) ; bilan toutes les 30 s.
  - Bouton *Envoyer au développeur…* : réunit la fin des deux journaux dans `HomeRunPlayer-log.txt` et ouvre un e-mail à
    contact.popovradio@gmail.com ; le fichier est joint
    quand la messagerie le permet, sinon montré dans le Finder ; rien ne part sans vous.
  - Pour les lire : bouton *Journaux AC-4…*, ou dans Terminal :
    `cat "$TMPDIR/HomeRunPlayer-ac4.log"` et `cat "$TMPDIR/HomeRunPlayer-ffmpeg.log"`
    (`open -R "$TMPDIR/HomeRunPlayer-ac4.log"` les montre dans le Finder).
- **Format de l'heure** (⚙ › Interface) : celui du système (par défaut, réglage 12/24 h de macOS), 24 heures (20:30)
  ou 12 heures (8:30 PM), pour toutes les heures affichées (guide, liste, incrustation, enregistrements,
  programmations) ; dates jour/mois dans l'ordre du système (mois d'abord aux États-Unis).
- **Playlists IPTV** (fichier ou adresse M3U) : menu des groupes (`group-title`) au-dessus de la liste, montré
  dès qu'il y a au moins deux groupes dont un nommé ; choix mémorisé par playlist, et au premier chargement
  le groupe des chaînes du pays de l'utilisateur (`tvg-country`). Les liens YouTube, Dailymotion et Twitch
  (rarement lisibles) sont masqués ; clic droit sur la liste pour les afficher. Une chaîne IPTV qui n'a jamais
  montré d'image n'est pas relancée en boucle : message « Cette chaîne ne répond pas… ».
- **5 playlists mémorisées** (⚙ Paramètres : menu *Playlist*, champ *Nom*) : le tuner, une ou plusieurs listes IPTV…
  Chacune garde son nom, son adresse, son guide TV et sa dernière chaîne. On passe de l'une à l'autre par le menu
  au-dessus de la liste des chaînes (affiché dès qu'il y en a deux), par **⌘1 … ⌘5** ou par Télévision › Playlists.
- **Chaînes à son goût** (⚙ › *Chaînes…*, comme l'onglet « Chaînes » de Windows) : toutes les chaînes avec une case
  (décochée = masquée de la liste, du zapping et des groupes), ▲ Monter / ▼ Descendre (⌥↑ / ⌥↓), Renommer (F2),
  Nom d'origine, Tout afficher ; double-clic = regarder. Aussi au clic droit sur la liste : *Renommer…*, *Masquer
  de la liste*. Clé = hash FNV-1a de l'adresse du flux (comme Windows et Linux), donc valable pour les 5 playlists :
  modifier une playlist garde les réglages des autres. Le guide reste relié par le nom d'origine.
- **Guide TV XMLTV** (un par playlist) : adresse http(s) ou fichier `.xml`, `.xml.gz` ou `.zip` (bouton *Choisir…*),
  décompressé par le système (framework Compression). Sans adresse : le guide annoncé par la playlist
  (`#EXTM3U url-tvg` / `x-tvg-url`, celui du pays si elle en annonce plusieurs), sinon le guide SiliconDust du tuner.
  Chaînes reliées par `tvg-id`, sinon par leur nom (sans accents ni ponctuation, « HD » ignoré, « + » = « plus »),
  sinon par le début d'un nom du guide (6 caractères au moins, noms tronqués par le tuner). Programmes de 6 h avant
  à 4 jours après maintenant, guide retéléchargé au plus toutes les 6 h ; le nombre de chaînes reliées s'affiche à
  côté de la case *Guide TV* et dans la fenêtre Guide.
- **6 langues** (fr, en, es, de, it, pt) : langue du système, ou forcée dans ⚙ (au prochain démarrage).
  Textes générés par `tools/gen_strings.py` (table reprise de `src/lang_table.h`, comme la version Android).

Raccourcis avec ⌘ dans le menu « Télévision » (⌘1 … ⌘5 playlists, ⌘G guide, ⌘E enregistrements, ⌘R enregistrer, ⌘L langue,
⌃⌘F plein écran, ⌥⌘P fenêtre flottante, ⇧⌘J côte à côte, ⇧⌘T tuner, ⇧⌘R recharger la playlist, ⌘. arrêt, ⌘, paramètres). **F1** ou ⌘? affiche la liste des touches.

## Télécommande USB et manette

Entrée (touche OK d'une télécommande USB) ouvre la liste des chaînes, même en plein écran : ↑ ↓ choisissent, Entrée regarde, Échap
annule. Les touches multimédias (lecture / pause, piste suivante / précédente = chaîne) passent par le centre de contrôle de macOS
(MediaPlayer). Manettes (Xbox, PlayStation, Switch Pro…) par GameController (`Sources/App/Remote.swift`), appli au premier plan :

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

## Fichiers

| Fichier | Rôle | Équivalent Windows |
|---|---|---|
| `Sources/Core/*.swift` | cœur sans interface : HTTP, playlist, guide, tuner/scan, mises à jour, noms de fichiers, pistes | `guide_data.h`, `tuner.h`, `update.h`, `record.h`, `tracks.h` |
| `Sources/App/MainWindow.swift` | lecture, liste, zapping, volume, PIP, bandeau, clavier | `vlcmaster.c`, `pip.h` |
| `Sources/App/GuideWindow.swift` | grille du guide | `guide_ui.h` |
| `Sources/App/ChannelsWindow.swift` | renommer, masquer, réordonner les chaînes (`ChannelPrefs` dans `Playlist.swift`) | onglet Chaînes de `vlcmaster.c` |
| `Sources/Core/Xmltv.swift`, `Sources/Core/PlaylistSlots.swift` | guide XMLTV (gzip/zip, analyse, liaison des chaînes), 5 playlists mémorisées | `xmltv.h`, `guide_data.h` |
| `Sources/App/Recorder.swift` | enregistrements et programmation | `record.h`, `sched.h` |
| `Sources/App/RecordingsWindow.swift` | liste et lecteur des enregistrements | `record.h` |
| `Sources/Core/Timeshift.swift` | pause en différé : serveur local, segments, compteur | `timeshift.h` |
| `Sources/Core/Discover.swift` | détection des HDHomeRun (UDP 65001, CRC32, discover.json) | `discover.h` |
| `Sources/Core/Ac4.swift`, `Sources/App/Ac4Support.swift` | son AC-4 : détection, installation du zip, relais local ffmpeg, option | `ac4.h` |
| `Sources/App/SplashView.swift` | animation de lancement | `splash.h` |
| `Sources/App/TunerWindow.swift`, `SettingsWindow.swift`, `TracksMenu.swift`, `TVPlayer.swift`, `AppDelegate.swift`, `L10n.swift` | tuner, paramètres, langues, lecteur VLCKit, menus, textes et réglages | |
| `Resources/*.lproj/Localizable.strings` | textes (générés) | `lang_table.h` |
| `project.yml` | projet Xcode (XcodeGen) | `build.bat` |
| `Package.swift`, `Tests/` | tests du cœur (`swift test`) | |
| `tools/` | `fetch_vlckit.sh`, `make_icon.sh`, `gen_strings.py`, `fake_tuner.py` | |

## Compiler

**GitHub Actions** : `.github/workflows/macos.yml` (runner `macos-15`) lance les tests du cœur contre le faux
tuner, compile l'appli universelle et publie l'artefact `HomeRunPlayer-macos` (`HomeRunPlayer-<version>-macos.dmg`).
Lancement manuel possible (« Run workflow ») avec un numéro de version. Quand une release est publiée
sur GitHub, le workflow compile avec la version du tag et joint le `.dmg` à cette release
(`gh release upload --clobber`) ; il ne crée jamais de release lui-même.

**Sur un Mac** (Xcode 15+ et `brew install xcodegen`), depuis `macos/` :

```bash
./build.sh            # ou ./build.sh 3.7
```

Le script télécharge VLCKit 3.7.3 (archive officielle VideoLAN, SHA-256 vérifié) dans `Vendor/`, crée l'icône
depuis `res/app.ico`, génère `HomeRunPlayer.xcodeproj`, compile avec `xcodebuild`, signe ad hoc et crée
`dist/HomeRunPlayer-<version>-macos.dmg`. Pour travailler dans Xcode : `tools/fetch_vlckit.sh && xcodegen generate`,
puis ouvrir `HomeRunPlayer.xcodeproj`.

Après modification de la table des textes : `python3 tools/gen_strings.py`.

### ffmpeg AC-4

`.github/workflows/ffmpeg-ac4-macos.yml` compile ffmpeg depuis [librempeg](https://github.com/librempeg/librempeg)
(commit fixé `d921505c`, décodeur AC-4) pour arm64 et x86_64, réunis par `lipo`, signé ad hoc. Mêmes options que
la version Windows (`--enable-gpl --enable-version3 --enable-agpl`, `--disable-everything` puis http/tcp/file/pipe,
mpegts, décodeurs ac4/ac3/eac3/aac/mp2/mp3, encodeur ac3), sans dépendance autre que libSystem. Vérifications :
décodeur `ac4` présent (x86_64 lancé par Rosetta), conversion test (h264 + aac → image copiée + ac3), test du relais
de l'appli (`swift test --filter Ac4Tests` avec ce ffmpeg). Artefact `ffmpeg-ac4-macos-universal` (zip : `ffmpeg`,
`LICENSE.txt` AGPL v3, `SOURCE.txt`) et son SHA-256, inscrit dans `Ac4.zipSHA` (`Sources/Core/Ac4.swift`) : zip de
l'exécution 53015078438, SHA-256 `6a4c0292d16e18c0c274728969ea8421639b7748b39c2e6c9143da0ba16a3d65`.

Publication (avec accord) : « Run workflow » avec `publish` coché **et** `from_run` = numéro de l'exécution dont le
SHA-256 est inscrit dans l'appli : le zip de cette exécution est joint à la pré-release `ffmpeg-ac4-3` sans recompiler
(une nouvelle compilation donnerait une autre empreinte).

## Installer

Ouvrir le `.dmg` et glisser *HomeRun Player* dans *Applications*. L'appli n'est **pas signée par Apple**
(signature ad hoc seulement) : au premier lancement, macOS la bloque. Ouvrir alors
*Réglages Système › Confidentialité et sécurité* › « Ouvrir quand même » (macOS 15), ou clic droit › Ouvrir
(macOS 14 et avant). En Terminal : `xattr -dr com.apple.quarantine "/Applications/HomeRun Player.app"`.
macOS demande aussi l'accès au **réseau local** (nécessaire pour joindre le tuner).

## Tests

- `swift test` : playlist M3U, fusion des pages du guide, comparaison de versions, noms de fichiers,
  clés de pistes. Avec `FAKE_TUNER=http://127.0.0.1:8090` (faux tuner lancé par
  `python3 tools/fake_tuner.py 8090`) : infos du tuner, scan complet, arrêt du scan, guide paginé.
  Le test refuse toute adresse autre que `127.0.0.1` / `localhost` : jamais de scan sur un vrai tuner.
- Détection (`DiscoverTests`) : paquet et CRC32 (valeurs de référence de zlib), analyse des réponses (bonne, CRC faux,
  requête, tronquée), échange UDP avec un faux tuner sur `127.0.0.1` (réponse en double comptée une fois).
- Son AC-4 (`Ac4Tests`) : détection par codecs, installation d'un zip (SHA-256 bon et mauvais), relais local avec un
  faux ffmpeg (flux servi, ancienne génération refusée, ffmpeg arrêté au zapping et à l'arrêt) ; avec le vrai ffmpeg
  AC-4 dans `ffmpeg-ac4-macos.yml` (`FFMPEG_AC4`, `AC4_SRC`) : flux MPEG-TS relayé, son converti en AC-3.
- Enregistrements AC-4 (`Ac4RecTests`) : faux ffmpeg dont la sortie est ajoutée au fichier, ffmpeg qui s'arrête, ffmpeg
  qui ne peut pas démarrer.
- Erreur et journaux AC-4 (`Ac4ErrorTests`) : extraction de l'erreur à afficher, architectures Mach-O, journal
  horodaté et rotation à 4 Mo, faux ffmpeg qui échoue (cause et code affichés, un en-tête par lancement), ffmpeg
  absent (503, « n'a pas pu démarrer ») ; dans `macos.yml`, le **vrai ffmpeg AC-4 de la release** (zip téléchargé,
  SHA-256 vérifié) : tuner injoignable (« Connection refused »), flux invalide (« Invalid data found… ») et relais de
  bout en bout (faux tuner → ffmpeg → relais → client HTTP, son MPEG-1 converti en AC-3), messages en annotation.
- `tools/fake_tuner.py` est une copie de celui de la version Android, avec en plus `/fake_guide.php`
  (imitation du service guide).

## Limites et points non vérifiés

Développé **sans Mac** : la CI compile et teste. L'appli a été lancée sur le Mac virtuel de GitHub (macOS 15, 3.18) : liste et programmes,
touches, dernière chaîne, arrêt, encart rouvert, bordure fine et souris vérifiés ; **l'image n'a pas pu l'être** (pas d'OpenGL accéléré
sur cette machine). Jamais essayée sur un Mac personnel.

- Non testés (aucun Mac) : la lecture VLCKit (image, son, décodage matériel
  VideoToolbox, désentrelacement), le plein écran, l'image du PIP, la fenêtre flottante, l'animation de lancement, la lecture des
  enregistrements et la reprise, la mise en veille empêchée, la demande d'accès au réseau local,
  l'installation du `.dmg` non signé.
- Testé en CI (après le premier push) : compilation universelle, logique du cœur, logique du scan et du guide
  contre le faux tuner. Scan réel volontairement jamais lancé.
- **PIP système** : VLCKit 3 ne permet pas le PIP natif de macOS (AVKit) ; remplacé par une fenêtre
  flottante toujours au-dessus. Le PIP natif demanderait VLCKit 4 (encore en alpha).
- Son AC-4 : aucun vrai flux AC-4 testé (pas de tuner ATSC 3.0) ; la détection sur VLCKit et le relais dans
  l'appli n'ont pas tourné sur un Mac. Si l'appli plante, ffmpeg s'arrête de lui-même à sa prochaine écriture (sortie fermée).
- Enregistrements programmés : seulement si l'appli est ouverte (pas d'agent en arrière-plan).
- La mise à jour du firmware du tuner se fait depuis sa page web (bouton « Page du tuner »), comme sous Android.
- Appli non signée/notarisée par Apple : avertissement Gatekeeper au premier lancement.
- Redimensionnement par le bord droit : vérifié sur le Mac virtuel ; par les coins de l'image : jamais essayé.
- Manette et touches multimédias : compilées, jamais essayées sur un vrai Mac avec un vrai appareil.
