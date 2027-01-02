#!/usr/bin/env python3
"""Génère src/strings_gen.h (textes de l'interface en 6 langues) à partir de la table ci-dessous.

Ordre des colonnes : fr, en, es, de, it, pt (comme src/lang_table.h de la version Windows et
android/tools/gen_strings.py, dont les textes sont repris ; LINUX ajoute ceux propres au bureau).
Les chaînes de format gardent les mêmes %s / %d (positions %1$s… acceptées par la glibc).

Usage : python3 tools/gen_strings.py   (depuis le dossier linux/)
"""
import os

NL = chr(10)

LANGS = ["fr", "en", "es", "de", "it", "pt"]

S = {
"app_name": ["HomeRun Player"] * 6,
"channels": ["Chaînes", "Channels", "Canales", "Sender", "Canali", "Canais"],
"btn_list": ["☰ Chaînes", "☰ Channels", "☰ Canales", "☰ Sender", "☰ Canali", "☰ Canais"],
"btn_prev": ["◀", "◀", "◀", "◀", "◀", "◀"],
"btn_next": ["▶", "▶", "▶", "▶", "▶", "▶"],
"btn_sound": ["🔊", "🔊", "🔊", "🔊", "🔊", "🔊"],
"btn_muted": ["🔇", "🔇", "🔇", "🔇", "🔇", "🔇"],
"btn_guide": ["Guide TV", "TV guide", "Guía de TV", "TV-Programm", "Guida TV", "Guia de TV"],
"btn_lang": ["♫ Langue", "♫ Language", "♫ Idioma", "♫ Sprache", "♫ Lingua", "♫ Idioma"],
"btn_rec": ["● Enreg.", "● Rec", "● Grabar", "● Aufn.", "● Reg.", "● Gravar"],
"btn_pip": ["PIP", "PiP", "PiP", "PiP", "PiP", "PiP"],
"btn_recs": ["Enregistrements", "Recordings", "Grabaciones", "Aufnahmen", "Registrazioni", "Gravações"],
"btn_full": ["⛶ Plein écran", "⛶ Full screen", "⛶ Pantalla completa", "⛶ Vollbild", "⛶ Schermo intero", "⛶ Ecrã inteiro"],
"btn_settings": ["⚙ Paramètres", "⚙ Settings", "⚙ Ajustes", "⚙ Einstellungen", "⚙ Impostazioni", "⚙ Definições"],
"btn_play": ["▶ Lecture", "▶ Play", "▶ Reproducir", "▶ Wiedergabe", "▶ Riproduci", "▶ Reproduzir"],
"btn_pause": ["❚❚ Pause", "❚❚ Pause", "❚❚ Pausa", "❚❚ Pause", "❚❚ Pausa", "❚❚ Pausa"],
"btn_back30": ["« 30 s", "« 30 s", "« 30 s", "« 30 s", "« 30 s", "« 30 s"],
"btn_fwd30": ["30 s »", "30 s »", "30 s »", "30 s »", "30 s »", "30 s »"],
"settings": ["Paramètres", "Settings", "Ajustes", "Einstellungen", "Impostazioni", "Definições"],

# ---- chaînes renommées, masquées, réordonnées (onglet Chaînes de Windows)
"ch_count": ["Chaînes  (%d, dont %d visibles)", "Channels  (%d, %d visible)", "Canales  (%d, %d visibles)", "Sender  (%d, davon %d sichtbar)", "Canali  (%d, di cui %d visibili)", "Canais  (%d, %d visíveis)"],
"ch_up": ["▲ Monter", "▲ Move up", "▲ Subir", "▲ Nach oben", "▲ Su", "▲ Subir"],
"ch_down": ["▼ Descendre", "▼ Move down", "▼ Bajar", "▼ Nach unten", "▼ Giù", "▼ Descer"],
"ch_rename": ["Renommer (F2)", "Rename (F2)", "Cambiar nombre (F2)", "Umbenennen (F2)", "Rinomina (F2)", "Mudar o nome (F2)"],
"ch_orig": ["Nom d'origine", "Original name", "Nombre original", "Originalname", "Nome originale", "Nome original"],
"ch_showall": ["Tout afficher", "Show all", "Mostrar todo", "Alle anzeigen", "Mostra tutto", "Mostrar tudo"],
"ch_menu_rename": ["Renommer…", "Rename…", "Cambiar nombre…", "Umbenennen…", "Rinomina…", "Mudar o nome…"],
"ch_menu_hide": ["Masquer de la liste", "Hide from the list", "Ocultar de la lista", "Aus der Liste ausblenden", "Nascondi dall'elenco", "Ocultar da lista"],
"ch_help": ["Décochez une chaîne pour la masquer de la liste.  Double-clic : regarder ;  F2 : renommer ;  Alt+↑ / Alt+↓ : déplacer.", "Untick a channel to hide it from the list.  Double-click: watch;  F2: rename;  Alt+↑ / Alt+↓: move.", "Desmarque un canal para ocultarlo de la lista.  Doble clic: ver;  F2: cambiar nombre;  Alt+↑ / Alt+↓: mover.", "Sender abwählen, um ihn aus der Liste auszublenden.  Doppelklick: ansehen;  F2: umbenennen;  Alt+↑ / Alt+↓: verschieben.", "Deseleziona un canale per nasconderlo dall'elenco.  Doppio clic: guarda;  F2: rinomina;  Alt+↑ / Alt+↓: sposta.", "Desmarque um canal para o ocultar da lista.  Duplo clique: ver;  F2: mudar o nome;  Alt+↑ / Alt+↓: mover."],
# ---- parité avec Windows : stop, bordure fine, tailles, réglages
"stopped_msg": ["Lecture arrêtée.\nEspace ou double-clic sur une chaîne pour reprendre.", "Playback stopped.\nSpace or double-click a channel to resume.", "Reproducción detenida.\nEspacio o doble clic en un canal para reanudar.", "Wiedergabe gestoppt.\nLeertaste oder Doppelklick auf einen Sender zum Fortsetzen.", "Riproduzione fermata.\nSpazio o doppio clic su un canale per riprendere.", "Reprodução parada.\nEspaço ou duplo clique num canal para retomar."],
"menu_stop": ["Arrêter la lecture  (S)", "Stop playback  (S)", "Detener la reproducción  (S)", "Wiedergabe stoppen  (S)", "Ferma la riproduzione  (S)", "Parar a reprodução  (S)"],
"thin_on": ["Bordure fine  (B pour revenir)", "Thin border  (B to go back)", "Borde fino  (B para volver)", "Schmaler Rahmen  (B zum Zurückkehren)", "Bordo sottile  (B per tornare)", "Borda fina  (B para voltar)"],
"thin_off": ["Fenêtre normale", "Normal window", "Ventana normal", "Normales Fenster", "Finestra normale", "Janela normal"],
"set_bar": ["Barre de commandes", "Control bar", "Barra de controles", "Bedienleiste", "Barra comandi", "Barra de comandos"],
"sleep_title": ["Arrêt auto", "Sleep timer", "Apagado auto", "Sleep-Timer", "Spegnimento auto", "Desligar auto"],
"sleep_none": ["Désactivé", "Off", "Desactivado", "Aus", "Disattivato", "Desativado"],
"sleep_in": ["Dans %d minutes", "In %d minutes", "En %d minutos", "In %d Minuten", "Tra %d minuti", "Dentro de %d minutos"],
"sleep_prog": ["À la fin de l'émission", "At the end of the programme", "Al final del programa", "Am Ende der Sendung", "Alla fine del programma", "No fim do programa"],
"sleep_at": ["Arrêt auto à %s", "Sleep timer set for %s", "Apagado auto a las %s", "Sleep-Timer auf %s gestellt", "Spegnimento auto alle %s", "Desligar auto às %s"],
"sleep_cancelled": ["Arrêt auto désactivé", "Sleep timer off", "Apagado auto desactivado", "Sleep-Timer aus", "Spegnimento auto disattivato", "Desligar auto desativado"],
"sleep_warn_close": ["Fermeture de HomeRun Player dans %d s", "HomeRun Player closing in %d s", "HomeRun Player se cerrará en %d s", "HomeRun Player wird in %d s geschlossen", "HomeRun Player si chiuderà tra %d s", "O HomeRun Player fecha em %d s"],
"sleep_at_rec": ["Arrêt auto à %s, une fois les enregistrements finis", "Sleep timer set for %s, once recordings are finished", "Apagado auto a las %s, al terminar las grabaciones", "Sleep-Timer auf %s gestellt, nach Ende der Aufnahmen", "Spegnimento auto alle %s, a registrazioni finite", "Desligar auto às %s, depois das gravações"],
"sleep_wait": ["Arrêt auto : attend la fin des enregistrements", "Sleep timer: waiting for recordings to finish", "Apagado auto: espera el final de las grabaciones", "Sleep-Timer: wartet auf das Ende der Aufnahmen", "Spegnimento auto: attende la fine delle registrazioni", "Desligar auto: aguarda o fim das gravações"],
"sleep_act_off": ["Éteindre l'ordinateur", "Shut down the computer", "Apagar el ordenador", "Computer herunterfahren", "Spegnere il computer", "Desligar o computador"],
"sleep_act_suspend": ["Mettre l'ordinateur en veille", "Put the computer to sleep", "Suspender el ordenador", "Computer in den Standby versetzen", "Sospendere il computer", "Suspender o computador"],
"sleep_act_close": ["Fermer HomeRun Player", "Close HomeRun Player", "Cerrar HomeRun Player", "HomeRun Player schließen", "Chiudere HomeRun Player", "Fechar o HomeRun Player"],
"sleep_warn_off": ["Arrêt de l'ordinateur dans %d s", "Computer shutting down in %d s", "El ordenador se apagará en %d s", "Computer wird in %d s heruntergefahren", "Il computer si spegnerà tra %d s", "O computador desliga-se em %d s"],
"sleep_warn_suspend": ["Mise en veille dans %d s", "Going to sleep in %d s", "Suspensión en %d s", "Standby in %d s", "Sospensione tra %d s", "Suspensão em %d s"],
"sleep_btn_more": ["+ 15 minutes  (Entrée)", "+ 15 minutes  (Enter)", "+ 15 minutos  (Intro)", "+ 15 Minuten  (Eingabe)", "+ 15 minuti  (Invio)", "+ 15 minutos  (Enter)"],
"sleep_btn_cancel": ["Annuler  (Échap)", "Cancel  (Esc)", "Cancelar  (Esc)", "Abbrechen  (Esc)", "Annulla  (Esc)", "Cancelar  (Esc)"],
"sleep_tip": ["Arrêt auto : éteindre l'ordinateur, le mettre en veille ou fermer l'appli à l'heure voulue", "Sleep timer: shut down the computer, put it to sleep or close the app at the chosen time", "Apagado auto: apagar el ordenador, suspenderlo o cerrar la aplicación a la hora elegida", "Sleep-Timer: Computer zur gewünschten Zeit herunterfahren, in den Standby versetzen oder die App schließen", "Spegnimento auto: spegnere il computer, sospenderlo o chiudere l'app all'ora scelta", "Desligar auto: desligar o computador, suspendê-lo ou fechar a aplicação à hora escolhida"],
"sleep_refused": ["L'appli s'arrêtera, mais le système n'autorise pas l'extinction ou la veille.", "The app will stop, but the system does not allow shutting down or sleeping.", "La aplicación se detendrá, pero el sistema no permite apagar ni suspender.", "Die App wird angehalten, aber das System erlaubt weder Herunterfahren noch Standby.", "L'app si fermerà, ma il sistema non consente lo spegnimento o la sospensione.", "A aplicação vai parar, mas o sistema não permite desligar nem suspender."],
"set_thumbs": ["Miniatures des émissions dans la liste des chaînes", "Programme thumbnails in the channel list", "Miniaturas de los programas en la lista de canales", "Vorschaubilder der Sendungen in der Senderliste", "Miniature dei programmi nell'elenco dei canali", "Miniaturas dos programas na lista de canais"],
"set_thin_bar": ["En bordure fine, barre de commandes masquée (survol du bas)", "With thin border, hide the control bar (hover at the bottom)", "Con borde fino, ocultar la barra de controles (pasar por abajo)", "Bei schmalem Rahmen Bedienleiste ausblenden (unten zeigen)", "Con bordo sottile, nascondi la barra comandi (passaggio in basso)", "Com borda fina, ocultar a barra de comandos (passar em baixo)"],
"menu_hide_ui": ["Masquer l'interface  (H)", "Hide the interface  (H)", "Ocultar la interfaz  (H)", "Oberfläche ausblenden  (H)", "Nascondi l'interfaccia  (H)", "Ocultar a interface  (H)"],
"menu_thin": ["Bordure fine : fenêtre sans barre de titre  (B)", "Thin border: window without title bar  (B)", "Borde fino: ventana sin barra de título  (B)", "Schmaler Rahmen: Fenster ohne Titelleiste  (B)", "Bordo sottile: finestra senza barra del titolo  (B)", "Borda fina: janela sem barra de título  (B)"],
"no_sizes": ["Aucune taille définie (⚙ Paramètres)", "No size defined (⚙ Settings)", "Ningún tamaño definido (⚙ Ajustes)", "Keine Größe festgelegt (⚙ Einstellungen)", "Nessuna dimensione definita (⚙ Impostazioni)", "Nenhum tamanho definido (⚙ Definições)"],
"size_img": ["Image %d×%d", "Picture %d×%d", "Imagen %d×%d", "Bild %d×%d", "Immagine %d×%d", "Imagem %d×%d"],
"size_img_clip": ["Image %d×%d : limitée par l'écran", "Picture %d×%d: limited by the screen", "Imagen %d×%d: limitada por la pantalla", "Bild %d×%d: durch den Bildschirm begrenzt", "Immagine %d×%d: limitata dallo schermo", "Imagem %d×%d: limitada pelo ecrã"],
"set_audio_delay": ["Synchro audio (ms)", "Audio delay (ms)", "Retardo de audio (ms)", "Audio-Verzögerung (ms)", "Ritardo audio (ms)", "Atraso do áudio (ms)"],
"set_autoplay": ["Lancer la lecture automatiquement", "Start playback automatically", "Iniciar la reproducción automáticamente", "Wiedergabe automatisch starten", "Avvia la riproduzione automaticamente", "Iniciar a reprodução automaticamente"],
"set_hud": ["Incrustation HUD (secondes, 0 = aucune)", "HUD overlay (seconds, 0 = none)", "Superposición HUD (segundos, 0 = ninguna)", "HUD-Einblendung (Sekunden, 0 = keine)", "Sovrimpressione HUD (secondi, 0 = nessuna)", "Sobreposição HUD (segundos, 0 = nenhuma)"],
"set_pip_size": ["Taille du PIP (% de la largeur de l'image)", "PiP size (% of the picture width)", "Tamaño del PiP (% del ancho de la imagen)", "PiP-Größe (% der Bildbreite)", "Dimensione del PiP (% della larghezza dell'immagine)", "Tamanho do PiP (% da largura da imagem)"],
"set_sizes": ["Tailles prédéfinies de l'image (touche T, clic droit sur l'image)", "Preset picture sizes (T key, right-click on the picture)", "Tamaños predefinidos de la imagen (tecla T, clic derecho en la imagen)", "Vordefinierte Bildgrößen (Taste T, Rechtsklick auf das Bild)", "Dimensioni predefinite dell'immagine (tasto T, clic destro sull'immagine)", "Tamanhos predefinidos da imagem (tecla T, clique direito na imagem)"],
"set_sizes_help": ["Séparées par des virgules : 1080p = image 1920×1080, ou 1280x720", "Comma-separated: 1080p = 1920×1080 picture, or 1280x720", "Separados por comas: 1080p = imagen de 1920×1080, o 1280x720", "Durch Kommas getrennt: 1080p = Bild 1920×1080, oder 1280x720", "Separate da virgole: 1080p = immagine 1920×1080, oppure 1280x720", "Separados por vírgulas: 1080p = imagem 1920×1080, ou 1280x720"],

# ---- lecture, état
"opening": ["Ouverture de « %s »…", "Opening “%s”…", "Abriendo «%s»…", "„%s“ wird geöffnet…", "Apertura di «%s»…", "A abrir «%s»…"],
"loading_playlist": ["Chargement de la playlist…", "Loading the playlist…", "Cargando la lista…", "Playlist wird geladen…", "Caricamento della playlist…", "A carregar a lista…"],
"playlist_empty": ["La playlist ne contient aucune chaîne", "The playlist contains no channels", "La lista no contiene ningún canal", "Die Playlist enthält keine Sender", "La playlist non contiene canali", "A lista não contém canais"],
"playlist_error": ["%s\n\nVérifiez l'adresse de la playlist dans ⚙ Paramètres.", "%s\n\nCheck the playlist address in ⚙ Settings.", "%s\n\nCompruebe la dirección de la lista en ⚙ Ajustes.", "%s\n\nPrüfen Sie die Playlist-Adresse unter ⚙ Einstellungen.", "%s\n\nVerificate l'indirizzo della playlist in ⚙ Impostazioni.", "%s\n\nVerifique o endereço da lista em ⚙ Definições."],
"retrying": ["Flux interrompu — nouvelle tentative (%d)…", "Stream interrupted — retrying (%d)…", "Flujo interrumpido — reintentando (%d)…", "Stream unterbrochen — neuer Versuch (%d)…", "Flusso interrotto — nuovo tentativo (%d)…", "Fluxo interrompido — nova tentativa (%d)…"],
"cannot_play": ["Impossible de lire « %s ».\nTous les tuners sont peut-être occupés.", "Cannot play “%s”.\nAll tuners may be busy.", "No se puede reproducir «%s».\nQuizá todos los sintonizadores estén ocupados.", "„%s“ kann nicht wiedergegeben werden.\nMöglicherweise sind alle Tuner belegt.", "Impossibile riprodurre «%s».\nForse tutti i sintonizzatori sono occupati.", "Não é possível reproduzir «%s».\nTalvez todos os sintonizadores estejam ocupados."],
"volume_pct": ["Volume %d %%", "Volume %d %%", "Volumen %d %%", "Lautstärke %d %%", "Volume %d %%", "Volume %d %%"],
"muted": ["Son coupé", "Sound muted", "Sonido silenciado", "Ton aus", "Audio disattivato", "Som cortado"],
"unmuted": ["Son rétabli", "Sound restored", "Sonido restablecido", "Ton an", "Audio riattivato", "Som reposto"],
"next_prog": ["Ensuite %1$s  %2$s", "Next %1$s  %2$s", "Después %1$s  %2$s", "Danach %1$s  %2$s", "Dopo %1$s  %2$s", "A seguir %1$s  %2$s"],
"no_channel_num": ["Pas de chaîne %s", "No channel %s", "No hay canal %s", "Kein Sender %s", "Nessun canale %s", "Sem canal %s"],
"firmware_available": ["HDHomeRun : mise à jour du firmware disponible (%s)", "HDHomeRun: firmware update available (%s)", "HDHomeRun: actualización de firmware disponible (%s)", "HDHomeRun: Firmware-Update verfügbar (%s)", "HDHomeRun: aggiornamento firmware disponibile (%s)", "HDHomeRun: atualização de firmware disponível (%s)"],
"ctx_play": ["Regarder", "Watch", "Ver", "Ansehen", "Guarda", "Ver"],
"ctx_pip": ["Dans l'encart (PIP)", "In the inset (PiP)", "En el recuadro (PiP)", "Im Bild-im-Bild (PiP)", "Nel riquadro (PiP)", "No recorte (PiP)"],
"ctx_rec": ["Enregistrer…", "Record…", "Grabar…", "Aufnehmen…", "Registra…", "Gravar…"],

# ---- PIP
"pip_title": ["Image dans l'image (PIP)", "Picture-in-picture (PiP)", "Imagen en imagen (PiP)", "Bild im Bild (PiP)", "Picture-in-picture (PiP)", "Imagem na imagem (PiP)"],
"pip_choose": ["Chaîne de l'encart", "Inset channel", "Canal del recuadro", "Sender im Bild-im-Bild", "Canale del riquadro", "Canal do recorte"],
"pip_change": ["Changer de chaîne", "Change channel", "Cambiar de canal", "Sender wechseln", "Cambia canale", "Mudar de canal"],
"pip_swap": ["Inverser les images", "Swap pictures", "Intercambiar imágenes", "Bilder tauschen", "Inverti le immagini", "Trocar as imagens"],
"pip_sound_to_pip": ["Son de l'encart", "Sound from the inset", "Sonido del recuadro", "Ton vom Bild-im-Bild", "Audio del riquadro", "Som do recorte"],
"pip_sound_to_main": ["Son de l'image principale", "Sound from the main picture", "Sonido de la imagen principal", "Ton vom Hauptbild", "Audio dell'immagine principale", "Som da imagem principal"],
"pip_move": ["Déplacer l'encart", "Move the inset", "Mover el recuadro", "Bild-im-Bild verschieben", "Sposta il riquadro", "Mover o recorte"],
"side_on": ["Deux images côte à côte", "Two pictures side by side", "Dos imágenes una al lado de otra", "Zwei Bilder nebeneinander", "Due immagini affiancate", "Duas imagens lado a lado"],
"side_off": ["Revenir à l'encart", "Back to the inset", "Volver al recuadro", "Zurück zum Bild-im-Bild", "Torna al riquadro", "Voltar ao recorte"],
"side_sound_left": ["Son : image de gauche", "Sound: left picture", "Sonido: imagen izquierda", "Ton: linkes Bild", "Audio: immagine a sinistra", "Som: imagem da esquerda"],
"side_sound_right": ["Son : image de droite", "Sound: right picture", "Sonido: imagen derecha", "Ton: rechtes Bild", "Audio: immagine a destra", "Som: imagem da direita"],
"btn_side": ["◫ Côte à côte", "◫ Side by side", "◫ En paralelo", "◫ Nebeneinander", "◫ Affiancate", "◫ Lado a lado"],
"about_title": ["À propos et contact", "About and contact", "Acerca de y contacto", "Info und Kontakt", "Informazioni e contatti", "Acerca de e contacto"],
"about_text": ["Lecteur TV gratuit et indépendant pour les tuners HDHomeRun.\n\nQuestions, bugs et demandes :\n%1$s\n\nPage du projet :\n%2$s", "Free, independent TV player for HDHomeRun tuners.\n\nQuestions, bugs and requests:\n%1$s\n\nProject page:\n%2$s", "Reproductor de TV gratuito e independiente para sintonizadores HDHomeRun.\n\nPreguntas, errores y peticiones:\n%1$s\n\nPágina del proyecto:\n%2$s", "Kostenloser, unabhängiger TV-Player für HDHomeRun-Tuner.\n\nFragen, Fehler und Wünsche:\n%1$s\n\nProjektseite:\n%2$s", "Lettore TV gratuito e indipendente per i sintonizzatori HDHomeRun.\n\nDomande, bug e richieste:\n%1$s\n\nPagina del progetto:\n%2$s", "Leitor de TV gratuito e independente para sintonizadores HDHomeRun.\n\nPerguntas, erros e pedidos:\n%1$s\n\nPágina do projeto:\n%2$s"],
"pip_close": ["Fermer l'encart", "Close the inset", "Cerrar el recuadro", "Bild-im-Bild schließen", "Chiudi il riquadro", "Fechar o recorte"],
"pip_sound_pip": ["Son : encart", "Sound: inset", "Sonido: recuadro", "Ton: Bild-im-Bild", "Audio: riquadro", "Som: recorte"],
"pip_sound_main": ["Son : image principale", "Sound: main picture", "Sonido: imagen principal", "Ton: Hauptbild", "Audio: immagine principale", "Som: imagem principal"],

# ---- langues
"lang_title": ["Langue et sous-titres", "Language and subtitles", "Idioma y subtítulos", "Sprache und Untertitel", "Lingua e sottotitoli", "Idioma e legendas"],
"trk_audio_item": ["Langue audio : %s", "Audio language: %s", "Idioma de audio: %s", "Audiosprache: %s", "Lingua audio: %s", "Idioma do áudio: %s"],
"trk_spu_item": ["Sous-titres : %s", "Subtitles: %s", "Subtítulos: %s", "Untertitel: %s", "Sottotitoli: %s", "Legendas: %s"],
"trk_spu_off": ["Désactivés", "Off", "Desactivados", "Aus", "Disattivati", "Desativadas"],
"trk_none": ["Aucune piste audio ni sous-titres sur cette chaîne", "No audio tracks or subtitles on this channel", "Sin pistas de audio ni subtítulos en este canal", "Keine Tonspuren oder Untertitel auf diesem Sender", "Nessuna traccia audio né sottotitoli su questo canale", "Sem faixas de áudio nem legendas neste canal"],
"trk_qaa": ["Version originale", "Original version", "Versión original", "Originalfassung", "Versione originale", "Versão original"],
"trk_qad": ["Audiodescription", "Audio description", "Audiodescripción", "Audiodeskription", "Audiodescrizione", "Audiodescrição"],
"trk_qtz": ["Version multilingue", "Multilingual version", "Versión multilingüe", "Mehrsprachige Fassung", "Versione multilingue", "Versão multilingue"],
"trk_mis": ["Non codée", "Uncoded", "Sin codificar", "Nicht codiert", "Non codificata", "Não codificada"],
"trk_und": ["Indéterminée", "Undetermined", "Indeterminado", "Unbestimmt", "Indeterminata", "Indeterminado"],
"trk_ad": ["audiodescription", "audio description", "audiodescripción", "Audiodeskription", "audiodescrizione", "audiodescrição"],
"trk_hoh": ["malentendants", "hard of hearing", "personas con discapacidad auditiva", "Hörgeschädigte", "non udenti", "deficientes auditivos"],

# ---- guide
"guide_title": ["Guide TV", "TV guide", "Guía de TV", "TV-Programm", "Guida TV", "Guia de TV"],
"guide_loading": ["Guide TV : chargement…", "TV guide: loading…", "Guía de TV: cargando…", "TV-Programm: wird geladen…", "Guida TV: caricamento…", "Guia de TV: a carregar…"],
"guide_refresh": ["Actualiser", "Refresh", "Actualizar", "Aktualisieren", "Aggiorna", "Atualizar"],
"guide_watch": ["Regarder", "Watch", "Ver", "Ansehen", "Guarda", "Ver"],
"guide_record": ["Enregistrer", "Record", "Grabar", "Aufnehmen", "Registra", "Gravar"],
"guide_no_data": ["Pas de programme", "No programme", "Sin programa", "Kein Programm", "Nessun programma", "Sem programa"],
"guide_err_no_tuner": ["Guide TV indisponible : aucun HDHomeRun détecté (%s)", "TV guide unavailable: no HDHomeRun found (%s)", "Guía de TV no disponible: no se ha detectado ningún HDHomeRun (%s)", "TV-Programm nicht verfügbar: kein HDHomeRun gefunden (%s)", "Guida TV non disponibile: nessun HDHomeRun rilevato (%s)", "Guia de TV indisponível: nenhum HDHomeRun detetado (%s)"],
"guide_err_service": ["Guide TV indisponible : %s", "TV guide unavailable: %s", "Guía de TV no disponible: %s", "TV-Programm nicht verfügbar: %s", "Guida TV non disponibile: %s", "Guia de TV indisponível: %s"],
"guide_err_empty": ["Guide TV indisponible : le service guide n'a renvoyé aucun programme", "TV guide unavailable: the guide service returned no programmes", "Guía de TV no disponible: el servicio no devolvió ningún programa", "TV-Programm nicht verfügbar: der Dienst hat keine Sendungen geliefert", "Guida TV non disponibile: il servizio non ha restituito programmi", "Guia de TV indisponível: o serviço não devolveu programas"],

# ---- enregistrement
"recordings": ["Enregistrements", "Recordings", "Grabaciones", "Aufnahmen", "Registrazioni", "Gravações"],
"rec_title": ["Enregistrer %s", "Record %s", "Grabar %s", "%s aufnehmen", "Registra %s", "Gravar %s"],
"rec_until_end": ["Jusqu'à la fin de « %1$s » (%2$s)", "Until the end of “%1$s” (%2$s)", "Hasta el final de «%1$s» (%2$s)", "Bis zum Ende von „%1$s“ (%2$s)", "Fino alla fine di «%1$s» (%2$s)", "Até ao fim de «%1$s» (%2$s)"],
"rec_for": ["Enregistrer %s", "Record %s", "Grabar %s", "%s aufnehmen", "Registra %s", "Gravar %s"],
"rec_unlimited": ["Enregistrer sans limite", "Record without limit", "Grabar sin límite", "Ohne Begrenzung aufnehmen", "Registra senza limite", "Gravar sem limite"],
"rec_stop_one": ["Arrêter l'enregistrement de %s", "Stop recording %s", "Detener la grabación de %s", "Aufnahme von %s stoppen", "Ferma la registrazione di %s", "Parar a gravação de %s"],
"rec_started": ["● Enregistrement de %s (sans limite)", "● Recording %s (no limit)", "● Grabando %s (sin límite)", "● Aufnahme von %s (ohne Begrenzung)", "● Registrazione di %s (senza limite)", "● A gravar %s (sem limite)"],
"rec_started_until": ["● Enregistrement de %1$s jusqu'à %2$s", "● Recording %1$s until %2$s", "● Grabando %1$s hasta las %2$s", "● Aufnahme von %1$s bis %2$s", "● Registrazione di %1$s fino alle %2$s", "● A gravar %1$s até às %2$s"],
"rec_done": ["Enregistrement de %1$s terminé · %2$s · %3$s", "Recording of %1$s finished · %2$s · %3$s", "Grabación de %1$s terminada · %2$s · %3$s", "Aufnahme von %1$s beendet · %2$s · %3$s", "Registrazione di %1$s terminata · %2$s · %3$s", "Gravação de %1$s terminada · %2$s · %3$s"],
"rec_stopped_err": ["Enregistrement de %1$s arrêté (%2$s) · %3$s · %4$s", "Recording of %1$s stopped (%2$s) · %3$s · %4$s", "Grabación de %1$s detenida (%2$s) · %3$s · %4$s", "Aufnahme von %1$s abgebrochen (%2$s) · %3$s · %4$s", "Registrazione di %1$s interrotta (%2$s) · %3$s · %4$s", "Gravação de %1$s parada (%2$s) · %3$s · %4$s"],
"rec_failed": ["Enregistrement de %1$s impossible : %2$s", "Cannot record %1$s: %2$s", "No se puede grabar %1$s: %2$s", "Aufnahme von %1$s nicht möglich: %2$s", "Impossibile registrare %1$s: %2$s", "Não é possível gravar %1$s: %2$s"],
"rec_ac4_conv": ["son AC-4 converti en AC-3", "AC-4 sound converted to AC-3", "sonido AC-4 convertido a AC-3", "AC-4-Ton in AC-3 umgewandelt", "audio AC-4 convertito in AC-3", "som AC-4 convertido em AC-3"],
"rec_ac4_ff_stopped": ["ffmpeg AC-4 s'est arrêté", "ffmpeg AC-4 stopped", "ffmpeg AC-4 se detuvo", "ffmpeg AC-4 wurde beendet", "ffmpeg AC-4 si è fermato", "o ffmpeg AC-4 parou"],
"rec_no_data": ["aucune donnée reçue", "no data received", "no se recibieron datos", "keine Daten empfangen", "nessun dato ricevuto", "nenhum dado recebido"],
"rec_err_no_tuner": ["aucun tuner libre", "no tuner available", "ningún sintonizador libre", "kein Tuner frei", "nessun sintonizzatore libero", "nenhum sintonizador livre"],
"rec_until": ["jusqu'à %s", "until %s", "hasta las %s", "bis %s", "fino alle %s", "até às %s"],
"rec_no_limit": ["sans limite", "no limit", "sin límite", "ohne Begrenzung", "senza limite", "sem limite"],
"rec_starting": ["Démarrage…", "Starting…", "Iniciando…", "Wird gestartet…", "Avvio…", "A iniciar…"],
"rec_stop_all": ["Tout arrêter", "Stop all", "Detener todo", "Alle stoppen", "Ferma tutto", "Parar tudo"],
"rec_stop": ["Arrêter", "Stop", "Detener", "Stoppen", "Ferma", "Parar"],
"rec_stop_confirm": ["Arrêter cet enregistrement ?", "Stop this recording?", "¿Detener esta grabación?", "Diese Aufnahme stoppen?", "Fermare questa registrazione?", "Parar esta gravação?"],
"rec_indicator": ["● ENR", "● REC", "● GRAB", "● AUFN", "● REG", "● GRAV"],
"rec_live_line": ["En cours · %1$s · %2$s", "Recording · %1$s · %2$s", "Grabando · %1$s · %2$s", "Läuft · %1$s · %2$s", "In corso · %1$s · %2$s", "A gravar · %1$s · %2$s"],
"rec_resume_at": ["reprise à %s", "resume at %s", "continuar en %s", "fortsetzen bei %s", "riprendi da %s", "retomar em %s"],
"rec_play": ["Lire", "Play", "Reproducir", "Abspielen", "Riproduci", "Reproduzir"],
"rec_play_start": ["Lire depuis le début", "Play from the start", "Reproducir desde el principio", "Von Anfang an abspielen", "Riproduci dall'inizio", "Reproduzir desde o início"],
"rec_empty": ["Aucun enregistrement", "No recordings", "Ninguna grabación", "Keine Aufnahmen", "Nessuna registrazione", "Nenhuma gravação"],
"rec_folder": ["Dossier : %s", "Folder: %s", "Carpeta: %s", "Ordner: %s", "Cartella: %s", "Pasta: %s"],
"rec_delete_title": ["Supprimer", "Delete", "Eliminar", "Löschen", "Elimina", "Eliminar"],
"rec_delete_msg": ["Supprimer « %s » ?\n\nLe fichier sera placé dans la Corbeille.", "Delete “%s”?\n\nThe file will be moved to the Trash.", "¿Eliminar «%s»?\n\nEl archivo se moverá a la Papelera.", "„%s“ löschen?\n\nDie Datei wird in den Papierkorb verschoben.", "Eliminare «%s»?\n\nIl file sarà spostato nel Cestino.", "Eliminar «%s»?\n\nO ficheiro será movido para o Lixo."],
"delete": ["Supprimer", "Delete", "Eliminar", "Löschen", "Elimina", "Eliminar"],
"notif_channel_rec": ["Enregistrements", "Recordings", "Grabaciones", "Aufnahmen", "Registrazioni", "Gravações"],

# ---- tuner
"tuner_title": ["Tuner HDHomeRun", "HDHomeRun tuner", "Sintonizador HDHomeRun", "HDHomeRun-Tuner", "Sintonizzatore HDHomeRun", "Sintonizador HDHomeRun"],
"tuner_loading": ["Lecture de %s…", "Reading %s…", "Leyendo %s…", "%s wird gelesen…", "Lettura di %s…", "A ler %s…"],
"tuner_unreachable": ["HDHomeRun injoignable (%1$s) : %2$s", "HDHomeRun unreachable (%1$s): %2$s", "HDHomeRun inaccesible (%1$s): %2$s", "HDHomeRun nicht erreichbar (%1$s): %2$s", "HDHomeRun irraggiungibile (%1$s): %2$s", "HDHomeRun inacessível (%1$s): %2$s"],
"tuner_name": ["Nom", "Name", "Nombre", "Name", "Nome", "Nome"],
"tuner_model": ["Modèle", "Model", "Modelo", "Modell", "Modello", "Modelo"],
"tuner_id": ["Identifiant", "Device ID", "Identificador", "Geräte-ID", "Identificativo", "Identificador"],
"tuner_count": ["Tuners", "Tuners", "Sintonizadores", "Tuner", "Sintonizzatori", "Sintonizadores"],
"tuner_fw": ["Firmware", "Firmware", "Firmware", "Firmware", "Firmware", "Firmware"],
"tuner_upgrade": ["Mise à jour du firmware disponible : %s\nElle s'installe depuis la page du tuner ou l'appli HDHomeRun.", "Firmware update available: %s\nInstall it from the tuner's page or the HDHomeRun app.", "Actualización de firmware disponible: %s\nSe instala desde la página del sintonizador o la app HDHomeRun.", "Firmware-Update verfügbar: %s\nInstallation über die Seite des Tuners oder die HDHomeRun-App.", "Aggiornamento firmware disponibile: %s\nSi installa dalla pagina del sintonizzatore o dall'app HDHomeRun.", "Atualização de firmware disponível: %s\nInstala-se a partir da página do sintonizador ou da app HDHomeRun."],
"tuner_up_to_date": ["Firmware à jour", "Firmware up to date", "Firmware actualizado", "Firmware aktuell", "Firmware aggiornato", "Firmware atualizado"],
"tuner_refresh": ["Actualiser", "Refresh", "Actualizar", "Aktualisieren", "Aggiorna", "Atualizar"],
"tuner_web": ["Page du tuner", "Tuner page", "Página del sintonizador", "Tuner-Seite", "Pagina del sintonizzatore", "Página do sintonizador"],
"scan_title": ["Scan des chaînes", "Channel scan", "Búsqueda de canales", "Sendersuchlauf", "Ricerca canali", "Procura de canais"],
"scan_help": ["Recherche toutes les chaînes reçues par l'antenne. Pendant le scan, le tuner ne peut rien diffuser ; la liste des chaînes est remplacée à la fin.", "Searches for all channels received by the antenna. The tuner cannot stream during the scan; the channel list is replaced at the end.", "Busca todos los canales recibidos por la antena. Durante la búsqueda el sintonizador no puede emitir; la lista se sustituye al final.", "Sucht alle über die Antenne empfangenen Sender. Während des Suchlaufs kann der Tuner nichts streamen; die Senderliste wird am Ende ersetzt.", "Cerca tutti i canali ricevuti dall'antenna. Durante la ricerca il sintonizzatore non può trasmettere; l'elenco viene sostituito alla fine.", "Procura todos os canais recebidos pela antena. Durante a procura o sintonizador não pode transmitir; a lista é substituída no fim."],
"scan_confirm": ["Lancer un scan des chaînes ? La lecture en cours et les enregistrements seront interrompus.", "Start a channel scan? Current playback and recordings will be interrupted.", "¿Iniciar una búsqueda de canales? Se interrumpirán la reproducción y las grabaciones.", "Sendersuchlauf starten? Wiedergabe und Aufnahmen werden unterbrochen.", "Avviare una ricerca canali? La riproduzione e le registrazioni saranno interrotte.", "Iniciar uma procura de canais? A reprodução e as gravações serão interrompidas."],
"scan_start": ["Lancer le scan", "Start scan", "Iniciar búsqueda", "Suchlauf starten", "Avvia ricerca", "Iniciar procura"],
"scan_abort": ["Arrêter le scan", "Stop scan", "Detener búsqueda", "Suchlauf abbrechen", "Interrompi ricerca", "Parar procura"],
"scan_progress": ["Scan : %1$d %% · %2$d chaînes trouvées", "Scan: %1$d %% · %2$d channels found", "Búsqueda: %1$d %% · %2$d canales encontrados", "Suchlauf: %1$d %% · %2$d Sender gefunden", "Ricerca: %1$d %% · %2$d canali trovati", "Procura: %1$d %% · %2$d canais encontrados"],
"scan_done": ["Scan terminé. La liste des chaînes sera rechargée.", "Scan finished. The channel list will be reloaded.", "Búsqueda terminada. La lista de canales se recargará.", "Suchlauf beendet. Die Senderliste wird neu geladen.", "Ricerca terminata. L'elenco dei canali sarà ricaricato.", "Procura terminada. A lista de canais será recarregada."],
"scan_failed": ["Le scan n'a pas pu démarrer : %s", "The scan could not start: %s", "No se pudo iniciar la búsqueda: %s", "Suchlauf konnte nicht starten: %s", "Impossibile avviare la ricerca: %s", "Não foi possível iniciar a procura: %s"],

# ---- mises à jour
"update_banner": ["Nouvelle version %s disponible — toucher pour télécharger (appui long : ignorer)", "New version %s available — tap to download (long press: ignore)", "Nueva versión %s disponible — toque para descargar (pulsación larga: ignorar)", "Neue Version %s verfügbar — tippen zum Herunterladen (lange drücken: ignorieren)", "Nuova versione %s disponibile — tocca per scaricare (pressione lunga: ignora)", "Nova versão %s disponível — toque para transferir (toque longo: ignorar)"],
"update_checking": ["Vérification…", "Checking…", "Comprobando…", "Wird geprüft…", "Verifica…", "A verificar…"],
"update_none": ["Version %1$s à jour (dernière : %2$s)", "Version %1$s is up to date (latest: %2$s)", "Versión %1$s actualizada (última: %2$s)", "Version %1$s ist aktuell (neueste: %2$s)", "Versione %1$s aggiornata (ultima: %2$s)", "Versão %1$s atualizada (última: %2$s)"],
"update_failed": ["Vérification impossible : %s", "Check failed: %s", "No se pudo comprobar: %s", "Prüfung fehlgeschlagen: %s", "Verifica non riuscita: %s", "Não foi possível verificar: %s"],
"version_current": ["Version %s", "Version %s", "Versión %s", "Version %s", "Versione %s", "Versão %s"],

# ---- paramètres
"set_cat_play": ["Lecture", "Playback", "Reproducción", "Wiedergabe", "Riproduzione", "Reprodução"],
"set_cat_guide": ["Guide TV et enregistrement", "TV guide and recording", "Guía de TV y grabación", "TV-Programm und Aufnahme", "Guida TV e registrazione", "Guia de TV e gravação"],
"set_cat_ui": ["Interface", "Interface", "Interfaz", "Oberfläche", "Interfaccia", "Interface"],
"set_cat_tuner": ["HDHomeRun et mises à jour", "HDHomeRun and updates", "HDHomeRun y actualizaciones", "HDHomeRun und Updates", "HDHomeRun e aggiornamenti", "HDHomeRun e atualizações"],
"set_playlist": ["Adresse de la playlist (lineup.m3u)", "Playlist address (lineup.m3u)", "Dirección de la lista (lineup.m3u)", "Playlist-Adresse (lineup.m3u)", "Indirizzo della playlist (lineup.m3u)", "Endereço da lista (lineup.m3u)"],
"set_playlist_help": ["Exemple : http://192.168.1.90/lineup.m3u", "Example: http://192.168.1.90/lineup.m3u", "Ejemplo: http://192.168.1.90/lineup.m3u", "Beispiel: http://192.168.1.90/lineup.m3u", "Esempio: http://192.168.1.90/lineup.m3u", "Exemplo: http://192.168.1.90/lineup.m3u"],
"set_resume": ["Reprendre la dernière chaîne au démarrage", "Resume the last channel at startup", "Reanudar el último canal al iniciar", "Beim Start den letzten Sender fortsetzen", "Riprendi l'ultimo canale all'avvio", "Retomar o último canal ao iniciar"],
"set_cache": ["Mémoire tampon réseau", "Network cache", "Caché de red", "Netzwerkpuffer", "Cache di rete", "Cache de rede"],
"set_hw": ["Décodage matériel", "Hardware decoding", "Decodificación por hardware", "Hardware-Dekodierung", "Decodifica hardware", "Descodificação por hardware"],
"set_hw_help": ["Désactivez-le si l'image est verte ou saccadée", "Turn it off if the picture is green or choppy", "Desactívela si la imagen se ve verde o a saltos", "Deaktivieren, wenn das Bild grün ist oder ruckelt", "Disattivatela se l'immagine è verde o scattosa", "Desative-a se a imagem estiver verde ou aos saltos"],
"set_deint": ["Désentrelacement", "Deinterlacing", "Desentrelazado", "Deinterlacing", "Deinterlacciamento", "Desentrelaçamento"],
"set_aspect": ["Format d'image", "Aspect ratio", "Relación de aspecto", "Seitenverhältnis", "Formato immagine", "Proporção da imagem"],
"set_guide": ["Guide TV", "TV guide", "Guía de TV", "TV-Programm", "Guida TV", "Guia de TV"],
"set_guide_help": ["Programme en cours sous chaque chaîne (service guide de SiliconDust)", "Current programme under each channel (SiliconDust guide service)", "Programa actual bajo cada canal (servicio de guía de SiliconDust)", "Aktuelle Sendung unter jedem Sender (Programmdienst von SiliconDust)", "Programma in corso sotto ogni canale (servizio guida di SiliconDust)", "Programa atual sob cada canal (serviço de guia da SiliconDust)"],
"set_rec_pre": ["Marge avant le début de l'émission (s)", "Start recording early by (s)", "Margen antes del inicio del programa (s)", "Vorlauf vor Sendungsbeginn (s)", "Margine prima dell'inizio del programma (s)", "Margem antes do início do programa (s)"],
"set_margin": ["Marge après la fin de l'émission (s)", "Keep recording after the end for (s)", "Margen tras el final del programa (s)", "Nachlauf nach Sendungsende (s)", "Margine dopo la fine del programma (s)", "Margem após o fim do programa (s)"],
"set_lang": ["Langue / Language", "Language", "Idioma", "Sprache", "Lingua", "Idioma"],
"set_tuner_help": ["Modèle, firmware, scan des chaînes", "Model, firmware, channel scan", "Modelo, firmware, búsqueda de canales", "Modell, Firmware, Sendersuchlauf", "Modello, firmware, ricerca canali", "Modelo, firmware, procura de canais"],
"set_updchk": ["Signaler les nouvelles versions", "Report new versions", "Avisar de nuevas versiones", "Neue Versionen melden", "Segnala nuove versioni", "Avisar de novas versões"],
"set_updnow": ["Vérifier maintenant", "Check now", "Comprobar ahora", "Jetzt prüfen", "Verifica ora", "Verificar agora"],
}

