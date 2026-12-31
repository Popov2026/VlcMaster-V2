# HomeRun Player — Android

🇫🇷 Français · 🇬🇧 [English version](README.en.md)

Version Android native (Kotlin + libVLC `org.videolan.android:libvlc-all` 3.x) du lecteur TV
pour tuners HDHomeRun. Téléphones, tablettes et Android TV (télécommande / D-pad), Android 5.0+.

## Fonctions

- **Animation de lancement** : au démarrage, l'icône s'anime 2 s (antennes, écran qui s'allume, nom et version), puis
  disparaît en fondu ; la lecture démarre dessous et un appui la ferme (`SplashView.kt` ; pas de nouveau à la rotation).
- **Lecture** : playlist `http://<ip>/lineup.m3u` (⚙ Paramètres, défaut `http://192.168.1.90/lineup.m3u`) ou fichier M3U
  de l'appareil (⚙ › « Choisir un fichier playlist »),
  liste des chaînes avec programme en cours, zapping (◀ ▶, glisser horizontal, D-pad haut/bas,
  CH+/CH−, chiffres), volume (barre, glisser vertical à droite, M = muet), plein écran,
  reprise de la dernière chaîne, lecture automatique ou non au démarrage (⚙), nouvelle tentative automatique si le flux coupe.
- **Menu de l'image** (appui long sur l'image ou bouton ⋮) : arrêt / lecture, dernière chaîne, langues, format d'image,
  désentrelacement, PIP, liste des raccourcis et des gestes.
