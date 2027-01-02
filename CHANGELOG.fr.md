# Historique des versions

🇫🇷 Français · 🇬🇧 [English version](CHANGELOG.md)

L'essentiel de chaque version de HomeRun Player ; le numéro mène aux notes complètes et aux fichiers.
Sans autre précision, une nouveauté concerne Windows, Linux, macOS et Android (Windows seul jusqu'à la 3.7).

## [3.25.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.25.1) — 02/01/2027

- **Clic droit sur l'image (Windows, Linux, macOS)** : le menu détaillé, avec toutes les fonctions de la barre de commandes, ne s'affiche plus que si la barre est masquée (réglage « Masquée » ou touche H). Sinon, c'est de nouveau le menu court, avec l'arrêt auto en plus.

## [3.25](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.25) — 02/01/2027

- **Arrêt auto (Windows, Linux, macOS, Android)** : bouton ☾ de la barre ou clic droit sur l'image, dans 15, 30, 45, 60 ou 90 minutes, ou à la fin de l'émission. Au choix : éteindre l'ordinateur, le mettre en veille ou fermer l'appli. Une minute avant, un message propose d'ajouter 15 minutes ou d'annuler. Un enregistrement en cours ou programmé n'est jamais coupé : l'arrêt attend la fin. Sous Android, une appli ne peut pas éteindre l'appareil : la lecture s'arrête et l'appli se ferme.

## [3.24.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24.2) — 02/01/2027

- **Miniatures dans la liste des chaînes (Windows, Linux, macOS, Android)** : une image illustre l'émission en cours de chaque chaîne (guide HDHomeRun, ou guide XMLTV qui en donne ; à défaut, le logo de la chaîne). Une case des paramètres les masque.
- **Clic droit sur l'image (Windows, Linux, macOS)** : le menu contient maintenant toutes les fonctions de la barre de commandes, pour s'en passer complètement quand elle est masquée : choix de la chaîne, chaîne précédente et suivante, pause, muet, volume, guide, enregistrement et sa durée, enregistrements, PIP…
- **Linux et macOS** : barre masquée, les menus ouverts au clavier (enregistrer, langue, PIP) s'affichent à l'endroit de la souris.

## [3.24.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24.1) — 02/01/2027

- **Barre de commandes (Windows, Linux, macOS)** : au choix dans ⚙ Paramètres › Interface, automatique, toujours visible, ou remplacée par le clic droit sur l'image. L'image garde sa taille et sa place quand la barre apparaît.
- **macOS et Linux** : en plein écran, la barre ne sort plus au moindre mouvement de la souris, seulement près du bas de l'image ; sous macOS, un mouvement sur un autre écran ne la fait plus apparaître.
- **Son AC-4 (Windows)** : FFmpeg est fourni dans le zip, dossier `ffmpeg-ac4-3` à garder à côté de l'exe ; l'appli ne télécharge plus de programme, ce qui pouvait alerter les antivirus. Un FFmpeg déjà installé par la 3.24 continue de servir.
- **Logiciel libre** : HomeRun Player est maintenant sous licence GPL v3.

## [3.24](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24) — 31/12/2026

- **Son AC-4 direct (Android, option)** : sur les boîtiers dont la sortie audio accepte l'AC-4, le son de l'image principale part sans conversion et le boîtier ou la télé le décode. Presque plus de charge pour le processeur ; en cas d'échec, l'appli revient à la conversion. Pas encore essayé avec un vrai son AC-4.
- **Conversion AC-4 allégée** : seule la langue écoutée est convertie (♫ Langue pour en changer) et le calcul de fréquence du son demande environ deux fois moins de processeur. Windows, Linux et macOS téléchargent une fois le nouveau FFmpeg.

## [3.23](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.23) — 30/12/2026

- **Envoyer les journaux AC-4 au développeur** : un bouton prépare l'e-mail et le fichier à joindre. Sur un boîtier TV sans messagerie, l'appli affiche une adresse où prendre le journal avec un téléphone ou un PC du même réseau.

## [3.22.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.22.1) — 30/12/2026

- **Deux chaînes AC-4 côte à côte (Android)** : à la fermeture de la seconde image, la chaîne principale reprend le décodeur de l'appareil au lieu de rester sur FFmpeg jusqu'à l'arrêt forcé de l'appli.
- **Changements de chaîne rapides** : un FFmpeg lancé en retard est arrêté (Android) et ne coupe plus le son de la nouvelle chaîne (Windows, Linux).
- Une chaîne au son AAC ordinaire n'est plus prise pour de l'AC-4.

## [3.22](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.22) — 29/12/2026

- **Logos des chaînes** dans le guide TV : ceux du guide HDHomeRun, ou d'un guide XMLTV qui en donne.
- **Son AC-4 (ATSC 3.0)** : le journal note les coupures du son que l'appli détecte, avec l'heure et ce qui les accompagne : trou dans le flux, attente du réseau, qualité de réception du tuner, erreurs de ffmpeg, charge du processeur, son arrivé trop tard.
- **Historique des versions** : cette page, avec un lien dans « À propos ».

## [3.21.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.21.1) — 27/12/2026

- **Deux chaînes AC-4 à la fois** : la seconde image (encart ou côte à côte) a maintenant du son quand on l'écoute.

## [3.21](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.21) — 26/12/2026

- **Chaînes ATSC 3.0 chiffrées** montrées avec un cadenas dans la liste ; option pour les cacher.
- **Android** : lecture de ces chaînes, si l'appareil a reçu de son fabricant les licences Widevine ATSC 3.0.

## [3.20](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.20) — 25/12/2026

- **Encart** : à déplacer à la souris ou au doigt, il se cale dans le coin le plus proche ; barre « ◀ chaîne ▾ ▶ » pour changer sa chaîne sur place.
- Windows avec MPC : images noires corrigées en passant au côte à côte dans une petite fenêtre.

## [3.19.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19.2) — 22/12/2026

- **Agrandir la fenêtre par les bords de l'image**, avec un curseur en flèches (Windows, Linux, macOS).

## [3.19.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19.1) — 19/12/2026

- Android : la seconde image passe au décodeur matériel dès que possible ; le son qu'on n'écoute pas n'est plus décodé.

## [3.19](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19) — 14/12/2026

- **Deux images côte à côte** (touche J).
- « À propos et contact » sous Windows, Linux et macOS ; Linux : images déformées d'environ 2 % corrigées.

## [3.18.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.18.1) — 14/12/2026

- Android : décodeur AC-4 de l'appareil essayé d'abord s'il existe ; décodage de l'encart au choix ; « À propos et contact ».

## [3.18](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.18) — 13/12/2026

- **Mêmes fonctions partout** : dernière chaîne, interface masquée, aide des raccourcis, reprise des enregistrements, encart rouvert au démarrage, repères TV / PIP, bordure fine sous Linux.

## [3.17.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.17.1) — 13/12/2026

- Windows : redimensionnement en bordure fine et onglet « Manette / télécommande » corrigés.

## [3.17](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.17) — 13/12/2026

- **Onglet « Manette / télécommande »** : tester les touches et choisir leur rôle.

## [3.16](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.16) — 13/12/2026

- **La fenêtre garde les proportions de l'image** quand on la redimensionne.
- **Télécommandes USB et manettes** (Xbox, PlayStation…).

## [3.15.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.15.1) — 08/12/2026

- Animation de lancement.

## [3.15](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.15) — 07/12/2026

- **Marges d'enregistrement** avant et après, réglables à la seconde.
- **Regarder et enregistrer la même chaîne avec un seul tuner.**

## [3.14.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.14.1) — 06/12/2026

- Windows : pause en différé, correctif possible d'un retour au direct et journal.

## [3.14](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.14) — 06/12/2026

- Windows : image dans l'image avec MPC-HC et MPC-BE.

## [3.13.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.13.1) — 06/12/2026

- Son AC-4 : correctif de « Flux interrompu », erreur précise à l'écran, journaux.

## [3.13](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.13) — 05/12/2026

- **Linux, macOS et Android rattrapent Windows** : pause en différé, détection du HDHomeRun, groupes IPTV, 5 playlists, guides XMLTV, format de l'heure.

## [3.12.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.12.1) — 02/12/2026

- Windows : format de l'heure 12 h / 24 h, clic sur une chaîne du guide pour la lancer. Linux : guide TV et largeur de fenêtre corrigés.

## [3.12](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.12) — 02/12/2026

- **Son des chaînes ATSC 3.0 (AC-4)**, converti par ffmpeg, sur les quatre systèmes.

## [3.11.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.11.1) — 29/11/2026

- Windows : playlists IPTV ouvertes sur le groupe et le guide de votre pays ; message clair si une chaîne ne répond pas.

## [3.11](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.11) — 28/11/2026

- Windows : **5 playlists mémorisées** et **guide XMLTV au choix**.

## [3.10](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.10) — 28/11/2026

- Windows : **détection automatique du HDHomeRun**, filtre par groupe des playlists IPTV.

## [3.9.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.9.1) — 28/11/2026

- Windows : bouton pour télécharger VLC s'il est absent.

## [3.9](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.9) — 28/11/2026

- Windows : **pause en différé**, 30 min au plus.

## [3.8](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.8) — 27/11/2026

- **Versions Linux, macOS et Android.**

## [3.7](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.7) — 27/11/2026

- **Enregistrements programmés** depuis le guide TV.

## [3.6.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6.2) — 26/11/2026

- Image dans l'image : son indépendant pour chaque image.

## [3.6.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6.1) — 26/11/2026

- Image dans l'image : choix du son au clic droit.

## [3.6](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6) — 26/11/2026

- Recherche des chaînes, infos et firmware du tuner, avis de mise à jour de l'appli.

## [3.5](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.5) — 26/11/2026

- Pistes audio et sous-titres au choix, retenus d'une chaîne à l'autre.

## [3.4](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.4) — 26/11/2026

- **Image dans l'image (PIP).**

## [3.3.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.3.1) — 17/11/2026

- Traductions complétées.

## [3.3](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.3) — 17/11/2026

- Paramètres en onglets ; interface en 6 langues.

## [3.2.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.2.1) — 17/11/2026

- Absence de son avec MPC corrigée.

## [3.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.2) — 17/11/2026

- Moteur de lecture au choix : VLC, MPC-HC ou MPC-BE.

## [3.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.1) — 17/11/2026

- Barre de commandes en icônes quand la fenêtre est étroite.

## [3.0](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.0) — 17/11/2026

- Nouveau nom, HomeRun Player ; **enregistrement** et fenêtre Enregistrements.

## [2.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v2.1) — 10/11/2026

- **Guide TV**, affichage incrusté, bordure fine, tailles d'image.

## [2.0](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v2.0) — 10/11/2026

- Première version en C : l'image est dans la fenêtre de l'appli.