PLURALS = {
"rec_notif_title": [
    ("%d enregistrement en cours", "%d enregistrements en cours"),
    ("%d recording in progress", "%d recordings in progress"),
    ("%d grabación en curso", "%d grabaciones en curso"),
    ("%d Aufnahme läuft", "%d Aufnahmen laufen"),
    ("%d registrazione in corso", "%d registrazioni in corso"),
    ("%d gravação em curso", "%d gravações em curso"),
],
}

ARRAYS = {
"cache_labels": [
    ["300 ms", "1 s", "2 s", "3 s", "5 s"]] * 6,
"deint_labels": [
    ["Désactivé", "Yadif", "Yadif 2x (fluide)", "Bob", "Linéaire", "Mélange"],
    ["Off", "Yadif", "Yadif 2x (smooth)", "Bob", "Linear", "Blend"],
    ["Desactivado", "Yadif", "Yadif 2x (fluido)", "Bob", "Lineal", "Mezcla"],
    ["Aus", "Yadif", "Yadif 2x (flüssig)", "Bob", "Linear", "Mischen"],
    ["Disattivato", "Yadif", "Yadif 2x (fluido)", "Bob", "Lineare", "Miscela"],
    ["Desativado", "Yadif", "Yadif 2x (fluido)", "Bob", "Linear", "Mistura"]],
"aspect_labels": [
    [d, "16:9", "4:3", "16:10", "21:9", "2.35:1"] for d in ["Par défaut", "Default", "Predeterminado", "Standard", "Predefinito", "Predefinido"]],
"timefmt_labels": [
    ["Celui du système (automatique)", "24 heures (20:30)", "12 heures (8:30 PM)"],
    ["System setting (automatic)", "24-hour (20:30)", "12-hour (8:30 PM)"],
    ["El del sistema (automático)", "24 horas (20:30)", "12 horas (8:30 PM)"],
    ["Wie im System (automatisch)", "24 Stunden (20:30)", "12 Stunden (8:30 PM)"],
    ["Quello del sistema (automatico)", "24 ore (20:30)", "12 ore (8:30 PM)"],
    ["O do sistema (automático)", "24 horas (20:30)", "12 horas (8:30 PM)"]],
"barmode_labels": [
    ["Automatique (masquée en plein écran)", "Toujours visible", "Masquée : clic droit sur l'image"],
    ["Automatic (hidden in full screen)", "Always visible", "Hidden: right-click the picture"],
    ["Automática (oculta en pantalla completa)", "Siempre visible", "Oculta: clic derecho en la imagen"],
    ["Automatisch (im Vollbild ausgeblendet)", "Immer sichtbar", "Ausgeblendet: Rechtsklick auf das Bild"],
    ["Automatica (nascosta a schermo intero)", "Sempre visibile", "Nascosta: clic destro sull'immagine"],
    ["Automática (oculta em ecrã inteiro)", "Sempre visível", "Oculta: clique direito na imagem"]],
"days_labels": [
    ["Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"],
    ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"],
    ["Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado"],
    ["Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"],
    ["Domenica", "Lunedì", "Martedì", "Mercoledì", "Giovedì", "Venerdì", "Sabato"],
    ["Domingo", "Segunda", "Terça", "Quarta", "Quinta", "Sexta", "Sábado"]],
"days_short_labels": [
    ["dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."],
    ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"],
    ["dom.", "lun.", "mar.", "mié.", "jue.", "vie.", "sáb."],
    ["So.", "Mo.", "Di.", "Mi.", "Do.", "Fr.", "Sa."],
    ["dom", "lun", "mar", "mer", "gio", "ven", "sab"],
    ["dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."]],
"lang_labels": [
    [d, "Français", "English", "Español", "Deutsch", "Italiano", "Português"] for d in
    ["Langue du système", "System language", "Idioma del sistema", "Systemsprache", "Lingua di sistema", "Idioma do sistema"]],
}
ARRAY_VALUES = {
"cache_values": ["300", "1000", "2000", "3000", "5000"],
"deint_values": ["off", "yadif", "yadif2x", "bob", "linear", "blend"],
"aspect_values": ["", "16:9", "4:3", "16:10", "21:9", "235:100"],
"lang_values": ["", "fr", "en", "es", "de", "it", "pt"],
"timefmt_values": ["0", "1", "2"],
"barmode_values": ["0", "1", "2"],
"days_values": ["0", "1", "2", "3", "4", "5", "6"],
"days_short_values": ["0", "1", "2", "3", "4", "5", "6"],
}