- **Guide TV** (G) : `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php` (jusqu'à ~24 h),
  grille horaire (doigt ou D-pad), logos des chaînes (guide HDHomeRun ou `<icon>` d'un guide XMLTV) ; une case → détails, Regarder, Enregistrer.
- **Langues** (L, V = audio suivant, U = sous-titres) : VF, VO (qaa), audiodescription (qad), sous-titres DVB ;
  le choix est mémorisé et réappliqué sur les autres chaînes.
- **Enregistrement** (R) : copie du flux en `.ts` « AAAA-MM-JJ HHhMM - Chaîne - Émission.ts », jusqu'à la fin
  de l'émission + marge, 30 min…3 h ou sans limite ; service au premier plan (continue appli fermée).
  Liste (E) : arrêter, lire avec reprise de position, supprimer. Dossier :
  `Android/data/fr.popov.homerun/files/Movies` (effacé si l'appli est désinstallée), ou au choix (⚙ › « Dossier des
  enregistrements ») une carte SD, une clé USB, ou le dossier public Films (Android 11 et plus, gardé après désinstallation).
- **Un seul tuner pour regarder et enregistrer** : la chaîne regardée en cours d'enregistrement est lue depuis le
  fichier de l'enregistrement (≈ 0,5 s derrière le direct), la pause garde le différé même sans l'option ; à la fin
  de l'enregistrement, le tuner prend le relais sans trou (pas sur le relais AC-4).
- **PIP** (P) : seconde chaîne en encart (2ᵉ tuner) ; toucher une image lui donne le son ; inverser, déplacer.
  Resté ouvert, il est rouvert au démarrage ; repères **TV** / **PIP** dans la liste, ♪ sur la chaîne qui a le son.
  Bouton Accueil → PIP système Android.
  **Au doigt ou à la souris** : tirer l'encart le cale dans le coin le plus proche ; toucher son étiquette (ou le survoler à la
  souris) montre la barre « ◀ chaîne ▾ ▶ », qui change sa chaîne sans toucher au son (nom = liste).
  **Côte à côte** (bouton ◫, touche J, ou menu PIP) : les deux chaînes à la même taille, l'une sur l'autre si l'écran est debout ;
  liseré bleu sur celle qui a le son ; J revient à l'encart. Choix gardé au démarrage.
  Décodage de l'encart : automatique, matériel ou logiciel (⚙). En automatique, les boîtiers à puce Amlogic, dont le
  second décodeur vidéo donne souvent une image verte ou saccadée, décodent l'encart par le processeur, sauf en HEVC.
  Les chaînes HEVC sont retenues : leur encart s'ouvre ensuite directement avec le décodeur matériel. Le son de l'image qu'on
  n'écoute pas n'est pas décodé. Le journal (⚙ › Journaux AC-4) donne le décodage choisi et la charge du processeur avec deux images.
- **Tuner** (⚙ › Tuner HDHomeRun) : modèle, firmware, mise à jour disponible, scan des chaînes
  (`lineup.post?scan=start`, suivi `lineup_status.json`, arrêt).
- **Son AC-4 (chaînes ATSC 3.0, États-Unis)** : libVLC 3 ne décode pas le Dolby AC-4 (image sans son).
  Pourquoi un ffmpeg séparé ? Le décodage du Dolby AC-4 est soumis à une licence Dolby payante : si HomeRun Player intégrait ce décodeur, il ne pourrait pas rester gratuit. L'appli n'en contient donc aucun : c'est l'outil ffmpeg, programme séparé
  (fourni à côté de l'appli dans l'apk et lancé seulement si l'option est activée), qui décode l'AC-4.
  Les **enregistrements** d'une chaîne AC-4 passent aussi par ffmpeg : son converti en AC-3 (image copiée, piste
  AC-4 d'origine non gardée) ; regarder la chaîne pendant l'enregistrement lit ce fichier (un seul tuner).
  Une chaîne dont l'image passe sans aucune piste son lisible est repérée après 4 s ; avec l'option
  ⚙ › « Son des chaînes ATSC 3.0 » (désactivée par défaut), elle est relue par **ffmpeg inclus dans l'APK**
  (librempeg, décodeur AC-4), qui garde l'image et convertit le son en AC-3, servi à libVLC par un petit
  serveur HTTP local (127.0.0.1).
  Seconde image (encart ou côte à côte) : son converti seulement quand on l'écoute ; elle redémarre alors une fois.
  Licence (AGPL v3) et source : ⚙ › « ffmpeg :
  licence et source ».  Code : `Ac4.kt` (↔ `src/ac4.h` sous Windows).
  - **Journaux** (⚙ › « Journaux AC-4… » : affichage, puis *Envoyer au développeur…* : e-mail à
    contact.popovradio@gmail.com avec le journal joint ; sans messagerie (boîtier TV), l'appli affiche une adresse à ouvrir
    sur un téléphone ou un PC du même réseau pour télécharger le journal, tant que la fenêtre reste ouverte ;
    *Partager* l'envoie à une autre appli) — dans le dossier privé de l'appli (`/data/data/fr.popov.homerun/files/`),
    bornés à 4 Mo (l'ancien gardé en `.old`) :
    `HomeRunPlayer-ac4.log` (version, ABI et ffmpeg présent, pistes vues par la détection, relais, connexions de
    libVLC, ligne de commande et pid de ffmpeg, octets relayés, fin et code de sortie, événements de libVLC) et
    `HomeRunPlayer-ffmpeg.log` (ffmpeg en `-loglevel level+verbose`, statistiques toutes les 10 s, chaque
    lancement précédé d'un en-tête `===`).  Sans l'appli : `adb shell run-as fr.popov.homerun cat
    files/HomeRunPlayer-ac4.log` (version de débogage) ou `adb logcat -s HomeRun-AC4`.
  - **Coupures du son** dans `HomeRunPlayer-ac4.log` : celles que l'appli détecte sont notées avec l'heure et leur cause probable (trou dans
    le flux, attente du réseau, réception du tuner, erreurs de ffmpeg, processeur, son arrivé trop tard) ; bilan toutes les 30 s.
  - **Erreur à l'écran** : si ffmpeg s'arrête, l'image affiche « Son AC-4 : ffmpeg s'est arrêté — <première
    erreur de ffmpeg> (code N) » (ou « ffmpeg n'a pas pu démarrer (…) »), gardé pendant les nouvelles tentatives.
  - **AC-4 direct** (⚙ › « Son AC-4 direct », désactivé par défaut) : certains boîtiers n'ouvrent aucun décodeur AC-4 aux applis
    mais acceptent ce son tel quel sur leur sortie audio, où la puce Dolby du boîtier ou la télé le décode (Android 10 au
    minimum ; l'option est grisée sinon).  La chaîne est alors lue par Media3 (`DashPlayer.kt`) sans ffmpeg, donc presque
    sans charge pour le processeur.  Image principale seulement ; la seconde image passe toujours par le décodeur de l'appareil
    ou ffmpeg.  Le volume se règle sur la télé (0 dans l'appli coupe bien le son) ; ni sous-titres, ni pause en différé.
    En cas d'échec sur une chaîne, retour à la conversion jusqu'à la fermeture de l'appli.
  - **Langues** : une seule langue est convertie, celle choisie avec ♫ Langue (sinon la première) : deux fois moins de travail pour le processeur quand la chaîne en a deux. En choisir une autre relit la chaîne ; les enregistrements gardent toutes les langues.
  - **Décodeur de l'appareil** : si le boîtier ouvre un décodeur AC-4 aux applis (`audio/ac4` de MediaCodec), il est
    essayé d'abord, sans ffmpeg (⚙ pour le désactiver) : `Ac4Remux.kt` remplace les pistes AC-4 du flux par du PCM
    (SMPTE 302M) lu par libVLC. S'il échoue, ffmpeg prend la suite, s'il est activé. Les enregistrements passent
    toujours par ffmpeg. Le journal AC-4 liste les décodeurs de l'appareil.
- **Chaînes ATSC 3.0 chiffrées** (États-Unis, à l'essai) : absentes de `lineup.m3u`, elles sont lues dans `lineup.json`
  (`DashStreamURL`) et montrées avec un cadenas 🔒 (⚙ pour les cacher).  Elles ne sont lisibles que si l'appareil a reçu
  de son fabricant les licences Widevine ATSC 3.0 ; sinon un message le dit.  L'appli ne déchiffre rien elle-même : le
  module Widevine de l'appareil s'en charge.  `Dash.kt` reçoit l'archive « dashstream » du tuner, `DashPlayer.kt` la lit
  avec Media3 ; les autres chaînes restent sur libVLC.  Image principale seulement : ni encart, ni côte à côte, ni
  enregistrement, ni pause en différé.  Son AC-4 : seulement si l'appareil a un décodeur.  Tout est noté dans le journal
  AC-4.  Essayé avec `tools/fake_tuner.py 8090 --dash dossier` (flux non chiffré) ; confirmé par un utilisateur
  sur un boîtier GTMEDIA X1.
- **À propos et contact** (en bas de ⚙) : version, page du projet, adresse pour les questions et les bugs.
- **Mises à jour** : bandeau si la dernière release GitHub est plus récente et contient un APK.
- **6 langues** (fr, en, es, de, it, pt) ; choix dans ⚙ › Langue (ou réglages Android de l'appli).
  Les textes sont générés par `tools/gen_strings.py` (repris de `src/lang_table.h`).

Raccourcis clavier/télécommande (F1 les affiche) : S = Paramètres, F ou H = afficher/masquer l'interface, OK = interface,
J = deux images côte à côte, X ou touche Stop = arrêt, Retour arrière ou touche Dernière chaîne = chaîne d'avant,
D-pad gauche = liste, D-pad droite = son principal/encart, piste suivante / précédente = chaîne.

Manette (Xbox, PlayStation…) : la croix agit comme le D-pad ; A = pause (OK quand la liste est affichée), B = retour,
X = enregistrer, Y = guide, LB / RB = chaînes, LT = PIP, RT = piste audio, Start = liste, Back = incrustation,
clic des manches = muet / interface. Compilé, non essayé avec une vraie manette.

**Choisir le rôle des touches** : Paramètres > **Manette / télécommande**. « Tester » affiche la touche reçue sans agir ; choisir
une action propose « Affecter… » ou « Effacer ». Les chiffres restent réservés aux numéros de chaîne ; les flèches, OK et Retour
gardent leur rôle dans la liste et le guide.

## Compiler

Prérequis : JDK 17 ou 21, SDK Android (plateforme 36). Depuis `android/` :

```powershell
.\gradlew.bat assembleRelease
```

APK : `app/build/outputs/apk/release/app-release.apk` (signé avec `debug.keystore`, clé de test versionnée :
les APK compilés localement et par GitHub Actions s'installent les uns par-dessus les autres).
`local.properties` doit contenir `sdk.dir=C:/Android/sdk` (ou définir `ANDROID_HOME`).

Si Gradle échoue avec « Unable to establish loopback connection » (Windows), définir avant :
`$env:JAVA_TOOL_OPTIONS='-Djdk.net.unixdomain.tmpdir=C:/Android/tmp'`.

**ffmpeg AC-4** : compilé par `.github/workflows/ffmpeg-ac4-android.yml` (NDK, script
`tools/build_ffmpeg_ac4.sh`, une ABI par job, mis en cache) et rangé par `android.yml` dans
`app/src/main/jniLibs/<abi>/libffmpeg_ac4.so` (l'exécutable, renommé : depuis Android 10 une appli ne peut
lancer qu'un programme installé dans son `nativeLibraryDir`) et `app/src/main/assets/ffmpeg-ac4/`
(LICENSE.txt, SOURCE.txt).  ABI : arm64-v8a, armeabi-v7a, x86_64 (pas x86 32 bits : l'assembleur de
librempeg n'y est pas compatible PIE ; l'option y est grisée).  Une compilation locale n'a pas ffmpeg : l'option est alors grisée.

GitHub Actions : `.github/workflows/android.yml` compile l'APK et le publie comme artefact
`HomeRunPlayer-android`.

## Installer

Copier l'APK sur l'appareil et l'ouvrir (autoriser « sources inconnues »), ou :

```powershell
adb install -r app\build\outputs\apk\release\app-release.apk
```

## Tests

- `tools/fake_tuner.py` : faux HDHomeRun local (scan simulé) ; dans l'émulateur, playlist
  `http://10.0.2.2:8090/lineup.m3u`.  Avec un 2ᵉ argument (`fake_tuner.py 8090 muet.ts`), ajoute la chaîne
  « 99 Muet » (fichier rejoué en boucle) pour tester la détection et le relais AC-4 avec un flux sans son.
- Émulateur : le décodage matériel donne une image noire (limite de l'émulateur) — désactiver
  « Décodage matériel » dans ⚙ pour tester.

## Reste à faire / non vérifié

- Scan réel non lancé (volontairement) ; scan simulé vérifié jusqu'au bout sur le faux tuner
  (progression, fin, rechargement de la liste).
- Non testé sur Android TV ni sur un vrai appareil (décodage matériel, animation de lancement).
- Barre de commandes : passe en icônes quand elle ne tient pas en largeur (téléphone) ;
  non vérifié sur un très petit écran en portrait.
- APK universel (~100 Mo, toutes architectures) ; des APK par ABI réduiraient la taille.
