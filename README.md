# HomeRun Player

<img src="res/app.ico" width="64" align="right" alt="">

🇫🇷 Français · 🇬🇧 [English version](README.en.md)

Page du projet : https://popov2026.github.io/VlcMaster-V2/ · **[Historique des versions](CHANGELOG.fr.md)**

Lecteur TV natif pour **HDHomeRun** (ou toute playlist M3U), écrit en **C / Win32**, avec guide TV et enregistrement.
Anciennement *VLC Master*.
La vidéo est rendue **directement dans la fenêtre de l'application** grâce à libVLC :
plus besoin de lancer un VLC externe ni d'activer son interface HTTP.

📺 HomeRun Player 3 — regarder, consulter le guide, enregistrer

## 💻 Autres systèmes

Depuis la 3.8, chaque release contient aussi des versions natives pour **Linux** (GTK + libVLC, paquet `.deb` et archive
`.tar.gz`, dossier `linux/`), **macOS** (Swift/Cocoa + VLCKit, `.dmg` universel non signé, dossier `macos/`) et **Android**
(Kotlin + libVLC, `.apk`, dossier `android/`). Elles sont compilées et jointes à la release automatiquement par GitHub Actions ;
la page du projet propose un bouton de téléchargement par système.

**Depuis la 3.13, les quatre versions ont les mêmes fonctions** (pause en différé, groupes IPTV, détection du HDHomeRun,
5 playlists et guide XMLTV, format de l'heure, enregistrements programmés, gestion des chaînes, son ATSC 3.0…), et depuis la
3.18 aussi la dernière chaîne regardée, l'encart PIP rouvert au démarrage, les repères TV / PIP dans la liste, le format d'image et
le désentrelacement depuis le menu de l'image, la reprise des enregistrements et l'aide des raccourcis. Seuls le
moteur MPC et le bouton « Télécharger VLC » sont propres à Windows ; sous Linux, GTK 4 ne permet pas de garder la fenêtre
au premier plan. Le détail par système est dans `linux/README.md`, `macos/README.md` et `android/README.md`.

## ✨ Caractéristiques

- **Animation de lancement** : au démarrage, l'icône s'anime 2 s (antennes, écran qui s'allume, nom et version), puis
  disparaît en fondu ; la lecture démarre dessous et un clic la ferme. Les quatre versions.
- **Vidéo intégrée** : libVLC dessine l'image dans la fenêtre (Direct3D 11, décodage matériel).
- **Liste des chaînes automatique** : lue depuis `lineup.m3u` (noms et numéros du tuner), affichable / masquable.
- **Playlists IPTV (http ou https)** : avec une playlist qui classe ses chaînes par groupe (`group-title`, par exemple
  la liste Free-TV : 2190 chaînes rangées par pays), un **menu au-dessus de la liste** choisit le groupe affiché
  (« France (25) »…) ; le zapping et les numéros restent dans ce groupe, et le choix est mémorisé. Au premier chargement,
  le groupe du pays réglé dans Windows est choisi d'office (`tvg-country`), ainsi que le guide de ce pays si la playlist en annonce
  plusieurs. Une chaîne IPTV qui ne répond pas (flux arrêté ou réservé à un autre pays) est signalée par un message clair. Les liens YouTube,
  Dailymotion et Twitch (des pages web, que VLC ne sait souvent pas lire) sont masqués ; clic droit sur la liste pour les
  afficher. Avec la lineup d'un HDHomeRun, rien ne change.
- **5 playlists mémorisées** : le tuner, une ou plusieurs listes IPTV… Chacune a un nom, son guide TV et sa dernière
  chaîne. On passe de l'une à l'autre par le **menu au-dessus de la liste** des chaînes (affiché dès qu'il y en a deux), par
  **Ctrl+1 … Ctrl+5**, ou dans ⚙ Paramètres › Source (menu *Playlist* et champ *Nom*).
- **Zapping instantané** : ← → , molette, saisie du numéro au clavier ; les appuis rapides sont regroupés.
- **HDHomeRun** (Paramètres › Source) : modèle, nombre de tuners, version du firmware et **mise à jour du firmware disponible**
  (signalée aussi au démarrage) ; bouton **Rechercher les chaînes** (scan du tuner avec progression, liste rechargée à la fin) et
  accès à la page web du tuner.
- **Mises à jour de HomeRun Player** : au démarrage (puis toutes les 12 h), l'appli compare sa version à la dernière release
  GitHub ; si elle est plus récente, un **bandeau** apparaît en haut de la fenêtre avec **Télécharger** (zip) et **Nouveautés**.
  ✕ masque le bandeau pour cette version ; désactivable et « Vérifier maintenant » dans Paramètres › Interface.
- **Langues et sous-titres** (bouton ♫ Langue, ou clic droit sur l'image) : pistes audio de la chaîne (français, version originale,
  audiodescription, autres langues) et sous-titres (dont malentendants). V = piste audio suivante, U = sous-titres suivants.
  Le choix est mémorisé et réappliqué sur les chaînes qui proposent la même piste (ex. : toujours la VO quand elle existe).
- **Image dans l'image (PIP)** (bouton ◲ PIP ou touche X) : une seconde chaîne du tuner dans un encart, dans le coin choisi :
  - **clic sur une image = son de cette image** (liseré orange sur l'encart quand il a le son ; Tab bascule) ;
  - le zapping, la saisie du numéro et la liste agissent sur l'image qui a le son ; double-clic sur l'encart (ou W) pour échanger les deux chaînes ;
  - dans la liste, badges « TV » (image principale) et « PIP », ♪ sur celle qui a le son ; clic droit sur une chaîne › *Regarder en PIP* ;
  - **à la souris** : tirez l'encart, il se cale dans le coin le plus proche ; au survol, une barre « ◀ chaîne ▾ ▶ » change la
    chaîne de l'encart sans toucher au son (un clic sur le nom ouvre la liste) ;
  - position (4 coins) et taille (15 à 50 % de la largeur) dans Paramètres › Interface ou par clic droit sur l'encart ; repris au démarrage ;
  - utilise un second tuner ; avec le moteur VLC comme avec MPC-HC / MPC-BE (une seconde instance de MPC dans l'encart ;
    MPC impose environ 443 px de large minimum, l'encart est élargi si besoin).
  - **deux images côte à côte** (bouton ◫ Côte à côte ou touche J) : les deux chaînes à la même taille, au milieu de la fenêtre ;
    J revient à l'encart. Le liseré orange montre l'image qui a le son ; Tab, W et X agissent comme avec l'encart. Choix gardé
    au démarrage ; la fenêtre ajustée à l'image prend la forme des deux images.
- **À propos et contact** (en bas de ⚙ Paramètres) : version, page du projet, adresse pour les questions et les bugs.
- **Pause en différé** (option, ⚙ Paramètres › Lecture) : la pause garde le direct en mémoire ; à la reprise, l'émission
  continue là où on l'avait arrêtée, sans en perdre le fil :
  - un **compteur** en haut à droite de l'image (et dans la barre d'état) indique le retard sur le direct :
    « En pause · différé −05:12 », puis « Différé −05:12 · Direct ▶ » ;
  - **retour au direct** : touche D, clic sur le compteur, clic droit › *Retour au direct*, ou changement de chaîne ;
  - différé **limité à 30 min** : au-delà, la lecture reprend toute seule ;
  - la mémoire est un fichier temporaire (`%TEMP%\HomeRunPlayer-timeshift`) qui ne contient que ce qui n'a pas encore été
    regardé (1 à 4 Go au plus pour 30 min selon la chaîne), effacé au fur et à mesure et à la fermeture ;
  - fonctionnement : l'appli lit le flux du tuner en continu et le sert à libVLC par un petit serveur local (127.0.0.1) ;
    un seul tuner est utilisé, comme sans l'option. Moteur VLC seulement.
  - **journal** : `%TEMP%\HomeRunPlayer-timeshift.log` (connexions, pauses, fin du flux du tuner) ; si le différé est
    perdu, la ligne « DIFFÉRÉ PERDU » en donne la cause (retour au direct demandé, changement de chaîne, coupure du flux…).
- **Regarder et enregistrer avec un seul tuner** : quand la chaîne regardée est en cours d'enregistrement, l'image est lue
  depuis le fichier de l'enregistrement (≈ 0,5 s derrière le direct) au lieu d'ouvrir un second tuner. Lancer un
  enregistrement de la chaîne regardée bascule l'image sur le fichier. La pause garde alors le différé, même sans
  l'option et avec MPC-HC / MPC-BE. À la fin de l'enregistrement, le tuner prend le relais sans trou ni retour au direct.
  Chaînes AC-4 relues par ffmpeg : seulement si l'enregistrement est converti (voir ci-dessous). Les quatre versions.
- **Son des chaînes ATSC 3.0** (États-Unis, option, ⚙ Paramètres › Moteur) : ces chaînes diffusent le son en Dolby **AC-4**,
  que VLC ne sait pas décoder (image sans son) :
  - **pourquoi un ffmpeg séparé** : le décodage du Dolby AC-4 est soumis à une licence Dolby payante ; si HomeRun Player
    intégrait ce décodeur, il ne pourrait pas rester gratuit. L'appli n'en contient donc aucun : c'est l'outil **ffmpeg**,
    un programme séparé, utilisé seulement si vous activez l'option, qui décode l'AC-4 ;
  - sous Windows, `ffmpeg.exe` (compilé depuis [librempeg](https://github.com/librempeg/librempeg), qui contient un décodeur AC-4,
    par le workflow `ffmpeg-ac4.yml` ; licence AGPL v3, source dans `SOURCE.txt`) est **fourni dans le zip**, dossier `ffmpeg-ac4-3\`
    à garder à côté de `HomeRunPlayer.exe` : il suffit de cocher la case. L'appli ne télécharge aucun programme ; si vous avez pris
    l'exe seul, le bouton **Page de téléchargement de ffmpeg AC-4…** ouvre la page dans le navigateur et indique où extraire le fichier ;
  - une chaîne dont VLC ne lit aucune piste son (image présente) est repérée au bout de 4 s, retenue, puis relue par ffmpeg :
    image copiée telle quelle, son converti en AC-3, servi à libVLC par un petit serveur local ;
  - une seule langue est convertie, celle choisie avec ♫ Langue (sinon la première) : deux fois moins de travail pour le processeur quand la chaîne en a deux. En choisir une autre relit la chaîne ; les enregistrements gardent toutes les langues ;
  - sans l'option, un message indique comment avoir le son ; décocher la case revient à VLC seul ;
  - seconde image (encart ou côte à côte) : son converti seulement quand on l'écoute ; elle redémarre alors une fois ;
  - pas de pause en différé sur ces chaînes ; journal du dernier relais :
    `%TEMP%\HomeRunPlayer-ffmpeg.log`. Le décodeur AC-4 de librempeg n'est pas un décodeur Dolby officiel.
  - **journaux** (bouton *Journaux AC-4…*) : `%TEMP%\HomeRunPlayer-ac4.log` (pistes vues, relais, lancement de ffmpeg,
    octets relayés, code de sortie, événements de libVLC) et `%TEMP%\HomeRunPlayer-ffmpeg.log` (ffmpeg en
    mode détaillé) ;
    bouton *Envoyer au développeur…* : réunit la fin des deux journaux dans `HomeRunPlayer-log.txt` et ouvre un e-mail à
    contact.popovradio@gmail.com ; le fichier à joindre est montré dans son dossier, rien ne part sans vous ;
    si le relais échoue, l'image affiche l'erreur précise de ffmpeg ;
    **coupures du son** : celles que l'appli détecte sont notées avec l'heure et leur cause probable (trou dans le flux, attente du réseau,
    réception du tuner, erreurs de ffmpeg, processeur, son arrivé trop tard), avec un bilan toutes les 30 s.
  - **enregistrements** : une chaîne AC-4 est enregistrée par ffmpeg avec le son **converti en AC-3** (image copiée
    telle quelle), lisible ensuite par VLC ; la piste AC-4 d'origine n'est pas gardée. Regarder la chaîne pendant son
    enregistrement lit ce fichier (un seul tuner, un seul ffmpeg) ; à la fin de l'enregistrement, le relais reprend.
  - même option sous Linux (⚙ Paramètres › Lecture, x86_64) et macOS (Apple et Intel) avec leur propre ffmpeg téléchargé ;
    sous Android, ffmpeg est inclus dans l'apk (arm64, armv7, x86_64) et l'option s'active dans les paramètres.
- **Chaînes ATSC 3.0 chiffrées** (États-Unis) : montrées avec un cadenas 🔒 d'après `lineup.json`, mais illisibles ici : elles
  ne sont lisibles que sur un appareil qui a les licences ATSC 3.0.  La version Android sait les lire sur un tel appareil (à l'essai).
  Le zapping les saute ; ⚙ › Chaînes permet de les masquer.
- **Moteur de lecture au choix** (⚙ Paramètres › Moteur de lecture) : **VLC** (libVLC intégré, par défaut), **MPC-HC** ou **MPC-BE** :
  - MPC est lancé en mode piloté (`/slave`) et son image est incrustée dans la fenêtre, sans ses barres ; ses propres réglages ne sont pas modifiés (rendu vidéo, décodage LAV, madVR… se règlent dans MPC) ;
  - tout le reste est identique : liste, guide, HUD, enregistrement, lecture des enregistrements avec déplacement, bordure fine, tailles ;
  - le volume passe par le mélangeur Windows (100 % maximum) ; format d'image et désentrelacement se règlent dans MPC ;
  - MPC est détecté automatiquement (registre, `Program Files`, K-Lite), sinon indiquez son exécutable ; le changement de moteur relance l'appli ;
  - MPC ouvre les flux réseau plus lentement que VLC : compter environ 10 s par changement de chaîne avec MPC-BE, contre 1 à 2 s avec VLC.
- **Bouton ⚙ Paramètres** : fenêtre compacte à **onglets** (Source, Lecture, Interface, Moteur, Chaînes ; Ctrl+Tab pour passer de l'un à l'autre), toujours ajustée à l'écran, réglages **appliqués immédiatement** :
  - source : URL ou fichier de la playlist, rechargement à chaud ; bouton **Détecter le HDHomeRun** : cherche les tuners du
    réseau local (protocole de découverte SiliconDust, UDP 65001) et remplit l'adresse tout seul (menu si plusieurs tuners) ; au premier lancement, si l'adresse par défaut ne répond pas, la recherche se fait toute seule ;
  - lecture : cache réseau, décodage matériel (Auto / D3D11VA / DXVA2 / logiciel), désentrelacement (Yadif, Yadif 2x, Bob…), format d'image, synchro audio, pause en différé ;
  - interface : premier plan, reprise de la dernière chaîne, lecture automatique, liste latérale ;
  - chaînes : renommer (F2), masquer (case à cocher), réordonner (▲ ▼ ou Alt+↑/↓), nom d'origine ;
  - moteur : dossier de VLC (détection automatique sinon).
- **Plein écran** (F, double-clic, Échap pour sortir) ; la barre de commandes réapparaît en approchant la souris du bas de l'écran.
- **Guide TV XMLTV au choix** (Windows, ⚙ Paramètres › Source, un par playlist) : adresse http(s) ou fichier `.xml`, `.xml.gz` ou
  `.zip` (par exemple `https://xmltvfr.fr/xmltv/xmltv_tnt.zip` pour la TNT française). Il remplace le guide SiliconDust, et sert
  aussi aux playlists IPTV ; une playlist qui annonce son guide (`#EXTM3U url-tvg="…"`) l'utilise toute seule. Les chaînes sont
  reliées par `tvg-id`, sinon par leur nom (sans accents, « HD » ignoré, noms tronqués par le tuner compris) ; le nombre de chaînes
  reliées s'affiche à côté de la case *Guide TV*. Programmes de 6 h avant à 4 jours après maintenant, guide retéléchargé toutes les 6 h.
- **Guide TV** (automatique avec un HDHomeRun, environ 24 h de programmes) :
  - **miniatures** : dans la liste des chaînes, une image illustre l'émission en cours (à défaut, le logo de la chaîne) ; une case des paramètres les masque ;
  - fenêtre **Guide TV** en grille horaire, avec la ligne « maintenant », l'avancement de chaque émission, les logos des chaînes (guide HDHomeRun ou `<icon>` d'un guide XMLTV) et les détails (épisode, durée, résumé) ; double-clic ou Entrée pour regarder ; un clic sur le numéro ou le nom d'une chaîne (colonne de gauche) la lance ;
  - programme en cours (avec barre d'avancement) sous chaque chaîne de la liste et dans la barre d'état ;
  - émission en cours et suivante dans le HUD ;
  - source : le service guide de SiliconDust (api.hdhomerun.com), interrogé avec l'identifiant de ton tuner ; on peut le désactiver dans Paramètres.
- **Enregistrement** (bouton **● Enregistrer** ou touche R) :
  - le flux du tuner est copié tel quel dans un fichier `.ts` (aucun réencodage, qualité d'origine) ;
  - par défaut jusqu'à la fin de l'émission en cours (selon le guide, + marge réglable), ou 30 min / 1 h / 2 h / 3 h / sans limite via la flèche du bouton ;
  - on peut enregistrer une chaîne et en regarder une autre, ou plusieurs chaînes à la fois (chaque flux occupe un tuner) ; clic droit sur une chaîne → *Enregistrer* ;
  - témoins : point rouge dans la liste, « ● REC » dans la barre d'état et le HUD ; reconnexion automatique si le flux est coupé.
- **Enregistrements programmés depuis le guide TV** : clic droit sur une émission › *Programmer l'enregistrement*, touche R
  ou bouton ● Programmer. L'émission est encadrée en rouge dans la grille et apparaît en tête de la fenêtre Enregistrements
  (Supprimer = annuler). L'enregistrement démarre avant le début et s'arrête après la fin selon deux marges réglables
  à la seconde près (⚙ Paramètres › Source ; 60 s avant et 120 s après par défaut, 30 min au plus) ; une émission en cours est
  enregistrée tout de suite.
  ⚠ **HomeRun Player doit rester ouvert** (il peut être réduit) **et l'ordinateur allumé** à l'heure prévue : rien ne se fait
  appli fermée. La mise en veille automatique est bloquée tant qu'une programmation attend ; une émission manquée est signalée
  au démarrage, et la fermeture de l'appli demande confirmation.
- **Fenêtre Enregistrements** (bouton ▤ ou touche E) : émission, chaîne, date, durée, taille, état (en cours, en lecture) ;
  - lecture dans le lecteur principal, même pendant l'enregistrement ; barre de position, pause, −10 s / +30 s (← → aussi dans la fenêtre principale), *Retour au direct* ;
  - la position est mémorisée : la lecture reprend là où vous l'aviez laissée, même après avoir fermé l'appli (*Lire depuis le début* pour recommencer) ;
  - suppression vers la Corbeille, ouverture du dossier ;
  - dossier : `Vidéos\HomeRun Player` par défaut, modifiable dans Paramètres. Si Windows le protège (*Accès contrôlé aux dossiers*), l'appli bascule d'elle-même sur un dossier autorisé (`Enregistrements\` à côté de l'exe) et le signale.
- **HUD incrusté** sur l'image : numéro et nom de la chaîne, état et résolution, heure, barre de volume (muet, >100 %). Il s'affiche au zapping, au volume, à chaque action, ou avec la touche I ; sa durée se règle dans Paramètres (0 = désactivé).
- **Fenêtre aux proportions de l'image** : attrapez un coin ou un bord de l'image avec la souris (le curseur se change en flèches de redimensionnement dès qu'on les survole, même sur l'encart) pour régler la taille de la fenêtre ; elle garde toujours les proportions de l'image affichée, sans bandes noires. C'est pareil en tirant les bords de la fenêtre. Si une chaîne d'un autre format arrive (4:3 après 16:9…), ou si la liste est affichée ou masquée, la fenêtre s'ajuste toute seule. Sous Windows, Linux et macOS ; une taille prédéfinie (bouton ▣ Taille) remet une taille fixe.
- **Bordure fine** : fenêtre sans barre de titre, liseré de 2 px ; on la déplace en glissant l'image et on la redimensionne par les bords. La barre de commandes peut se masquer et réapparaître au survol.
- **Barre de commandes**, au choix (Paramètres › Interface) : *automatique* (masquée en plein écran, elle revient quand la souris approche du bas de l'image), *toujours visible*, ou *masquée* : elle n'apparaît jamais, toutes ses fonctions sont dans le menu du clic droit sur l'image, et la fenêtre passe en bordure fine. L'image garde sa taille et sa place quand la barre apparaît.
- **Barre de commandes adaptative** : quand la fenêtre est étroite (petite taille, bordure fine), les boutons passent en icônes plutôt que de disparaître ; Taille, Enregistrer, Paramètres et le zapping restent toujours accessibles.
- **Arrêt auto** (bouton ☾, ou clic droit sur l'image) : dans 15 à 90 minutes ou à la fin de l'émission, éteint l'ordinateur, le met en veille ou ferme l'appli, au choix.
  Désactivé à chaque lancement. Une minute avant, un message propose 15 minutes de plus (Entrée) ou d'annuler (Échap). L'arrêt attend la fin des enregistrements en
  cours ou programmés, et n'est jamais forcé : un document non enregistré dans un autre logiciel peut le retenir. Sous Android, la lecture s'arrête et l'appli se ferme.
- **Interface masquée** (H) : plus que l'image ; H, L ou le clic droit font tout revenir.
- **Bouton ▣ Taille** : règle l'image sur une taille prédéfinie (par défaut 1080p, 720p, 480p, 240p, ou `1280x720`…, à définir dans Paramètres). Un clic passe à la suivante, la flèche ouvre la liste.
- **Bouton Premier plan / Arrière-plan** : garder la fenêtre au-dessus des autres, ou non.
- **Reconnexion automatique** si le flux est coupé.
- **6 langues** : français, anglais, espagnol, allemand, italien, portugais (Paramètres › Interface › Langue ; par défaut celle de Windows).
- **Format de l'heure** (Paramètres › Interface) : celui de Windows par défaut (« 8:30 PM » aux États-Unis, « 20:30 » en France), ou 24 h /
  12 h imposé ; les dates du guide suivent l'ordre jour / mois de Windows.
- **Haute résolution (DPI)** gérée par écran.
- Réglages sauvegardés dans `HomeRunPlayer.ini` (à côté de l'exe, sinon dans `%APPDATA%\HomeRunPlayer`) ; les réglages d'un ancien `VlcMaster.ini` sont repris automatiquement.

## ⌨️ Raccourcis

| Touche | Action |
|---|---|
| ← / → (ou Page préc./suiv.) | Chaîne précédente / suivante (pendant la lecture d'un enregistrement : −10 s / +30 s) |
| R | Enregistrer la chaîne / arrêter l'enregistrement |
| E | Fenêtre Enregistrements |
| 0-9 | Aller à la chaîne n° (validation auto ou Entrée) |
| Retour arrière | Dernière chaîne regardée |
| Entrée | Ouvrir la liste des chaînes pour choisir aux flèches |
| ↑ / ↓, molette sur l'image | Volume |
| Espace | Pause / lecture (avec la pause en différé : l'émission reprend là où elle s'était arrêtée) |
| D | Retour au direct (pause en différé) |
| Ctrl+1 … Ctrl+5 | Playlist mémorisée 1 à 5 |
| S | Stop |
| M | Muet |
| F, F11, double-clic | Plein écran |
| Échap | Quitter le plein écran |
| L | Afficher / masquer la liste des chaînes |
| H | Masquer / afficher toute l'interface |
| P, F2 | Paramètres (Ctrl+Tab : onglet suivant) |
| I | Afficher le HUD |
| V · U | Piste audio suivante (VF, VO, audiodescription…) · sous-titres suivants |
| X · W · Tab | PIP oui / non · échanger PIP et image principale · donner le son à l'autre image |
| J | Deux images côte à côte / retour à l'encart (ouvre le PIP s'il est fermé) |
| G | Guide TV (dans le guide : flèches, Entrée = regarder, Début = maintenant, Échap = fermer) |
| B | Bordure fine / fenêtre normale |
| T | Taille prédéfinie suivante |
| A | Premier plan / arrière-plan |
| F1 | Liste des raccourcis |
| Clic droit sur l'image | Menu (guide, enregistrement, langue, PIP, tailles, format d'image, arrêt auto, paramètres…) ; barre masquée, il contient en plus toutes les fonctions de la barre (chaînes, volume…) |
| Clic droit sur une chaîne | Regarder / renommer / masquer |

## 🎮 Télécommande USB et manette

**Télécommande USB** : celles qui se vendent pour PC (clé USB 2,4 GHz, ou « Media Center ») se présentent comme un clavier, rien à
installer ni à régler.

- **OK** (Entrée) ouvre la **liste des chaînes**, même en plein écran : ↑ ↓ choisissent (← → : 8 chaînes d'un coup), OK regarde,
  Retour annule ; la liste se referme seule après 12 s.
- Flèches, chiffres, CH+ / CH−, lecture, pause, stop, piste suivante / précédente, retour fonctionnent ; enregistrer, guide, info et
  les touches de couleur aussi, si la télécommande les envoie : rouge = enregistrer, vert = PIP, jaune = langue, bleu = guide.
- Les touches volume et muet règlent le son de Windows ; ↑ ↓ celui de l'appli.
- La touche Marche/Arrêt met souvent le PC en veille, ce qui coupe un enregistrement : elle se désactive dans les options
  d'alimentation de Windows.

**Manette** : Xbox et compatibles (XInput), PlayStation et autres. Elle est reconnue dès qu'elle est branchée, et n'agit que si HomeRun
Player est au premier plan.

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

## 🚀 Installation

Prérequis : **VLC 3.x 64 bits** installé (https://www.videolan.org).
L'appli trouve VLC toute seule (registre, `Program Files`, dossier de l'exe ou sous-dossier `vlc\`).
**VLC absent ?** L'image affiche un bouton **Télécharger VLC (gratuit)** (page officielle de VideoLAN) et un bouton
**Réessayer** ; une fois VLC installé, il suffit de revenir dans HomeRun Player : il est détecté automatiquement, sans redémarrer.
Le même bouton se trouve dans ⚙ Paramètres › Moteur.
Avec la version « zip » de VLC, il suffit d'indiquer son dossier dans ⚙ Paramètres → *Moteur VLC*.
Au premier lancement d'un VLC portable, le cache des plugins (`plugins\plugins.dat`) est créé :
les démarrages suivants sont quasi instantanés.

Lancement : `HomeRunPlayer.exe` (option : `HomeRunPlayer.exe <playlist ou flux>`).

## 🙏 Remerciements

- **SiliconDust**, fabricant des tuners [HDHomeRun](https://www.silicondust.com/) : des tuners réseau ouverts (flux HTTP, liste des
  chaînes en `lineup.m3u`, informations en JSON, service guide TV) qui permettent à n'importe quel programme de regarder la télé.
- **VideoLAN** et les bénévoles de [VLC](https://www.videolan.org/) pour la bibliothèque **libVLC** (LGPL 2.1+), qui décode et affiche
  chaque image de HomeRun Player : libVLC sous Windows et Linux, VLCKit sous macOS, libVLC pour Android.
- Les projets **MPC-HC** et **MPC-BE**, moteurs de lecture possibles sous Windows.

HDHomeRun est une marque de SiliconDust USA Inc. ; VLC et VideoLAN sont des marques de VideoLAN. HomeRun Player est un projet
indépendant, sans lien avec SiliconDust ni VideoLAN.

## 🛠️ Compilation

MinGW-w64 64 bits (gcc + windres), aucun SDK VLC nécessaire (libVLC est chargée dynamiquement) :

```bat
build.bat
```

Résultat : `build\HomeRunPlayer.exe` (exécutable autonome, lié statiquement).

Le workflow [`windows.yml`](.github/workflows/windows.yml) fait la même compilation sur GitHub.

## ⚖️ Licence, signature et confidentialité

HomeRun Player est un logiciel libre sous licence **[GPL v3](LICENSE)** : vous pouvez l'utiliser, l'étudier, le modifier et le
redistribuer ; une version modifiée que vous distribuez doit rester sous la même licence, avec son code source.
Le `ffmpeg` fourni à côté est un programme séparé, sous licence AGPL v3.

- [Signature du code (*Code signing policy*)](https://popov2026.github.io/VlcMaster-V2/fr.html#code-signing-policy)
- [Confidentialité](https://popov2026.github.io/VlcMaster-V2/fr.html#confidentialite)

## 📂 Structure

- `src/vlcmaster.c` : application (fenêtre, lecture, paramètres, playlist).
- `src/libvlc_dyn.h` : liaison dynamique à l'API libVLC 3.x.
- `src/guide_data.h` / `src/guide_ui.h` : guide TV (téléchargement, mini-lecteur JSON, fenêtre grille).
- `src/lang.h` / `src/lang_table.h` : traduction de l'interface (6 langues).
- `src/mpc.h` : moteurs MPC-HC / MPC-BE (API /slave, incrustation, volume par le mélangeur Windows).
- `src/record.h` : enregistrement (threads de copie du flux) et fenêtre Enregistrements.
- `src/splash.h` : animation de lancement.
- `res/` : icône, manifeste (thèmes, DPI) et informations de version.
- `legacy/VlcMaster.pyw` : ancienne télécommande Python/tkinter (pilotage HTTP de VLC).

By Popov ©2026