# ---- textes propres à la version Linux (bureau)
LINUX = {
"cancel": ["Annuler", "Cancel", "Cancelar", "Abbrechen", "Annulla", "Cancelar"],
"ok": ["OK"] * 6,
"close": ["Fermer", "Close", "Cerrar", "Schließen", "Chiudi", "Fechar"],
"quit": ["Quitter", "Quit", "Salir", "Beenden", "Esci", "Sair"],
"quit_rec": ["Des enregistrements sont en cours. Quitter les arrête.", "Recordings are in progress. Quitting will stop them.", "Hay grabaciones en curso. Salir las detendrá.", "Es laufen Aufnahmen. Beim Beenden werden sie gestoppt.", "Ci sono registrazioni in corso. Uscire le interromperà.", "Há gravações em curso. Sair vai pará-las."],
"no_playlist": ["Aucune playlist.\nIndiquez l'adresse de votre lineup.m3u dans ⚙ Paramètres.", "No playlist.\nEnter the address of your lineup.m3u in ⚙ Settings.", "Sin lista.\nIndique la dirección de su lineup.m3u en ⚙ Ajustes.", "Keine Playlist.\nGeben Sie die Adresse Ihrer lineup.m3u unter ⚙ Einstellungen an.", "Nessuna playlist.\nIndicate l'indirizzo del vostro lineup.m3u in ⚙ Impostazioni.", "Sem lista.\nIndique o endereço do seu lineup.m3u em ⚙ Definições."],
"choose_channel": ["Choisissez une chaîne dans la liste\n(ou ← → pour zapper).", "Choose a channel from the list\n(or ← → to zap).", "Elija un canal de la lista\n(o ← → para cambiar).", "Wählen Sie einen Sender aus der Liste\n(oder ← → zum Umschalten).", "Scegliete un canale dall'elenco\n(o ← → per cambiare).", "Escolha um canal da lista\n(ou ← → para mudar)."],
"channels_count": ["%d chaînes", "%d channels", "%d canales", "%d Sender", "%d canali", "%d canais"],
"vlc_failed": ["libVLC introuvable ou incomplet.\nInstallez les paquets libvlc5 et vlc-plugin-base (ou VLC 3.x).", "libVLC missing or incomplete.\nInstall the libvlc5 and vlc-plugin-base packages (or VLC 3.x).", "libVLC no encontrado o incompleto.\nInstale los paquetes libvlc5 y vlc-plugin-base (o VLC 3.x).", "libVLC fehlt oder ist unvollständig.\nInstallieren Sie die Pakete libvlc5 und vlc-plugin-base (oder VLC 3.x).", "libVLC mancante o incompleto.\nInstallate i pacchetti libvlc5 e vlc-plugin-base (o VLC 3.x).", "libVLC em falta ou incompleto.\nInstale os pacotes libvlc5 e vlc-plugin-base (ou o VLC 3.x)."],
"update_banner_desk": ["Nouvelle version %s disponible", "New version %s available", "Nueva versión %s disponible", "Neue Version %s verfügbar", "Nuova versione %s disponibile", "Nova versão %s disponível"],
"update_download": ["Télécharger", "Download", "Descargar", "Herunterladen", "Scarica", "Transferir"],
"update_notes": ["Nouveautés", "What's new", "Novedades", "Neuigkeiten", "Novità", "Novidades"],
"update_ignore": ["Ne plus signaler cette version", "Don't report this version again", "No volver a avisar de esta versión", "Diese Version nicht mehr melden", "Non segnalare più questa versione", "Não voltar a avisar desta versão"],
"set_rec_dir": ["Dossier des enregistrements", "Recordings folder", "Carpeta de grabaciones", "Aufnahmeordner", "Cartella delle registrazioni", "Pasta das gravações"],
"choose": ["Choisir…", "Choose…", "Elegir…", "Auswählen…", "Scegli…", "Escolher…"],
"set_lang_restart": ["La nouvelle langue sera appliquée au prochain démarrage.", "The new language will be applied at the next start.", "El nuevo idioma se aplicará en el próximo inicio.", "Die neue Sprache wird beim nächsten Start übernommen.", "La nuova lingua sarà applicata al prossimo avvio.", "O novo idioma será aplicado no próximo arranque."],
"rec_open_folder": ["Ouvrir le dossier", "Open folder", "Abrir carpeta", "Ordner öffnen", "Apri cartella", "Abrir pasta"],
"rec_dir_error": ["Impossible de créer le dossier %s", "Cannot create folder %s", "No se puede crear la carpeta %s", "Ordner %s kann nicht erstellt werden", "Impossibile creare la cartella %s", "Não é possível criar a pasta %s"],
"guide_now": ["Maintenant", "Now", "Ahora", "Jetzt", "Ora", "Agora"],
# son des chaînes ATSC 3.0 (ac4.c) : textes de src/lang_table.h (Windows) ; « Moteur » → « Lecture »
"ac4_option": ["Son des chaînes ATSC 3.0 (AC-4, États-Unis) : conversion par ffmpeg", "ATSC 3.0 channel sound (AC-4, United States): conversion with ffmpeg", "Sonido de los canales ATSC 3.0 (AC-4, Estados Unidos): conversión con ffmpeg", "Ton der ATSC-3.0-Sender (AC-4, USA): Umwandlung mit ffmpeg", "Audio dei canali ATSC 3.0 (AC-4, Stati Uniti): conversione con ffmpeg", "Som dos canais ATSC 3.0 (AC-4, Estados Unidos): conversão com ffmpeg"],
"ac4_download": ["Télécharger ffmpeg AC-4 et activer", "Download ffmpeg AC-4 and enable", "Descargar ffmpeg AC-4 y activar", "ffmpeg AC-4 herunterladen und aktivieren", "Scarica ffmpeg AC-4 e attiva", "Transferir o ffmpeg AC-4 e ativar"],
"ac4_redownload": ["Retélécharger ffmpeg AC-4", "Download ffmpeg AC-4 again", "Volver a descargar ffmpeg AC-4", "ffmpeg AC-4 erneut herunterladen", "Scarica di nuovo ffmpeg AC-4", "Transferir de novo o ffmpeg AC-4"],
"ac4_downloading": ["Téléchargement de ffmpeg AC-4…", "Downloading ffmpeg AC-4…", "Descargando ffmpeg AC-4…", "ffmpeg AC-4 wird heruntergeladen…", "Download di ffmpeg AC-4…", "A transferir o ffmpeg AC-4…"],
"ac4_installed": ["ffmpeg AC-4 installé. Une chaîne dont VLC ne lit pas le son passe par ffmpeg, qui convertit le son en AC-3.", "ffmpeg AC-4 installed. A channel whose sound VLC cannot play goes through ffmpeg, which converts the sound to AC-3.", "ffmpeg AC-4 instalado. Un canal cuyo sonido VLC no puede leer pasa por ffmpeg, que convierte el sonido a AC-3.", "ffmpeg AC-4 installiert. Ein Sender, dessen Ton VLC nicht abspielen kann, läuft über ffmpeg, das den Ton in AC-3 umwandelt.", "ffmpeg AC-4 installato. Un canale il cui audio VLC non sa leggere passa per ffmpeg, che converte l'audio in AC-3.", "ffmpeg AC-4 instalado. Um canal cujo som o VLC não consegue ler passa pelo ffmpeg, que converte o som para AC-3."],
"ac4_help": ["VLC ne décode pas le son AC-4 des chaînes ATSC 3.0 (muettes). Le bouton installe ffmpeg (librempeg, licence AGPL), qui convertit ce son en AC-3.", "VLC cannot decode the AC-4 sound of ATSC 3.0 channels (they stay silent). The button installs ffmpeg (librempeg, AGPL licence), which converts this sound to AC-3.", "VLC no decodifica el sonido AC-4 de los canales ATSC 3.0 (quedan mudos). El botón instala ffmpeg (librempeg, licencia AGPL), que convierte ese sonido a AC-3.", "VLC kann den AC-4-Ton von ATSC-3.0-Sendern nicht dekodieren (sie bleiben stumm). Die Schaltfläche installiert ffmpeg (librempeg, AGPL-Lizenz), das diesen Ton in AC-3 umwandelt.", "VLC non decodifica l'audio AC-4 dei canali ATSC 3.0 (restano muti). Il pulsante installa ffmpeg (librempeg, licenza AGPL), che converte questo audio in AC-3.", "O VLC não descodifica o som AC-4 dos canais ATSC 3.0 (ficam mudos). O botão instala o ffmpeg (librempeg, licença AGPL), que converte esse som para AC-3."],
"ac4_converting": ["Son AC-4 : conversion par ffmpeg…", "AC-4 sound: converting with ffmpeg…", "Sonido AC-4: conversión con ffmpeg…", "AC-4-Ton: Umwandlung mit ffmpeg…", "Audio AC-4: conversione con ffmpeg…", "Som AC-4: conversão com ffmpeg…"],
"ac4_unplayable_desk": ["Son AC-4 (ATSC 3.0) illisible par VLC : voir ⚙ Paramètres › Lecture", "AC-4 sound (ATSC 3.0) not playable by VLC: see ⚙ Settings › Playback", "Sonido AC-4 (ATSC 3.0) no legible por VLC: ver ⚙ Ajustes › Reproducción", "AC-4-Ton (ATSC 3.0) von VLC nicht abspielbar: siehe ⚙ Einstellungen › Wiedergabe", "Audio AC-4 (ATSC 3.0) non leggibile da VLC: vedi ⚙ Impostazioni › Riproduzione", "Som AC-4 (ATSC 3.0) ilegível pelo VLC: ver ⚙ Definições › Reprodução"],
"ac4_bad_sha": ["fichier téléchargé non conforme (empreinte SHA-256 différente)", "downloaded file does not match (different SHA-256 fingerprint)", "el archivo descargado no es conforme (huella SHA-256 distinta)", "heruntergeladene Datei stimmt nicht (anderer SHA-256-Fingerabdruck)", "file scaricato non conforme (impronta SHA-256 diversa)", "ficheiro transferido não conforme (impressão SHA-256 diferente)"],
"ac4_install_failed": ["impossible d'installer %s dans %s", "cannot install %s in %s", "no se puede instalar %s en %s", "%s kann nicht in %s installiert werden", "impossibile installare %s in %s", "não é possível instalar %s em %s"],
"ac4_dl_failed": ["Téléchargement de ffmpeg AC-4 impossible : %s", "Cannot download ffmpeg AC-4: %s", "No se puede descargar ffmpeg AC-4: %s", "ffmpeg AC-4 kann nicht heruntergeladen werden: %s", "Impossibile scaricare ffmpeg AC-4: %s", "Não é possível transferir o ffmpeg AC-4: %s"],
"ac4_logs": ["Journaux AC-4…", "AC-4 logs…", "Registros AC-4…", "AC-4-Protokolle…", "Log AC-4…", "Registos AC-4…"],
"ac4_no_logs": ["Aucun journal AC-4 pour l'instant.", "No AC-4 log yet.", "Todavía no hay registro AC-4.", "Noch kein AC-4-Protokoll.", "Nessun log AC-4 per ora.", "Ainda não há registo AC-4."],
"log_send": ["Envoyer au développeur…", "Send to the developer…", "Enviar al desarrollador…", "An den Entwickler senden…", "Invia allo sviluppatore…", "Enviar ao programador…"],
"log_send_ask": ["Un message à %1$s va s'ouvrir dans votre messagerie.\n\nJoignez-y ce fichier s'il n'y est pas déjà :\n%2$s\n\nIl contient des noms de chaînes, des adresses de votre réseau local et des noms de dossiers. Rien ne part tant que vous n'envoyez pas le message.", "A message to %1$s will open in your e-mail app.\n\nAttach this file if it is not already there:\n%2$s\n\nIt contains channel names, addresses on your local network and folder names. Nothing is sent until you send the message.", "Se abrirá un mensaje para %1$s en su aplicación de correo.\n\nAdjunte este archivo si aún no está:\n%2$s\n\nContiene nombres de canales, direcciones de su red local y nombres de carpetas. No se envía nada hasta que usted envíe el mensaje.", "In Ihrem E-Mail-Programm wird eine Nachricht an %1$s geöffnet.\n\nHängen Sie diese Datei an, falls sie noch fehlt:\n%2$s\n\nSie enthält Sendernamen, Adressen Ihres lokalen Netzwerks und Ordnernamen. Es wird nichts gesendet, bevor Sie die Nachricht abschicken.", "Si aprirà un messaggio per %1$s nel programma di posta.\n\nAllegate questo file se non c'è già:\n%2$s\n\nContiene nomi di canali, indirizzi della rete locale e nomi di cartelle. Non parte nulla finché non inviate il messaggio.", "Vai abrir-se uma mensagem para %1$s na sua aplicação de e-mail.\n\nAnexe este ficheiro se ainda não estiver lá:\n%2$s\n\nContém nomes de canais, endereços da sua rede local e nomes de pastas. Nada é enviado até enviar a mensagem."],
"log_send_body": ["Décrivez le problème : heure, chaînes, ce que vous avez vu ou entendu.", "Describe the problem: time, channels, what you saw or heard.", "Describa el problema: hora, canales, lo que vio u oyó.", "Beschreiben Sie das Problem: Uhrzeit, Sender, was Sie gesehen oder gehört haben.", "Descrivete il problema: ora, canali, che cosa avete visto o sentito.", "Descreva o problema: hora, canais, o que viu ou ouviu."],
"ac4_ff_stopped": ["Son AC-4 : ffmpeg s'est arrêté — %s", "AC-4 sound: ffmpeg stopped — %s", "Sonido AC-4: ffmpeg se detuvo — %s", "AC-4-Ton: ffmpeg wurde beendet — %s", "Audio AC-4: ffmpeg si è fermato — %s", "Som AC-4: o ffmpeg parou — %s"],
"ac4_ff_nostart": ["Son AC-4 : ffmpeg n'a pas pu démarrer (%s)", "AC-4 sound: ffmpeg could not start (%s)", "Sonido AC-4: ffmpeg no pudo iniciarse (%s)", "AC-4-Ton: ffmpeg konnte nicht starten (%s)", "Audio AC-4: ffmpeg non è riuscito ad avviarsi (%s)", "Som AC-4: o ffmpeg não conseguiu arrancar (%s)"],
# détection des HDHomeRun (discover.c) : textes de src/lang_table.h (Windows) ; pare-feu Linux
"disc_button": ["Détecter le HDHomeRun", "Detect HDHomeRun", "Detectar el HDHomeRun", "HDHomeRun suchen", "Rileva l'HDHomeRun", "Detetar o HDHomeRun"],
"disc_searching": ["Recherche des HDHomeRun sur le réseau local…", "Looking for HDHomeRun tuners on the local network…", "Buscando HDHomeRun en la red local…", "Suche nach HDHomeRun im lokalen Netzwerk…", "Ricerca degli HDHomeRun sulla rete locale…", "A procurar HDHomeRun na rede local…"],
"disc_found": ["HDHomeRun trouvé : %s (%s)", "HDHomeRun found: %s (%s)", "HDHomeRun encontrado: %s (%s)", "HDHomeRun gefunden: %s (%s)", "HDHomeRun trovato: %s (%s)", "HDHomeRun encontrado: %s (%s)"],
"disc_none_desk": ["Aucun HDHomeRun trouvé sur le réseau local.\n\nVérifiez que le tuner est allumé et branché sur le même réseau que cet ordinateur, et que le pare-feu laisse entrer les réponses UDP venant du port 65001 (ufw : sudo ufw allow proto udp from any port 65001 ; firewalld : sudo firewall-cmd --add-source-port=65001/udp).\nVous pouvez aussi saisir l'adresse http://<IP du tuner>/lineup.m3u.", "No HDHomeRun found on the local network.\n\nCheck that the tuner is on and connected to the same network as this computer, and that the firewall lets in UDP replies coming from port 65001 (ufw: sudo ufw allow proto udp from any port 65001; firewalld: sudo firewall-cmd --add-source-port=65001/udp).\nYou can also enter the address http://<tuner IP>/lineup.m3u.", "No se encontró ningún HDHomeRun en la red local.\n\nCompruebe que el sintonizador está encendido y conectado a la misma red que este ordenador, y que el cortafuegos deja entrar las respuestas UDP del puerto 65001 (ufw: sudo ufw allow proto udp from any port 65001; firewalld: sudo firewall-cmd --add-source-port=65001/udp).\nTambién puede escribir la dirección http://<IP del sintonizador>/lineup.m3u.", "Kein HDHomeRun im lokalen Netzwerk gefunden.\n\nPrüfen Sie, ob der Tuner eingeschaltet und mit demselben Netzwerk wie dieser Computer verbunden ist und ob die Firewall UDP-Antworten von Port 65001 durchlässt (ufw: sudo ufw allow proto udp from any port 65001; firewalld: sudo firewall-cmd --add-source-port=65001/udp).\nSie können auch die Adresse http://<IP des Tuners>/lineup.m3u eingeben.", "Nessun HDHomeRun trovato sulla rete locale.\n\nVerificate che il sintonizzatore sia acceso e collegato alla stessa rete di questo computer, e che il firewall lasci entrare le risposte UDP dalla porta 65001 (ufw: sudo ufw allow proto udp from any port 65001; firewalld: sudo firewall-cmd --add-source-port=65001/udp).\nPotete anche inserire l'indirizzo http://<IP del sintonizzatore>/lineup.m3u.", "Nenhum HDHomeRun encontrado na rede local.\n\nVerifique se o sintonizador está ligado e na mesma rede que este computador, e se a firewall deixa entrar as respostas UDP vindas da porta 65001 (ufw: sudo ufw allow proto udp from any port 65001; firewalld: sudo firewall-cmd --add-source-port=65001/udp).\nTambém pode escrever o endereço http://<IP do sintonizador>/lineup.m3u."],
# filtre par groupe et chaînes IPTV muettes : textes de src/lang_table.h (Windows 3.11)
"all_channels": ["Toutes les chaînes (%d)", "All channels (%d)", "Todos los canales (%d)", "Alle Sender (%d)", "Tutti i canali (%d)", "Todos os canais (%d)"],
"no_group": ["Sans groupe", "No group", "Sin grupo", "Ohne Gruppe", "Senza gruppo", "Sem grupo"],
"show_web": ["Afficher les liens YouTube, Dailymotion et Twitch (souvent illisibles)", "Show YouTube, Dailymotion and Twitch links (often unplayable)", "Mostrar los enlaces de YouTube, Dailymotion y Twitch (a menudo ilegibles)", "YouTube-, Dailymotion- und Twitch-Links anzeigen (oft nicht abspielbar)", "Mostra i link YouTube, Dailymotion e Twitch (spesso illeggibili)", "Mostrar as ligações YouTube, Dailymotion e Twitch (muitas vezes ilegíveis)"],
"iptv_dead": ["Cette chaîne ne répond pas : son flux est peut-être arrêté ou réservé à un autre pays.\nChoisissez une autre chaîne.", "This channel is not responding: its stream may be down or limited to another country.\nChoose another channel.", "Este canal no responde: su emisión puede estar caída o limitada a otro país.\nElija otro canal.", "Dieser Sender antwortet nicht: Sein Stream ist vielleicht abgeschaltet oder auf ein anderes Land beschränkt.\nWählen Sie einen anderen Sender.", "Questo canale non risponde: il suo flusso potrebbe essere spento o riservato a un altro paese.\nScegliete un altro canale.", "Este canal não responde: a sua emissão pode estar parada ou reservada a outro país.\nEscolha outro canal."],
# playlists mémorisées et guide XMLTV : textes de src/lang_table.h (Windows 3.11)
"pl_empty": ["(vide)", "(empty)", "(vacía)", "(leer)", "(vuota)", "(vazia)"],
"pl_playlist": ["Playlist", "Playlist", "Lista", "Playlist", "Playlist", "Lista"],
"pl_name": ["Nom", "Name", "Nombre", "Name", "Nome", "Nome"],
"xmltv_label": ["Guide TV XMLTV de cette playlist (adresse ou fichier .xml, .xml.gz, .zip ; vide = guide du HDHomeRun)", "XMLTV TV guide for this playlist (address or .xml, .xml.gz, .zip file; empty = HDHomeRun guide)", "Guía XMLTV de esta lista (dirección o archivo .xml, .xml.gz, .zip; vacío = guía del HDHomeRun)", "XMLTV-Programm für diese Playlist (Adresse oder Datei .xml, .xml.gz, .zip; leer = HDHomeRun-Programm)", "Guida XMLTV di questa playlist (indirizzo o file .xml, .xml.gz, .zip; vuoto = guida dell'HDHomeRun)", "Guia XMLTV desta lista (endereço ou ficheiro .xml, .xml.gz, .zip; vazio = guia do HDHomeRun)"],
"xmltv_choose": ["Choisir un guide TV XMLTV", "Choose an XMLTV TV guide", "Elegir una guía XMLTV", "XMLTV-Programm auswählen", "Scegli una guida XMLTV", "Escolher um guia XMLTV"],
"guide_need_xmltv": ["Guide TV : indiquez un guide XMLTV pour cette playlist (⚙ Paramètres › Lecture)", "TV guide: enter an XMLTV guide for this playlist (⚙ Settings › Playback)", "Guía de TV: indique una guía XMLTV para esta lista (⚙ Ajustes › Reproducción)", "TV-Programm: XMLTV-Programm für diese Playlist angeben (⚙ Einstellungen › Wiedergabe)", "Guida TV: indicate una guida XMLTV per questa playlist (⚙ Impostazioni › Riproduzione)", "Guia de TV: indique um guia XMLTV para esta lista (⚙ Definições › Reprodução)"],
"xmltv_linked": ["Guide XMLTV : %d chaînes de la liste reliées, jusqu'à %s %d à %s", "XMLTV guide: %d channels of the list matched, until %s %d at %s", "Guía XMLTV: %d canales de la lista enlazados, hasta el %s %d a las %s", "XMLTV-Programm: %d Sender der Liste zugeordnet, bis %s %d um %s", "Guida XMLTV: %d canali della lista collegati, fino a %s %d alle %s", "Guia XMLTV: %d canais da lista ligados, até %s %d às %s"],
"xmltv_toobig": ["guide XMLTV trop gros ou illisible", "XMLTV guide too large or unreadable", "guía XMLTV demasiado grande o ilegible", "XMLTV-Programm zu groß oder unlesbar", "guida XMLTV troppo grande o illeggibile", "guia XMLTV demasiado grande ou ilegível"],
"xmltv_nomem": ["mémoire insuffisante pour le guide XMLTV", "not enough memory for the XMLTV guide", "memoria insuficiente para la guía XMLTV", "nicht genug Speicher für das XMLTV-Programm", "memoria insufficiente per la guida XMLTV", "memória insuficiente para o guia XMLTV"],
"xmltv_damaged": ["guide XMLTV : archive endommagée", "XMLTV guide: damaged archive", "guía XMLTV: archivo dañado", "XMLTV-Programm: Archiv beschädigt", "guida XMLTV: archivio danneggiato", "guia XMLTV: arquivo danificado"],
"xmltv_empty_zip": ["guide XMLTV : archive vide", "XMLTV guide: empty archive", "guía XMLTV: archivo vacío", "XMLTV-Programm: Archiv leer", "guida XMLTV: archivio vuoto", "guia XMLTV: arquivo vazio"],
"xmltv_method": ["guide XMLTV : compression non prise en charge", "XMLTV guide: unsupported compression", "guía XMLTV: compresión no admitida", "XMLTV-Programm: Komprimierung nicht unterstützt", "guida XMLTV: compressione non supportata", "guia XMLTV: compressão não suportada"],
"xmltv_not": ["ce fichier n'est pas un guide XMLTV", "this file is not an XMLTV guide", "este archivo no es una guía XMLTV", "diese Datei ist kein XMLTV-Programm", "questo file non è una guida XMLTV", "este ficheiro não é um guia XMLTV"],
"xmltv_noprog": ["le guide XMLTV ne contient aucun programme pour les prochains jours", "the XMLTV guide has no programmes for the coming days", "la guía XMLTV no contiene programas para los próximos días", "das XMLTV-Programm enthält keine Sendungen für die nächsten Tage", "la guida XMLTV non contiene programmi per i prossimi giorni", "o guia XMLTV não contém programas para os próximos dias"],
# pause et pause en différé : textes de src/lang_table.h (Windows 3.11, timeshift.h)
"paused": ["‖ En pause", "‖ Paused", "‖ En pausa", "‖ Pausiert", "‖ In pausa", "‖ Em pausa"],
"ts_badge_paused": ["En pause  ·  différé −%s", "Paused  ·  delay −%s", "En pausa  ·  diferido −%s", "Pause  ·  zeitversetzt −%s", "In pausa  ·  differita −%s", "Em pausa  ·  diferido −%s"],
"ts_badge_live": ["Différé −%s   ·   Direct ▶", "Delay −%s   ·   Live ▶", "Diferido −%s   ·   Directo ▶", "Zeitversetzt −%s   ·   Live ▶", "Differita −%s   ·   Diretta ▶", "Diferido −%s   ·   Direto ▶"],
"ts_back_live": ["Retour au direct", "Back to live", "Volver al directo", "Zurück zum Live-Bild", "Torna alla diretta", "Voltar ao direto"],
"drm_locked": ["🔒 Chiffrée : lisible seulement sous Android avec licences ATSC 3.0", "🔒 Encrypted: only plays on Android with the ATSC 3.0 licenses", "🔒 Cifrado: solo se ve en Android con las licencias ATSC 3.0", "🔒 Verschlüsselt: nur auf Android mit ATSC-3.0-Lizenzen", "🔒 Cifrato: visibile solo su Android con le licenze ATSC 3.0", "🔒 Encriptado: só se vê em Android com as licenças ATSC 3.0"],
"ts_max": ["Différé maximal (30 min) atteint : la lecture reprend", "Maximum delay (30 min) reached: playback resumes", "Diferido máximo (30 min) alcanzado: la reproducción continúa", "Maximale Verzögerung (30 min) erreicht: Wiedergabe läuft weiter", "Differita massima (30 min) raggiunta: la riproduzione riprende", "Diferido máximo (30 min) atingido: a reprodução continua"],
"ts_option": ["Pause en différé : la pause garde le direct en mémoire (30 min au plus)", "Time-shift pause: pausing keeps the live stream in memory (up to 30 min)", "Pausa en diferido: la pausa guarda el directo en memoria (30 min como máximo)", "Zeitversetzte Pause: Die Pause speichert das Live-Bild (höchstens 30 min)", "Pausa in differita: la pausa tiene in memoria la diretta (30 min al massimo)", "Pausa em diferido: a pausa guarda o direto em memória (30 min no máximo)"],
"ts_help": ["À la reprise, l'émission continue là où vous l'aviez arrêtée. Un compteur indique le retard sur le direct ; touche D ou clic sur le compteur : retour au direct. Mémoire dans un fichier temporaire, effacé au fur et à mesure.", "When you resume, the programme continues where you stopped it. A counter shows how far behind live you are; press D or click the counter to go back to live. Kept in a temporary file, deleted as you watch.", "Al reanudar, el programa continúa donde lo dejó. Un contador indica el retraso respecto al directo; tecla D o clic en el contador: volver al directo. Se guarda en un archivo temporal que se borra sobre la marcha.", "Beim Fortsetzen läuft die Sendung dort weiter, wo Sie angehalten haben. Ein Zähler zeigt den Rückstand zum Live-Bild; Taste D oder Klick auf den Zähler: zurück zum Live-Bild. Gespeichert in einer temporären Datei, die laufend gelöscht wird.", "Alla ripresa, il programma continua da dove l'avevate fermato. Un contatore indica il ritardo sulla diretta; tasto D o clic sul contatore: torna alla diretta. Memoria in un file temporaneo, cancellato man mano.", "Ao retomar, o programa continua onde o parou. Um contador indica o atraso em relação ao direto; tecla D ou clique no contador: voltar ao direto. Guardado num ficheiro temporário, apagado à medida."],
# enregistrements programmés : textes de src/lang_table.h (Windows 3.11, sched.h)
"sched_quit": ["%d enregistrement(s) programmé(s) ne se feront que si HomeRun Player est ouvert à l'heure prévue.\n\nQuitter quand même ? (les programmations sont gardées pour le prochain lancement)", "%d scheduled recording(s) will only happen if HomeRun Player is open at the planned time.\n\nQuit anyway? (the schedules are kept for the next start)", "%d grabación(es) programada(s) solo se harán si HomeRun Player está abierto a la hora prevista.\n\n¿Salir de todos modos? (las programaciones se conservan para el próximo inicio)", "%d geplante Aufnahme(n) erfolgen nur, wenn HomeRun Player zur geplanten Zeit geöffnet ist.\n\nTrotzdem beenden? (die Planungen bleiben für den nächsten Start erhalten)", "%d registrazione/i programmata/e avverrà/anno solo se HomeRun Player è aperto all'ora prevista.\n\nUscire comunque? (le programmazioni vengono conservate per il prossimo avvio)", "%d gravação(ões) agendada(s) só serão feitas se o HomeRun Player estiver aberto à hora prevista.\n\nSair mesmo assim? (os agendamentos são mantidos para o próximo arranque)"],
"sched_badge": ["⏰ Programmé", "⏰ Scheduled", "⏰ Programado", "⏰ Geplant", "⏰ Programmato", "⏰ Agendado"],
"sched_note": ["%d programmé(s) : HomeRun Player doit rester ouvert à l'heure prévue  ·  %s", "%d scheduled: HomeRun Player must stay open at the planned time  ·  %s", "%d programado(s): HomeRun Player debe permanecer abierto a la hora prevista  ·  %s", "%d geplant: HomeRun Player muss zur geplanten Zeit geöffnet bleiben  ·  %s", "%d programmato/i: HomeRun Player deve restare aperto all'ora prevista  ·  %s", "%d agendado(s): o HomeRun Player tem de ficar aberto à hora prevista  ·  %s"],
"sched_cancel_q": ["Annuler l'enregistrement programmé ?\n\n%s — %s\n%s", "Cancel the scheduled recording?\n\n%s — %s\n%s", "¿Cancelar la grabación programada?\n\n%s — %s\n%s", "Geplante Aufnahme abbrechen?\n\n%s — %s\n%s", "Annullare la registrazione programmata?\n\n%s — %s\n%s", "Cancelar a gravação agendada?\n\n%s — %s\n%s"],
"sched_btn": ["●  Programmer  (R)", "●  Schedule  (R)", "●  Programar  (R)", "●  Planen  (R)", "●  Programma  (R)", "●  Agendar  (R)"],
"sched_ended": ["Cette émission est terminée", "This programme has ended", "Este programa ha terminado", "Diese Sendung ist vorbei", "Questo programma è terminato", "Este programa já terminou"],
"sched_cancelled": ["Programmation annulée : %s", "Schedule cancelled: %s", "Programación cancelada: %s", "Planung abgebrochen: %s", "Programmazione annullata: %s", "Agendamento cancelado: %s"],
"sched_done": ["● Programmé : %s — %s (HomeRun Player doit rester ouvert)", "● Scheduled: %s — %s (HomeRun Player must stay open)", "● Programado: %s — %s (HomeRun Player debe permanecer abierto)", "● Geplant: %s — %s (HomeRun Player muss geöffnet bleiben)", "● Programmato: %s — %s (HomeRun Player deve restare aperto)", "● Agendado: %s — %s (o HomeRun Player tem de ficar aberto)"],
"sched_info": ["Enregistrement programmé : %s\n%s, %s\n\nImportant : HomeRun Player doit rester ouvert (il peut être réduit) et l'ordinateur allumé à cette heure-là. Tant qu'une programmation est en attente, la mise en veille automatique est bloquée.", "Recording scheduled: %s\n%s, %s\n\nImportant: HomeRun Player must stay open (it can be minimised) and the computer switched on at that time. While a schedule is pending, automatic sleep is blocked.", "Grabación programada: %s\n%s, %s\n\nImportante: HomeRun Player debe permanecer abierto (puede minimizarse) y el ordenador encendido a esa hora. Mientras haya una programación pendiente, la suspensión automática queda bloqueada.", "Aufnahme geplant: %s\n%s, %s\n\nWichtig: HomeRun Player muss zu dieser Zeit geöffnet sein (minimiert ist möglich) und der Computer eingeschaltet. Solange eine Planung aussteht, wird der automatische Energiesparmodus blockiert.", "Registrazione programmata: %s\n%s, %s\n\nImportante: HomeRun Player deve restare aperto (può essere ridotto a icona) e il computer acceso a quell'ora. Finché c'è una programmazione in attesa, la sospensione automatica è bloccata.", "Gravação agendada: %s\n%s, %s\n\nImportante: o HomeRun Player tem de ficar aberto (pode ser minimizado) e o computador ligado a essa hora. Enquanto houver um agendamento pendente, a suspensão automática fica bloqueada."],
"sched_missed": ["Enregistrement programmé manqué (application fermée ?) : %s — %s", "Scheduled recording missed (application closed?): %s — %s", "Grabación programada perdida (¿aplicación cerrada?): %s — %s", "Geplante Aufnahme verpasst (Anwendung geschlossen?): %s — %s", "Registrazione programmata persa (applicazione chiusa?): %s — %s", "Gravação agendada perdida (aplicação fechada?): %s — %s"],
"sched_nochan": ["Enregistrement programmé impossible, chaîne introuvable : %s", "Scheduled recording impossible, channel not found: %s", "Grabación programada imposible, canal no encontrado: %s", "Geplante Aufnahme nicht möglich, Sender nicht gefunden: %s", "Registrazione programmata impossibile, canale non trovato: %s", "Gravação agendada impossível, canal não encontrado: %s"],
"sched_watch": ["▶  Regarder la chaîne", "▶  Watch the channel", "▶  Ver el canal", "▶  Sender ansehen", "▶  Guarda il canale", "▶  Ver o canal"],
"sched_rec_now": ["●  Enregistrer maintenant (jusqu'à %s)", "●  Record now (until %s)", "●  Grabar ahora (hasta las %s)", "●  Jetzt aufnehmen (bis %s)", "●  Registra ora (fino alle %s)", "●  Gravar agora (até às %s)"],
"sched_menu_cancel": ["✕  Annuler l'enregistrement programmé   (R)", "✕  Cancel the scheduled recording   (R)", "✕  Cancelar la grabación programada   (R)", "✕  Geplante Aufnahme abbrechen   (R)", "✕  Annulla la registrazione programmata   (R)", "✕  Cancelar a gravação agendada   (R)"],
"sched_menu_add": ["●  Programmer l'enregistrement   (R)", "●  Schedule the recording   (R)", "●  Programar la grabación   (R)", "●  Aufnahme planen   (R)", "●  Programma la registrazione   (R)", "●  Agendar a gravação   (R)"],
"sched_menu_note": ["(HomeRun Player doit rester ouvert à l'heure de l'enregistrement)", "(HomeRun Player must stay open at recording time)", "(HomeRun Player debe permanecer abierto a la hora de la grabación)", "(HomeRun Player muss zur Aufnahmezeit geöffnet sein)", "(HomeRun Player deve restare aperto all'ora della registrazione)", "(o HomeRun Player tem de ficar aberto à hora da gravação)"],
"sched_already": ["Cette chaîne est déjà en cours d'enregistrement", "This channel is already being recorded", "Este canal ya se está grabando", "Dieser Sender wird bereits aufgenommen", "Questo canale è già in registrazione", "Este canal já está a ser gravado"],
"sched_inhibit": ["Enregistrement programmé", "Recording scheduled", "Grabación programada", "Aufnahme geplant", "Registrazione programmata", "Gravação agendada"],
"set_timefmt": ["Format de l'heure", "Time format", "Formato de hora", "Zeitformat", "Formato dell'ora", "Formato da hora"],
"keys_title": ["Raccourcis clavier", "Keyboard shortcuts", "Atajos de teclado", "Tastenkürzel", "Scorciatoie da tastiera", "Atalhos de teclado"],
"keys_help": [
 "← → ou Page ↑ ↓ : chaîne précédente / suivante\n0–9 : numéro de chaîne    Retour arrière : chaîne d'avant\n↑ ↓ ou molette : volume    M : muet\nEspace : pause / lecture    D : retour au direct    S : stop\nCtrl+1 … Ctrl+5 : playlist mémorisée 1 à 5\nF11, F ou double-clic : plein écran    Échap : sortir du plein écran\nL : liste des chaînes    H : masquer / afficher l'interface    I : informations\nG : guide TV    E : enregistrements    R : enregistrer\nV : piste audio suivante    U : sous-titres suivants\nX : image dans l'image    J : deux images côte à côte\nW : échanger les images    Tab : son de l'une ou de l'autre\nP ou F2 : paramètres    B : bordure fine    T : taille prédéfinie suivante",
 "← → or Page ↑ ↓: previous / next channel\n0–9: channel number    Backspace: last channel\n↑ ↓ or mouse wheel: volume    M: mute\nSpace: pause / play    D: back to live    S: stop\nCtrl+1 … Ctrl+5: saved playlist 1 to 5\nF11, F or double-click: full screen    Esc: leave full screen\nL: channel list    H: hide / show the interface    I: information\nG: TV guide    E: recordings    R: record\nV: next audio track    U: next subtitles\nX: picture in picture    J: two pictures side by side\nW: swap pictures    Tab: sound from one or the other\nP or F2: settings    B: thin border    T: next preset size",
 "← → o Re Pág / Av Pág: canal anterior / siguiente\n0–9: número de canal    Retroceso: último canal\n↑ ↓ o rueda: volumen    M: silencio\nEspacio: pausa / reproducir    D: volver al directo    S: detener\nCtrl+1 … Ctrl+5: lista guardada 1 a 5\nF11, F o doble clic: pantalla completa    Esc: salir de pantalla completa\nL: lista de canales    H: ocultar / mostrar la interfaz    I: información\nG: guía de TV    E: grabaciones    R: grabar\nV: pista de audio siguiente    U: subtítulos siguientes\nX: imagen en imagen    J: dos imágenes una al lado de otra\nW: intercambiar imágenes    Tab: sonido de una u otra\nP o F2: ajustes    B: borde fino    T: tamaño predefinido siguiente",
 "← → oder Bild ↑ ↓: vorheriger / nächster Sender\n0–9: Sendernummer    Rücktaste: letzter Sender\n↑ ↓ oder Mausrad: Lautstärke    M: stumm\nLeertaste: Pause / Wiedergabe    D: zurück zum Live-Bild    S: Stopp\nStrg+1 … Strg+5: gespeicherte Playlist 1 bis 5\nF11, F oder Doppelklick: Vollbild    Esc: Vollbild verlassen\nL: Senderliste    H: Oberfläche aus- / einblenden    I: Informationen\nG: TV-Programm    E: Aufnahmen    R: aufnehmen\nV: nächste Tonspur    U: nächste Untertitel\nX: Bild im Bild    J: zwei Bilder nebeneinander\nW: Bilder tauschen    Tab: Ton vom einen oder anderen Bild\nP oder F2: Einstellungen    B: schmaler Rahmen    T: nächste vordefinierte Größe",
 "← → o Pag ↑ ↓: canale precedente / successivo\n0–9: numero del canale    Backspace: ultimo canale\n↑ ↓ o rotellina: volume    M: muto\nSpazio: pausa / riproduci    D: torna alla diretta    S: stop\nCtrl+1 … Ctrl+5: playlist salvata da 1 a 5\nF11, F o doppio clic: schermo intero    Esc: esci dallo schermo intero\nL: elenco dei canali    H: nascondi / mostra l'interfaccia    I: informazioni\nG: guida TV    E: registrazioni    R: registra\nV: traccia audio successiva    U: sottotitoli successivi\nX: immagine nell'immagine    J: due immagini affiancate\nW: scambia le immagini    Tab: audio dell'una o dell'altra\nP o F2: impostazioni    B: bordo sottile    T: dimensione predefinita successiva",
 "← → ou Page ↑ ↓: canal anterior / seguinte\n0–9: número do canal    Retrocesso: último canal\n↑ ↓ ou roda do rato: volume    M: sem som\nEspaço: pausa / reproduzir    D: voltar ao direto    S: parar\nCtrl+1 … Ctrl+5: lista guardada 1 a 5\nF11, F ou duplo clique: ecrã inteiro    Esc: sair do ecrã inteiro\nL: lista de canais    H: ocultar / mostrar a interface    I: informações\nG: guia de TV    E: gravações    R: gravar\nV: faixa de áudio seguinte    U: legendas seguintes\nX: imagem na imagem    J: duas imagens lado a lado\nW: trocar as imagens    Tab: som de uma ou de outra\nP ou F2: definições    B: borda fina    T: tamanho predefinido seguinte"],
# ---- manette / télécommande : essai et affectation des touches
"km_act_none": ["non affecté", "not assigned", "sin asignar", "nicht belegt", "non assegnato", "não atribuído"],
"km_act_ok": ["OK : liste des chaînes, valider", "OK: channel list, confirm", "OK: lista de canales, validar", "OK: Senderliste, bestätigen", "OK: elenco canali, conferma", "OK: lista de canais, confirmar"],
"km_act_chup": ["Chaîne suivante", "Next channel", "Canal siguiente", "Nächster Sender", "Canale successivo", "Canal seguinte"],
"km_act_chdown": ["Chaîne précédente", "Previous channel", "Canal anterior", "Voriger Sender", "Canale precedente", "Canal anterior"],
"km_act_volup": ["Volume +", "Volume +", "Volumen +", "Lautstärke +", "Volume +", "Volume +"],
"km_act_voldown": ["Volume −", "Volume −", "Volumen −", "Lautstärke −", "Volume −", "Volume −"],
"km_act_mute": ["Couper le son", "Mute", "Silenciar", "Stummschalten", "Disattiva audio", "Silenciar"],
"km_act_pause": ["Lecture / pause", "Play / pause", "Reproducir / pausa", "Wiedergabe / Pause", "Riproduci / pausa", "Reproduzir / pausa"],
"km_act_stop": ["Arrêter la lecture", "Stop playback", "Detener la reproducción", "Wiedergabe stoppen", "Ferma la riproduzione", "Parar a reprodução"],
"km_act_live": ["Retour au direct", "Back to live", "Volver al directo", "Zurück zu Live", "Torna alla diretta", "Voltar ao direto"],
"km_act_fwd": ["Avance rapide (enregistrement)", "Fast forward (recording)", "Avance rápido (grabación)", "Vorspulen (Aufnahme)", "Avanti veloce (registrazione)", "Avanço rápido (gravação)"],
"km_act_rew": ["Retour rapide (enregistrement)", "Rewind (recording)", "Retroceso rápido (grabación)", "Zurückspulen (Aufnahme)", "Indietro veloce (registrazione)", "Recuo rápido (gravação)"],
"km_act_guide": ["Guide TV", "TV guide", "Guía de TV", "TV-Programm", "Guida TV", "Guia de TV"],
"km_act_recs": ["Enregistrements", "Recordings", "Grabaciones", "Aufnahmen", "Registrazioni", "Gravações"],
"km_act_record": ["Enregistrer / arrêter", "Record / stop", "Grabar / detener", "Aufnehmen / stoppen", "Registra / ferma", "Gravar / parar"],
"km_act_info": ["Infos sur l'émission", "Programme info", "Información del programa", "Infos zur Sendung", "Informazioni sul programma", "Informações do programa"],
"km_act_pip": ["Image dans l'image (PIP)", "Picture in picture (PiP)", "Imagen en imagen (PIP)", "Bild im Bild (PiP)", "Immagine nell'immagine (PIP)", "Imagem na imagem (PIP)"],
"km_act_swap": ["Échanger l'image et le PIP", "Swap picture and PiP", "Intercambiar imagen y PIP", "Bild und PiP tauschen", "Scambia immagine e PIP", "Trocar imagem e PIP"],
"km_act_audio": ["Langue audio", "Audio language", "Idioma del audio", "Audiosprache", "Lingua audio", "Idioma do áudio"],
"km_act_subs": ["Sous-titres", "Subtitles", "Subtítulos", "Untertitel", "Sottotitoli", "Legendas"],
"km_act_full": ["Plein écran", "Full screen", "Pantalla completa", "Vollbild", "Schermo intero", "Ecrã inteiro"],
"km_act_back": ["Retour", "Back", "Atrás", "Zurück", "Indietro", "Voltar"],
"km_act_list": ["Afficher / masquer la liste", "Show / hide the list", "Mostrar / ocultar la lista", "Liste ein-/ausblenden", "Mostra / nascondi l'elenco", "Mostrar / ocultar a lista"],
"km_act_settings": ["Paramètres", "Settings", "Ajustes", "Einstellungen", "Impostazioni", "Definições"],
"km_act_side": ["Deux images côte à côte", "Two pictures side by side", "Dos imágenes una al lado de otra", "Zwei Bilder nebeneinander", "Due immagini affiancate", "Duas imagens lado a lado"],
"km_act_size": ["Taille d'image suivante", "Next picture size", "Tamaño de imagen siguiente", "Nächste Bildgröße", "Dimensione immagine successiva", "Tamanho de imagem seguinte"],
"km_act_last": ["Dernière chaîne regardée", "Last watched channel", "Último canal visto", "Zuletzt gesehener Sender", "Ultimo canale visto", "Último canal visto"],
"km_tab": ["Manette / télécommande", "Gamepad / remote", "Mando / control remoto", "Gamepad / Fernbedienung", "Gamepad / telecomando", "Comando / telecomando"],
"km_help": ["Appuyez sur un bouton de la manette ou une touche de la télécommande : il s'affiche ici, sans agir. Pour changer son rôle, choisissez une action puis « Affecter… ». Dans le guide et les listes, les flèches, OK et Retour gardent leur rôle.", "Press a gamepad button or a remote key: it is shown here and does nothing else. To change what it does, choose an action, then “Assign…”. In the guide and the lists, the arrows, OK and Back keep their role.", "Pulse un botón del mando o una tecla del control remoto: se muestra aquí, sin actuar. Para cambiar su función, elija una acción y luego «Asignar…». En la guía y las listas, las flechas, OK y Atrás conservan su función.", "Drücken Sie eine Gamepad- oder Fernbedienungstaste: Sie wird hier angezeigt, ohne etwas auszulösen. Zum Ändern eine Aktion wählen, dann „Zuweisen…“. Im Programm und in Listen behalten Pfeile, OK und Zurück ihre Funktion.", "Premere un pulsante del gamepad o un tasto del telecomando: appare qui, senza agire. Per cambiarne il ruolo, scegliere un'azione e poi «Assegna…». Nella guida e negli elenchi, frecce, OK e Indietro mantengono il loro ruolo.", "Prima um botão do comando ou uma tecla do telecomando: aparece aqui, sem agir. Para mudar a função, escolha uma ação e depois «Atribuir…». No guia e nas listas, as setas, OK e Voltar mantêm a sua função."],
"km_found": ["Manette détectée : %s", "Gamepad detected: %s", "Mando detectado: %s", "Gamepad erkannt: %s", "Gamepad rilevato: %s", "Comando detetado: %s"],
"km_nopad": ["Aucune manette détectée", "No gamepad detected", "Ningún mando detectado", "Kein Gamepad erkannt", "Nessun gamepad rilevato", "Nenhum comando detetado"],
"km_wait": ["Essai : appuyez sur une touche ou un bouton", "Test: press a key or a button", "Prueba: pulse una tecla o un botón", "Test: Taste oder Knopf drücken", "Prova: premere un tasto o un pulsante", "Teste: prima uma tecla ou um botão"],
"km_got": ["Reçu : %1$s → %2$s", "Received: %1$s → %2$s", "Recibido: %1$s → %2$s", "Empfangen: %1$s → %2$s", "Ricevuto: %1$s → %2$s", "Recebido: %1$s → %2$s"],
"km_digit": ["numéro de chaîne", "channel number", "número de canal", "Sendernummer", "numero del canale", "número do canal"],
"km_press": ["Appuyez sur le bouton ou la touche pour « %s »…", "Press the button or key for “%s”…", "Pulse el botón o la tecla para «%s»…", "Knopf oder Taste für „%s“ drücken…", "Premere il pulsante o il tasto per «%s»…", "Prima o botão ou a tecla para «%s»…"],
"km_before": ["%1$s : « %2$s » (avant : « %3$s »)", "%1$s: “%2$s” (was: “%3$s”)", "%1$s: «%2$s» (antes: «%3$s»)", "%1$s: „%2$s“ (vorher: „%3$s“)", "%1$s: «%2$s» (prima: «%3$s»)", "%1$s: «%2$s» (antes: «%3$s»)"],
"km_digits": ["Les chiffres restent réservés aux numéros de chaîne.", "Digits stay reserved for channel numbers.", "Las cifras quedan reservadas para los números de canal.", "Ziffern bleiben den Sendernummern vorbehalten.", "Le cifre restano riservate ai numeri dei canali.", "Os algarismos ficam reservados aos números de canal."],
"km_timeout": ["Rien reçu : affectation annulée.", "Nothing received: assignment cancelled.", "Nada recibido: asignación cancelada.", "Nichts empfangen: Zuweisung abgebrochen.", "Niente ricevuto: assegnazione annullata.", "Nada recebido: atribuição cancelada."],
"km_assign": ["Affecter…", "Assign…", "Asignar…", "Zuweisen…", "Assegna…", "Atribuir…"],
"km_clear": ["Effacer", "Clear", "Borrar", "Löschen", "Cancella", "Limpar"],
"km_reset": ["Tout rétablir", "Reset all", "Restablecer todo", "Alles zurücksetzen", "Ripristina tutto", "Repor tudo"],
"km_resetq": ["Remettre toutes les touches et tous les boutons d'origine ?", "Restore all the original keys and buttons?", "¿Restaurar todas las teclas y botones originales?", "Alle ursprünglichen Tasten und Knöpfe wiederherstellen?", "Ripristinare tutti i tasti e i pulsanti originali?", "Repor todas as teclas e botões originais?"],
"km_action": ["Action", "Action", "Acción", "Aktion", "Azione", "Ação"],
"km_pad": ["Manette", "Gamepad", "Mando", "Gamepad", "Gamepad", "Comando"],
"km_keys": ["Télécommande / clavier", "Remote / keyboard", "Control remoto / teclado", "Fernbedienung / Tastatur", "Telecomando / tastiera", "Telecomando / teclado"],
"km_btn": ["Bouton %d", "Button %d", "Botón %d", "Knopf %d", "Pulsante %d", "Botão %d"],
"km_key": ["Touche", "Key", "Tecla", "Taste", "Tasto", "Tecla"],
"km_red": ["Rouge", "Red", "Rojo", "Rot", "Rosso", "Vermelho"],
"km_green": ["Vert", "Green", "Verde", "Grün", "Verde", "Verde"],
"km_yellow": ["Jaune", "Yellow", "Amarillo", "Gelb", "Giallo", "Amarelo"],
"km_blue": ["Bleu", "Blue", "Azul", "Blau", "Blu", "Azul"],
}


def cstr(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def main():
    all_s = dict(S)
    for k, v in LINUX.items():
        assert len(v) == 6, k
        all_s[k] = v
    ids = ["/* strings_ids.h — généré par tools/gen_strings.py : modifier la table du script, pas ce fichier. */",
           "#ifndef HR_STRINGS_IDS_H", "#define HR_STRINGS_IDS_H", "", "enum {"]
    ids += [f"    S_{k}," for k in all_s] + ["    S_COUNT", "};", "", "enum {"]
    ids += [f"    P_{k}," for k in PLURALS] + ["    P_COUNT", "};", "", "enum {"]
    ids += [f"    A_{k.removesuffix('_labels')}," for k in ARRAYS] + ["    A_COUNT", "};", "", "#endif"]
    out = ["/* strings_gen.h — généré par tools/gen_strings.py : modifier la table du script, pas ce fichier. */",
           "/* Colonnes : fr, en, es, de, it, pt.  Inclus uniquement par i18n.c. */", ""]
    out.append("static const char *const STRINGS[S_COUNT][6] = {")
    for k, v in all_s.items():
        out.append("    { " + ", ".join(cstr(x) for x in v) + " },   /* " + k + " */")
    out += ["};", ""]
    out.append("static const char *const PLURALS_T[P_COUNT][6][2] = {")
    for k, v in PLURALS.items():
        out.append("    { " + ", ".join("{ " + cstr(a) + ", " + cstr(b) + " }" for a, b in v) + " },")
    out += ["};", ""]
    width = max(len(v[0]) for v in ARRAYS.values()) + 1
    out.append(f"static const char *const ARRAYS_T[A_COUNT][6][{width}] = {{")
    for k, v in ARRAYS.items():
        out.append("    {   /* " + k + " */")
        for row in v:
            assert len(row) == len(v[0]), k
            out.append("        { " + ", ".join(cstr(x) for x in row) + ", NULL },")
        out.append("    },")
    out += ["};", ""]
    out.append(f"static const char *const VALUES_T[A_COUNT][{width}] = {{")
    for k in ARRAYS:
        vals = ARRAY_VALUES[k.replace("_labels", "_values")]
        assert len(vals) == len(ARRAYS[k][0]), k
        out.append("    { " + ", ".join(cstr(x) for x in vals) + ", NULL },   /* " + k + " */")
    out += ["};"]
    d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    for name, lines in (("strings_ids.h", ids), ("strings_gen.h", out)):
        with open(os.path.join(d, name), "w", encoding="utf-8", newline=NL) as f:
            f.write(NL.join(lines) + NL)
    print("ok:", len(all_s), "textes,", len(LANGS), "langues")


if __name__ == "__main__":
    main()
