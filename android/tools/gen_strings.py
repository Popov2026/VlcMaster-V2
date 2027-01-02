#!/usr/bin/env python3
"""Génère app/src/main/res/values*/strings.xml (6 langues) à partir de la table ci-dessous.

Ordre des colonnes : fr, en, es, de, it, pt (comme src/lang_table.h de la version Windows,
dont les textes sont repris).  L'anglais va dans values/ (langue par défaut, comme sous
Windows quand la langue du système n'est pas l'une des six).

Usage : python tools/gen_strings.py   (depuis le dossier android/)
"""
import os

LANGS = ["fr", "en", "es", "de", "it", "pt"]

S = {
"set_autoplay": ["Lancer la lecture automatiquement", "Start playback automatically", "Iniciar la reproducción automáticamente", "Wiedergabe automatisch starten", "Avvia la riproduzione automaticamente", "Iniciar a reprodução automaticamente"],
"set_playlist_file": ["Choisir un fichier playlist (M3U)", "Choose a playlist file (M3U)", "Elegir un archivo de lista (M3U)", "Playlist-Datei auswählen (M3U)", "Scegli un file playlist (M3U)", "Escolher um ficheiro de lista (M3U)"],
"set_rec_dir": ["Dossier des enregistrements", "Recordings folder", "Carpeta de grabaciones", "Aufnahmeordner", "Cartella delle registrazioni", "Pasta das gravações"],
"rec_place_app": ["Mémoire interne, dossier de l'appli", "Internal storage, app folder", "Memoria interna, carpeta de la app", "Interner Speicher, App-Ordner", "Memoria interna, cartella dell'app", "Memória interna, pasta da app"],
"rec_place_removable": ["Carte SD ou clé USB", "SD card or USB drive", "Tarjeta SD o memoria USB", "SD-Karte oder USB-Stick", "Scheda SD o chiavetta USB", "Cartão SD ou pen USB"],
"rec_place_movies": ["Dossier Films (gardé si l'appli est désinstallée)", "Movies folder (kept if the app is uninstalled)", "Carpeta Películas (se conserva al desinstalar la app)", "Ordner „Movies“ (bleibt nach der Deinstallation erhalten)", "Cartella Film (resta se l'app viene disinstallata)", "Pasta Filmes (mantida se a app for desinstalada)"],
"rec_place_free": ["%s libres", "%s free", "%s libres", "%s frei", "%s liberi", "%s livres"],
"stopped": ["Lecture arrêtée", "Playback stopped", "Reproducción detenida", "Wiedergabe gestoppt", "Riproduzione fermata", "Reprodução parada"],
"no_last_channel": ["Pas d'autre chaîne regardée avant celle-ci", "No other channel watched before this one", "No se ha visto otro canal antes de este", "Vorher wurde kein anderer Sender gesehen", "Nessun altro canale visto prima di questo", "Nenhum outro canal visto antes deste"],
"more_menu": ["Autres actions", "More actions", "Más acciones", "Weitere Aktionen", "Altre azioni", "Mais ações"],
"keys_title": ["Raccourcis et gestes", "Shortcuts and gestures", "Atajos y gestos", "Tasten und Gesten", "Scorciatoie e gesti", "Atalhos e gestos"],
"keys_help": ["ÉCRAN TACTILE\nToucher : liste et commandes\nGlisser à gauche / à droite : chaîne suivante / précédente\nGlisser verticalement à droite : volume\nAppui long : menu de l'image\n\nTÉLÉCOMMANDE\n↑ ↓, CH+ CH− : changer de chaîne\n← : liste · OK : commandes\n→ : son de l'image principale ou de l'encart\n0–9 : numéro de chaîne · Dernière chaîne : celle d'avant\nPause, Stop, Guide, Enreg.\nRouge : enregistrer · Verte : PIP\nJaune : langues · Bleue : guide\n\nCLAVIER\nRetour arrière : chaîne d'avant · X : stop · D : direct\nH ou F : liste et commandes · I : informations · M : muet\nG : guide · E : enregistrements · R : enregistrer\nL : langues · V : audio · U : sous-titres\nP : image dans l'image\nJ : deux images côte à côte\nS : paramètres · F1 : cette liste", "TOUCH SCREEN\nTap: list and controls\nSwipe left / right: next / previous channel\nSwipe up or down on the right: volume\nLong press: picture menu\n\nREMOTE\n↑ ↓, CH+ CH−: change channel\n←: list · OK: controls\n→: sound of the main picture or the inset\n0–9: channel number · Last channel: the one before\nPause, Stop, Guide, Rec\nRed: record · Green: PiP\nYellow: languages · Blue: guide\n\nKEYBOARD\nBackspace: last channel · X: stop · D: live\nH or F: list and controls · I: information · M: mute\nG: guide · E: recordings · R: record\nL: languages · V: audio · U: subtitles\nP: picture in picture\nJ: two pictures side by side\nS: settings · F1: this list", "PANTALLA TÁCTIL\nTocar: lista y controles\nDeslizar a la izquierda / derecha: canal siguiente / anterior\nDeslizar en vertical a la derecha: volumen\nPulsación larga: menú de la imagen\n\nMANDO\n↑ ↓, CH+ CH−: cambiar de canal\n←: lista · OK: controles\n→: sonido de la imagen principal o del recuadro\n0–9: número de canal · Último canal: el de antes\nPausa, Stop, Guía, Grabar\nRojo: grabar · Verde: PiP\nAmarillo: idiomas · Azul: guía\n\nTECLADO\nRetroceso: canal anterior visto · X: detener · D: directo\nH o F: lista y controles · I: información · M: silencio\nG: guía · E: grabaciones · R: grabar\nL: idiomas · V: audio · U: subtítulos\nP: imagen en imagen\nJ: dos imágenes una al lado de otra\nS: ajustes · F1: esta lista", "TOUCHSCREEN\nTippen: Liste und Bedienleiste\nNach links / rechts wischen: nächster / voriger Sender\nRechts senkrecht wischen: Lautstärke\nLange drücken: Bildmenü\n\nFERNBEDIENUNG\n↑ ↓, CH+ CH−: Sender wechseln\n←: Liste · OK: Bedienleiste\n→: Ton vom Hauptbild oder vom kleinen Bild\n0–9: Sendernummer · Letzter Sender: der vorige\nPause, Stopp, Programm, Aufnahme\nRot: aufnehmen · Grün: PiP\nGelb: Sprachen · Blau: Programm\n\nTASTATUR\nRücktaste: letzter Sender · X: Stopp · D: Live\nH oder F: Liste und Bedienleiste · I: Informationen · M: stumm\nG: Programm · E: Aufnahmen · R: aufnehmen\nL: Sprachen · V: Ton · U: Untertitel\nP: Bild im Bild\nJ: zwei Bilder nebeneinander\nS: Einstellungen · F1: diese Liste", "SCHERMO TATTILE\nTocco: elenco e comandi\nScorri a sinistra / destra: canale successivo / precedente\nScorri in verticale a destra: volume\nPressione lunga: menu dell'immagine\n\nTELECOMANDO\n↑ ↓, CH+ CH−: cambia canale\n←: elenco · OK: comandi\n→: audio dell'immagine principale o del riquadro\n0–9: numero del canale · Ultimo canale: il precedente\nPausa, Stop, Guida, Registra\nRosso: registra · Verde: PiP\nGiallo: lingue · Blu: guida\n\nTASTIERA\nBackspace: ultimo canale visto · X: stop · D: diretta\nH o F: elenco e comandi · I: informazioni · M: muto\nG: guida · E: registrazioni · R: registra\nL: lingue · V: audio · U: sottotitoli\nP: immagine nell'immagine\nJ: due immagini affiancate\nS: impostazioni · F1: questo elenco", "ECRÃ TÁTIL\nTocar: lista e comandos\nDeslizar para a esquerda / direita: canal seguinte / anterior\nDeslizar na vertical à direita: volume\nToque longo: menu da imagem\n\nCOMANDO\n↑ ↓, CH+ CH−: mudar de canal\n←: lista · OK: comandos\n→: som da imagem principal ou da janela\n0–9: número do canal · Último canal: o anterior\nPausa, Stop, Guia, Gravar\nVermelho: gravar · Verde: PiP\nAmarelo: idiomas · Azul: guia\n\nTECLADO\nRetrocesso: último canal visto · X: parar · D: direto\nH ou F: lista e comandos · I: informações · M: sem som\nG: guia · E: gravações · R: gravar\nL: idiomas · V: áudio · U: legendas\nP: imagem na imagem\nJ: duas imagens lado a lado\nS: definições · F1: esta lista"],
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

# ---- lecture, état
"opening": ["Ouverture de « %s »…", "Opening “%s”…", "Abriendo «%s»…", "„%s“ wird geöffnet…", "Apertura di «%s»…", "A abrir «%s»…"],
"loading_playlist": ["Chargement de la playlist…", "Loading the playlist…", "Cargando la lista…", "Playlist wird geladen…", "Caricamento della playlist…", "A carregar a lista…"],
"playlist_empty": ["La playlist ne contient aucune chaîne", "The playlist contains no channels", "La lista no contiene ningún canal", "Die Playlist enthält keine Sender", "La playlist non contiene canali", "A lista não contém canais"],
"playlist_error": ["%s\n\nVérifiez l'adresse de la playlist dans ⚙ Paramètres.", "%s\n\nCheck the playlist address in ⚙ Settings.", "%s\n\nCompruebe la dirección de la lista en ⚙ Ajustes.", "%s\n\nPrüfen Sie die Playlist-Adresse unter ⚙ Einstellungen.", "%s\n\nVerificate l'indirizzo della playlist in ⚙ Impostazioni.", "%s\n\nVerifique o endereço da lista em ⚙ Definições."],
"retrying": ["Flux interrompu — nouvelle tentative (%d)…", "Stream interrupted — retrying (%d)…", "Flujo interrumpido — reintentando (%d)…", "Stream unterbrochen — neuer Versuch (%d)…", "Flusso interrotto — nuovo tentativo (%d)…", "Fluxo interrompido — nova tentativa (%d)…"],
"set_showdrm": ["Montrer les chaînes chiffrées (ATSC 3.0)", "Show encrypted channels (ATSC 3.0)", "Mostrar los canales cifrados (ATSC 3.0)", "Verschlüsselte Sender anzeigen (ATSC 3.0)", "Mostra i canali cifrati (ATSC 3.0)", "Mostrar os canais encriptados (ATSC 3.0)"],
"set_showdrm_sum": ["🔒 Lisibles seulement si le fabricant de l'appareil y a installé les licences ATSC 3.0", "🔒 Playable only if the device maker installed the ATSC 3.0 licenses on it", "🔒 Solo se pueden ver si el fabricante instaló las licencias ATSC 3.0 en el dispositivo", "🔒 Nur abspielbar, wenn der Gerätehersteller die ATSC-3.0-Lizenzen installiert hat", "🔒 Visibili solo se il produttore ha installato le licenze ATSC 3.0 sul dispositivo", "🔒 Só se veem se o fabricante instalou as licenças ATSC 3.0 no aparelho"],
"drm_nolic": ["🔒 « %1$s » est chiffrée, et cet appareil n'a pas la licence ATSC 3.0 demandée (%2$s).\nElle ne peut être installée que par le fabricant.", "🔒 “%1$s” is encrypted, and this device does not have the ATSC 3.0 license it needs (%2$s).\nOnly the device maker can install it.", "🔒 «%1$s» está cifrado y este dispositivo no tiene la licencia ATSC 3.0 necesaria (%2$s).\nSolo el fabricante puede instalarla.", "🔒 „%1$s“ ist verschlüsselt, und diesem Gerät fehlt die nötige ATSC-3.0-Lizenz (%2$s).\nNur der Hersteller kann sie installieren.", "🔒 «%1$s» è cifrato e questo dispositivo non ha la licenza ATSC 3.0 necessaria (%2$s).\nSolo il produttore può installarla.", "🔒 «%1$s» está encriptado e este aparelho não tem a licença ATSC 3.0 necessária (%2$s).\nSó o fabricante a pode instalar."],
"drm_error": ["🔒 Lecture de la chaîne chiffrée « %1$s » impossible (%2$s)", "🔒 Cannot play the encrypted channel “%1$s” (%2$s)", "🔒 No se puede reproducir el canal cifrado «%1$s» (%2$s)", "🔒 Der verschlüsselte Sender „%1$s“ kann nicht wiedergegeben werden (%2$s)", "🔒 Impossibile riprodurre il canale cifrato «%1$s» (%2$s)", "🔒 Não é possível reproduzir o canal encriptado «%1$s» (%2$s)"],
"drm_nosound": ["Son AC-4 : cet appareil n'a pas de décodeur pour les chaînes chiffrées", "AC-4 sound: this device has no decoder for encrypted channels", "Sonido AC-4: este dispositivo no tiene decodificador para los canales cifrados", "AC-4-Ton: Dieses Gerät hat keinen Decoder für verschlüsselte Sender", "Audio AC-4: questo dispositivo non ha un decodificatore per i canali cifrati", "Som AC-4: este aparelho não tem descodificador para os canais encriptados"],
"drm_norec": ["🔒 Une chaîne chiffrée ne peut pas être enregistrée", "🔒 An encrypted channel cannot be recorded", "🔒 Un canal cifrado no se puede grabar", "🔒 Ein verschlüsselter Sender kann nicht aufgenommen werden", "🔒 Un canale cifrato non può essere registrato", "🔒 Um canal encriptado não pode ser gravado"],
"drm_nopip": ["🔒 Pas de seconde image avec une chaîne chiffrée", "🔒 No second picture with an encrypted channel", "🔒 No hay segunda imagen con un canal cifrado", "🔒 Kein zweites Bild mit einem verschlüsselten Sender", "🔒 Nessuna seconda immagine con un canale cifrato", "🔒 Sem segunda imagem com um canal encriptado"],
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
"rec_delete_msg": ["Supprimer « %s » ?\n\nLe fichier sera définitivement effacé.", "Delete “%s”?\n\nThe file will be permanently erased.", "¿Eliminar «%s»?\n\nEl archivo se borrará definitivamente.", "„%s“ löschen?\n\nDie Datei wird endgültig gelöscht.", "Eliminare «%s»?\n\nIl file sarà cancellato definitivamente.", "Eliminar «%s»?\n\nO ficheiro será apagado definitivamente."],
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
"sleep_title": ["Arrêt auto", "Sleep timer", "Apagado auto", "Sleep-Timer", "Spegnimento auto", "Desligar auto"],
"sleep_none": ["Désactivé", "Off", "Desactivado", "Aus", "Disattivato", "Desativado"],
"sleep_in": ["Dans %d minutes", "In %d minutes", "En %d minutos", "In %d Minuten", "Tra %d minuti", "Dentro de %d minutos"],
"sleep_prog": ["À la fin de l'émission", "At the end of the programme", "Al final del programa", "Am Ende der Sendung", "Alla fine del programma", "No fim do programa"],
"sleep_at": ["Arrêt auto à %s", "Sleep timer set for %s", "Apagado auto a las %s", "Sleep-Timer auf %s gestellt", "Spegnimento auto alle %s", "Desligar auto às %s"],
"sleep_cancelled": ["Arrêt auto désactivé", "Sleep timer off", "Apagado auto desactivado", "Sleep-Timer aus", "Spegnimento auto disattivato", "Desligar auto desativado"],
"sleep_warn_close": ["Fermeture de HomeRun Player dans %d s", "HomeRun Player closing in %d s", "HomeRun Player se cerrará en %d s", "HomeRun Player wird in %d s geschlossen", "HomeRun Player si chiuderà tra %d s", "O HomeRun Player fecha em %d s"],
"sleep_btn_more": ["+ 15 minutes", "+ 15 minutes", "+ 15 minutos", "+ 15 Minuten", "+ 15 minuti", "+ 15 minutos"],
"sleep_btn_cancel": ["Annuler", "Cancel", "Cancelar", "Abbrechen", "Annulla", "Cancelar"],
"set_thumbs": ["Miniatures des émissions dans la liste des chaînes", "Programme thumbnails in the channel list", "Miniaturas de los programas en la lista de canales", "Vorschaubilder der Sendungen in der Senderliste", "Miniature dei programmi nell'elenco dei canali", "Miniaturas dos programas na lista de canais"],
"set_guide_help": ["Programme en cours sous chaque chaîne (service guide de SiliconDust)", "Current programme under each channel (SiliconDust guide service)", "Programa actual bajo cada canal (servicio de guía de SiliconDust)", "Aktuelle Sendung unter jedem Sender (Programmdienst von SiliconDust)", "Programma in corso sotto ogni canale (servizio guida di SiliconDust)", "Programa atual sob cada canal (serviço de guia da SiliconDust)"],
"set_rec_pre": ["Marge avant le début de l'émission (s)", "Start recording early by (s)", "Margen antes del inicio del programa (s)", "Vorlauf vor Sendungsbeginn (s)", "Margine prima dell'inizio del programma (s)", "Margem antes do início do programa (s)"],
"set_margin": ["Marge après la fin de l'émission (s)", "Keep recording after the end for (s)", "Margen tras el final del programa (s)", "Nachlauf nach Sendungsende (s)", "Margine dopo la fine del programma (s)", "Margem após o fim do programa (s)"],
"set_lang": ["Langue / Language", "Language", "Idioma", "Sprache", "Lingua", "Idioma"],
"set_timefmt": ["Format de l'heure", "Time format", "Formato de hora", "Zeitformat", "Formato dell'ora", "Formato da hora"],
"set_tuner_help": ["Modèle, firmware, scan des chaînes", "Model, firmware, channel scan", "Modelo, firmware, búsqueda de canales", "Modell, Firmware, Sendersuchlauf", "Modello, firmware, ricerca canali", "Modelo, firmware, procura de canais"],
"set_updchk": ["Signaler les nouvelles versions", "Report new versions", "Avisar de nuevas versiones", "Neue Versionen melden", "Segnala nuove versioni", "Avisar de novas versões"],
"set_updnow": ["Vérifier maintenant", "Check now", "Comprobar ahora", "Jetzt prüfen", "Verifica ora", "Verificar agora"],

# ---- son AC-4 (ATSC 3.0)
"set_ac4": ["Son des chaînes ATSC 3.0 (AC-4, États-Unis) : conversion par ffmpeg", "ATSC 3.0 channel sound (AC-4, United States): conversion by ffmpeg", "Sonido de los canales ATSC 3.0 (AC-4, Estados Unidos): conversión con ffmpeg", "Ton der ATSC-3.0-Sender (AC-4, USA): Umwandlung mit ffmpeg", "Audio dei canali ATSC 3.0 (AC-4, Stati Uniti): conversione con ffmpeg", "Som dos canais ATSC 3.0 (AC-4, Estados Unidos): conversão com ffmpeg"],
"set_ac4_help": ["VLC ne décode pas le son Dolby AC-4 (chaînes muettes). ffmpeg, inclus dans l'appli, le convertit en AC-3 sur les chaînes concernées.", "VLC cannot decode Dolby AC-4 sound (silent channels). ffmpeg, included in the app, converts it to AC-3 on those channels.", "VLC no decodifica el sonido Dolby AC-4 (canales mudos). ffmpeg, incluido en la aplicación, lo convierte a AC-3 en esos canales.", "VLC kann Dolby-AC-4-Ton nicht dekodieren (stumme Sender). Das in der App enthaltene ffmpeg wandelt ihn bei diesen Sendern in AC-3 um.", "VLC non decodifica l'audio Dolby AC-4 (canali muti). ffmpeg, incluso nell'app, lo converte in AC-3 su quei canali.", "O VLC não descodifica o som Dolby AC-4 (canais sem som). O ffmpeg, incluído na aplicação, converte-o em AC-3 nesses canais."],
"set_ac4_nobin": ["ffmpeg n'est pas inclus dans cette version de l'appli (compilation locale) : utilisez l'APK des releases GitHub.", "ffmpeg is not included in this build of the app (local build): use the APK from the GitHub releases.", "ffmpeg no está incluido en esta versión de la aplicación (compilación local): use el APK de las versiones de GitHub.", "ffmpeg ist in diesem Build der App nicht enthalten (lokaler Build): verwenden Sie das APK aus den GitHub-Releases.", "ffmpeg non è incluso in questa versione dell'app (compilazione locale): usate l'APK delle release GitHub.", "O ffmpeg não está incluído nesta versão da aplicação (compilação local): use o APK das versões do GitHub."],
"set_ac4_license": ["ffmpeg : licence et source", "ffmpeg: licence and source", "ffmpeg: licencia y código fuente", "ffmpeg: Lizenz und Quellcode", "ffmpeg: licenza e sorgente", "ffmpeg: licença e código-fonte"],
"set_ac4_license_help": ["librempeg, licence AGPL v3", "librempeg, AGPL v3 licence", "librempeg, licencia AGPL v3", "librempeg, AGPL-v3-Lizenz", "librempeg, licenza AGPL v3", "librempeg, licença AGPL v3"],
"ac4_show_license": ["Licence", "Licence", "Licencia", "Lizenz", "Licenza", "Licença"],
"ac4_converting": ["Son AC-4 : conversion par ffmpeg…", "AC-4 sound: converting with ffmpeg…", "Sonido AC-4: conversión con ffmpeg…", "AC-4-Ton: Umwandlung mit ffmpeg…", "Audio AC-4: conversione con ffmpeg…", "Som AC-4: conversão com ffmpeg…"],
"ac4_unreadable": ["Son AC-4 (ATSC 3.0) illisible par VLC : voir ⚙ Paramètres", "AC-4 sound (ATSC 3.0) cannot be played by VLC: see ⚙ Settings", "Sonido AC-4 (ATSC 3.0) ilegible para VLC: vea ⚙ Ajustes", "AC-4-Ton (ATSC 3.0) kann VLC nicht abspielen: siehe ⚙ Einstellungen", "Audio AC-4 (ATSC 3.0) illeggibile da VLC: vedere ⚙ Impostazioni", "Som AC-4 (ATSC 3.0) ilegível pelo VLC: ver ⚙ Definições"],
"ac4_unreadable_nobin": ["Son AC-4 (ATSC 3.0) illisible par VLC : installez l'APK des releases GitHub (avec ffmpeg)", "AC-4 sound (ATSC 3.0) cannot be played by VLC: install the APK from the GitHub releases (with ffmpeg)", "Sonido AC-4 (ATSC 3.0) ilegible para VLC: instale el APK de las versiones de GitHub (con ffmpeg)", "AC-4-Ton (ATSC 3.0) kann VLC nicht abspielen: installieren Sie das APK aus den GitHub-Releases (mit ffmpeg)", "Audio AC-4 (ATSC 3.0) illeggibile da VLC: installate l'APK delle release GitHub (con ffmpeg)", "Som AC-4 (ATSC 3.0) ilegível pelo VLC: instale o APK das versões do GitHub (com ffmpeg)"],

# ---- détection du HDHomeRun (Discover.kt, ↔ src/discover.h)
"disc_detect": ["Détecter le HDHomeRun", "Detect HDHomeRun", "Detectar el HDHomeRun", "HDHomeRun suchen", "Rileva l'HDHomeRun", "Detetar o HDHomeRun"],
"disc_detect_help": ["Cherche les tuners HDHomeRun du réseau local et règle l'adresse de la playlist", "Looks for HDHomeRun tuners on the local network and sets the playlist address", "Busca los sintonizadores HDHomeRun de la red local y ajusta la dirección de la lista", "Sucht HDHomeRun-Tuner im lokalen Netzwerk und stellt die Playlist-Adresse ein", "Cerca i sintonizzatori HDHomeRun della rete locale e imposta l'indirizzo della playlist", "Procura os sintonizadores HDHomeRun da rede local e define o endereço da lista"],
"disc_searching": ["Recherche des HDHomeRun sur le réseau local…", "Looking for HDHomeRun tuners on the local network…", "Buscando HDHomeRun en la red local…", "Suche nach HDHomeRun im lokalen Netzwerk…", "Ricerca degli HDHomeRun sulla rete locale…", "A procurar HDHomeRun na rede local…"],
"disc_found": ["HDHomeRun trouvé : %1$s (%2$s)", "HDHomeRun found: %1$s (%2$s)", "HDHomeRun encontrado: %1$s (%2$s)", "HDHomeRun gefunden: %1$s (%2$s)", "HDHomeRun trovato: %1$s (%2$s)", "HDHomeRun encontrado: %1$s (%2$s)"],
"disc_choose": ["Plusieurs HDHomeRun trouvés", "Several HDHomeRun tuners found", "Se encontraron varios HDHomeRun", "Mehrere HDHomeRun gefunden", "Trovati diversi HDHomeRun", "Vários HDHomeRun encontrados"],
"disc_none": ["Aucun HDHomeRun trouvé sur le réseau local.\n\nVérifiez que le tuner est allumé et que l'appareil est connecté au même réseau (Wi-Fi ou Ethernet) que lui, puis réessayez ou saisissez l'adresse de la playlist.", "No HDHomeRun found on the local network.\n\nCheck that the tuner is on and that this device is connected to the same network (Wi-Fi or Ethernet), then try again or enter the playlist address.", "No se encontró ningún HDHomeRun en la red local.\n\nCompruebe que el sintonizador está encendido y que este dispositivo está conectado a la misma red (Wi-Fi o Ethernet), y vuelva a intentarlo o introduzca la dirección de la lista.", "Kein HDHomeRun im lokalen Netzwerk gefunden.\n\nPrüfen Sie, ob der Tuner eingeschaltet und dieses Gerät mit demselben Netzwerk (WLAN oder Ethernet) verbunden ist, und versuchen Sie es erneut oder geben Sie die Playlist-Adresse ein.", "Nessun HDHomeRun trovato sulla rete locale.\n\nVerificate che il sintonizzatore sia acceso e che questo dispositivo sia collegato alla stessa rete (Wi-Fi o Ethernet), poi riprovate o inserite l'indirizzo della playlist.", "Nenhum HDHomeRun encontrado na rede local.\n\nVerifique se o sintonizador está ligado e se este dispositivo está na mesma rede (Wi-Fi ou Ethernet), e tente novamente ou introduza o endereço da lista."],

# ---- playlists IPTV (groupes, liens web)
"grp_all": ["Toutes les chaînes (%d)", "All channels (%d)", "Todos los canales (%d)", "Alle Sender (%d)", "Tutti i canali (%d)", "Todos os canais (%d)"],
"grp_none": ["Sans groupe", "No group", "Sin grupo", "Ohne Gruppe", "Senza gruppo", "Sem grupo"],
"set_showweb": ["Afficher les liens YouTube, Dailymotion et Twitch (souvent illisibles)", "Show YouTube, Dailymotion and Twitch links (often unplayable)", "Mostrar los enlaces de YouTube, Dailymotion y Twitch (a menudo ilegibles)", "YouTube-, Dailymotion- und Twitch-Links anzeigen (oft nicht abspielbar)", "Mostra i link YouTube, Dailymotion e Twitch (spesso illeggibili)", "Mostrar as ligações YouTube, Dailymotion e Twitch (muitas vezes ilegíveis)"],
"iptv_dead": ["Cette chaîne ne répond pas : son flux est peut-être arrêté ou réservé à un autre pays.\nChoisissez une autre chaîne.", "This channel is not responding: its stream may be down or limited to another country.\nChoose another channel.", "Este canal no responde: su emisión puede estar caída o limitada a otro país.\nElija otro canal.", "Dieser Sender antwortet nicht: Sein Stream ist vielleicht abgeschaltet oder auf ein anderes Land beschränkt.\nWählen Sie einen anderen Sender.", "Questo canale non risponde: il suo flusso potrebbe essere spento o riservato a un altro paese.\nScegliete un altro canale.", "Este canal não responde: a sua emissão pode estar parada ou reservada a outro país.\nEscolha outro canal."],

# ---- 5 playlists mémorisées, guide XMLTV
"pl_empty": ["(vide)", "(empty)", "(vacía)", "(leer)", "(vuota)", "(vazia)"],
"set_pl": ["Playlist", "Playlist", "Lista", "Playlist", "Playlist", "Lista"],
"set_pl_name": ["Nom", "Name", "Nombre", "Name", "Nome", "Nome"],
"set_pl_epg": ["Guide TV XMLTV de cette playlist", "XMLTV TV guide for this playlist", "Guía XMLTV de esta lista", "XMLTV-Programm für diese Playlist", "Guida XMLTV di questa playlist", "Guia XMLTV desta lista"],
"set_pl_epg_help": ["Adresse d'un fichier .xml, .xml.gz ou .zip. Vide = guide annoncé par la playlist, sinon guide du HDHomeRun.", "Address of an .xml, .xml.gz or .zip file. Empty = guide announced by the playlist, otherwise the HDHomeRun guide.", "Dirección de un archivo .xml, .xml.gz o .zip. Vacío = guía anunciada por la lista, si no guía del HDHomeRun.", "Adresse einer .xml-, .xml.gz- oder .zip-Datei. Leer = von der Playlist angegebenes Programm, sonst HDHomeRun-Programm.", "Indirizzo di un file .xml, .xml.gz o .zip. Vuoto = guida indicata dalla playlist, altrimenti guida dell'HDHomeRun.", "Endereço de um ficheiro .xml, .xml.gz ou .zip. Vazio = guia anunciado pela lista, senão guia do HDHomeRun."],
"set_pl_epg_auto": ["Automatique (guide annoncé par la playlist, sinon HDHomeRun)", "Automatic (guide announced by the playlist, otherwise HDHomeRun)", "Automático (guía anunciada por la lista, si no HDHomeRun)", "Automatisch (von der Playlist angegeben, sonst HDHomeRun)", "Automatico (guida indicata dalla playlist, altrimenti HDHomeRun)", "Automático (guia anunciado pela lista, senão HDHomeRun)"],
"set_pl_epg_file": ["Choisir un guide TV XMLTV", "Choose an XMLTV TV guide", "Elegir una guía XMLTV", "XMLTV-Programm auswählen", "Scegli una guida XMLTV", "Escolher um guia XMLTV"],
"xmltv_linked": ["Guide XMLTV : %d chaînes de la liste reliées", "XMLTV guide: %d channels of the list matched", "Guía XMLTV: %d canales de la lista enlazados", "XMLTV-Programm: %d Sender der Liste zugeordnet", "Guida XMLTV: %d canali della lista collegati", "Guia XMLTV: %d canais da lista ligados"],
"xmltv_err_empty_zip": ["guide XMLTV : archive vide", "XMLTV guide: empty archive", "guía XMLTV: archivo vacío", "XMLTV-Programm: Archiv leer", "guida XMLTV: archivio vuoto", "guia XMLTV: arquivo vazio"],
"xmltv_err_not": ["ce fichier n'est pas un guide XMLTV", "this file is not an XMLTV guide", "este archivo no es una guía XMLTV", "diese Datei ist kein XMLTV-Programm", "questo file non è una guida XMLTV", "este ficheiro não é um guia XMLTV"],
"xmltv_err_none": ["Guide TV indisponible : le guide XMLTV ne contient aucun programme pour les prochains jours", "TV guide unavailable: the XMLTV guide has no programmes for the coming days", "Guía de TV no disponible: la guía XMLTV no contiene programas para los próximos días", "TV-Programm nicht verfügbar: das XMLTV-Programm enthält keine Sendungen für die nächsten Tage", "Guida TV non disponibile: la guida XMLTV non contiene programmi per i prossimi giorni", "Guia de TV indisponível: o guia XMLTV não contém programas para os próximos dias"],

# ---- pause en différé (Timeshift.kt)
"set_timeshift": ["Pause en différé : la pause garde le direct en mémoire (30 min au plus)", "Time-shift pause: pausing keeps the live stream in memory (up to 30 min)", "Pausa en diferido: la pausa guarda el directo en memoria (30 min como máximo)", "Zeitversetzte Pause: Die Pause speichert das Live-Bild (höchstens 30 min)", "Pausa in differita: la pausa tiene in memoria la diretta (30 min al massimo)", "Pausa em diferido: a pausa guarda o direto em memória (30 min no máximo)"],
"set_timeshift_help": ["À la reprise, l'émission continue là où vous l'aviez arrêtée. Un compteur indique le retard sur le direct ; touchez-le (ou touche D) pour revenir au direct. Stockage temporaire dans le cache de l'appli, effacé au fur et à mesure et quand l'appli passe en arrière-plan.", "On resume, the programme continues where you stopped it. A counter shows the delay behind live; tap it (or press D) to go back to live. Temporary storage in the app cache, deleted as it is played and when the app goes to the background.", "Al reanudar, el programa continúa donde lo dejó. Un contador indica el retraso respecto al directo; tóquelo (o tecla D) para volver al directo. Almacenamiento temporal en la caché de la aplicación, borrado sobre la marcha y al pasar a segundo plano.", "Beim Fortsetzen läuft die Sendung dort weiter, wo Sie sie angehalten haben. Ein Zähler zeigt die Verzögerung zum Live-Bild; tippen Sie darauf (oder Taste D), um zum Live-Bild zurückzukehren. Zwischenspeicher im App-Cache, laufend gelöscht und wenn die App in den Hintergrund geht.", "Alla ripresa, il programma continua da dove l'avevate fermato. Un contatore indica il ritardo sulla diretta; toccatelo (o tasto D) per tornare alla diretta. Memoria temporanea nella cache dell'app, cancellata man mano e quando l'app passa in secondo piano.", "Ao retomar, o programa continua onde o parou. Um contador indica o atraso em relação ao direto; toque nele (ou tecla D) para voltar ao direto. Armazenamento temporário na cache da aplicação, apagado à medida e quando a aplicação passa para segundo plano."],
"ts_paused": ["En pause  ·  différé −%s", "Paused  ·  delay −%s", "En pausa  ·  diferido −%s", "Pause  ·  zeitversetzt −%s", "In pausa  ·  differita −%s", "Em pausa  ·  diferido −%s"],
"ts_delay": ["Différé −%s   ·   Direct ▶", "Delay −%s   ·   Live ▶", "Diferido −%s   ·   Directo ▶", "Zeitversetzt −%s   ·   Live ▶", "Differita −%s   ·   Diretta ▶", "Diferido −%s   ·   Direto ▶"],
"ts_live": ["Retour au direct", "Back to live", "Volver al directo", "Zurück zum Live-Bild", "Torna alla diretta", "Voltar ao direto"],
"ts_max": ["Différé maximal (30 min) atteint : la lecture reprend", "Maximum delay (30 min) reached: playback resumes", "Diferido máximo (30 min) alcanzado: la reproducción continúa", "Maximale Verzögerung (30 min) erreicht: Wiedergabe läuft weiter", "Differita massima (30 min) raggiunta: la riproduzione riprende", "Diferido máximo (30 min) atingido: a reprodução continua"],
"guide_unexpected": ["réponse inattendue (%d octets) :", "unexpected response (%d bytes):", "respuesta inesperada (%d bytes):", "unerwartete Antwort (%d Byte):", "risposta inattesa (%d byte):", "resposta inesperada (%d bytes):"],

# ---- enregistrements programmés (Sched.kt)
"sched_add": ["● Programmer l'enregistrement", "● Schedule the recording", "● Programar la grabación", "● Aufnahme planen", "● Programma la registrazione", "● Agendar a gravação"],
"sched_cancel": ["✕ Annuler l'enregistrement programmé", "✕ Cancel the scheduled recording", "✕ Cancelar la grabación programada", "✕ Geplante Aufnahme abbrechen", "✕ Annulla la registrazione programmata", "✕ Cancelar a gravação agendada"],
"sched_cancel_q": ["Annuler l'enregistrement programmé ?\n\n%1$s — %2$s\n%3$s", "Cancel the scheduled recording?\n\n%1$s — %2$s\n%3$s", "¿Cancelar la grabación programada?\n\n%1$s — %2$s\n%3$s", "Geplante Aufnahme abbrechen?\n\n%1$s — %2$s\n%3$s", "Annullare la registrazione programmata?\n\n%1$s — %2$s\n%3$s", "Cancelar a gravação agendada?\n\n%1$s — %2$s\n%3$s"],
"sched_done": ["Enregistrement programmé : %1$s — %2$s, %3$s", "Recording scheduled: %1$s — %2$s, %3$s", "Grabación programada: %1$s — %2$s, %3$s", "Aufnahme geplant: %1$s — %2$s, %3$s", "Registrazione programmata: %1$s — %2$s, %3$s", "Gravação agendada: %1$s — %2$s, %3$s"],
"sched_ended": ["Cette émission est terminée", "This programme has ended", "Este programa ha terminado", "Diese Sendung ist vorbei", "Questo programma è terminato", "Este programa já terminou"],
"sched_missed": ["Enregistrement programmé manqué (appareil éteint ?) : %s", "Scheduled recording missed (device switched off?): %s", "Grabación programada perdida (¿dispositivo apagado?): %s", "Geplante Aufnahme verpasst (Gerät ausgeschaltet?): %s", "Registrazione programmata persa (dispositivo spento?): %s", "Gravação agendada perdida (dispositivo desligado?): %s"],
"sched_line": ["Programmé · %1$s", "Scheduled · %1$s", "Programado · %1$s", "Geplant · %1$s", "Programmato · %1$s", "Agendado · %1$s"],

# ---- chaînes renommées / masquées / réordonnées (ChEdit.kt)
"ch_rename": ["Renommer…", "Rename…", "Cambiar nombre…", "Umbenennen…", "Rinomina…", "Mudar o nome…"],
"ch_hide": ["Masquer de la liste", "Hide from the list", "Ocultar de la lista", "Aus der Liste ausblenden", "Nascondi dall'elenco", "Ocultar da lista"],
"ch_up": ["▲ Monter", "▲ Move up", "▲ Subir", "▲ Nach oben", "▲ Su", "▲ Subir"],
"ch_down": ["▼ Descendre", "▼ Move down", "▼ Bajar", "▼ Nach unten", "▼ Giù", "▼ Descer"],
"ch_orig": ["Nom d'origine : %s", "Original name: %s", "Nombre original: %s", "Originalname: %s", "Nome originale: %s", "Nome original: %s"],
"ch_orig_btn": ["Nom d'origine", "Original name", "Nombre original", "Originalname", "Nome originale", "Nome original"],
"ch_showall": ["Chaînes masquées : tout afficher", "Hidden channels: show all", "Canales ocultos: mostrar todo", "Ausgeblendete Sender: alle anzeigen", "Canali nascosti: mostra tutto", "Canais ocultos: mostrar tudo"],
"ch_hidden_n": ["%d chaîne(s) masquée(s)", "%d hidden channel(s)", "%d canal(es) oculto(s)", "%d ausgeblendete(r) Sender", "%d canale/i nascosto/i", "%d canal(is) oculto(s)"],

# ---- HUD, PIP, synchro audio
"set_audio_delay": ["Synchro audio", "Audio delay", "Retardo de audio", "Audio-Verzögerung", "Ritardo audio", "Atraso do áudio"],
"set_hud": ["Incrustation HUD (durée)", "HUD overlay (duration)", "Superposición HUD (duración)", "HUD-Einblendung (Dauer)", "Sovrimpressione HUD (durata)", "Sobreposição HUD (duração)"],
"set_pip_size": ["Taille du PIP (% de la largeur de l'image)", "PiP size (% of the picture width)", "Tamaño del PiP (% del ancho de la imagen)", "PiP-Größe (% der Bildbreite)", "Dimensione del PiP (% della larghezza dell'immagine)", "Tamanho do PiP (% da largura da imagem)"],
"ac4_ff_stopped": ["Son AC-4 : ffmpeg s'est arrêté — %s", "AC-4 sound: ffmpeg stopped — %s", "Sonido AC-4: ffmpeg se detuvo — %s", "AC-4-Ton: ffmpeg wurde beendet — %s", "Audio AC-4: ffmpeg si è fermato — %s", "Som AC-4: o ffmpeg parou — %s"],
"ac4_ff_nostart": ["Son AC-4 : ffmpeg n'a pas pu démarrer (%s)", "AC-4 sound: ffmpeg could not start (%s)", "Sonido AC-4: ffmpeg no pudo iniciarse (%s)", "AC-4-Ton: ffmpeg konnte nicht starten (%s)", "Audio AC-4: ffmpeg non è riuscito ad avviarsi (%s)", "Som AC-4: o ffmpeg não conseguiu arrancar (%s)"],
"set_ac4_logs": ["Journaux AC-4…", "AC-4 logs…", "Registros AC-4…", "AC-4-Protokolle…", "Log AC-4…", "Registos AC-4…"],
"set_ac4_logs_help": ["Ce que font l'appli et ffmpeg pendant la conversion du son : à afficher ou à envoyer", "What the app and ffmpeg do while converting the sound: view or send", "Lo que hacen la app y ffmpeg al convertir el sonido: ver o enviar", "Was App und ffmpeg bei der Tonumwandlung tun: anzeigen oder senden", "Cosa fanno l'app e ffmpeg durante la conversione dell'audio: visualizzare o inviare", "O que a app e o ffmpeg fazem ao converter o som: ver ou enviar"],
"ac4_no_log": ["Aucun journal AC-4 pour l'instant.", "No AC-4 log yet.", "Todavía no hay registro AC-4.", "Noch kein AC-4-Protokoll.", "Nessun log AC-4 per ora.", "Ainda não há registo AC-4."],
"about_changes": ["Nouveautés", "What's new", "Novedades", "Neuerungen", "Novità", "Novidades"],
"lang_code": ["fr", "en", "en", "en", "en", "en"],
"ac4_share": ["Partager", "Share", "Compartir", "Teilen", "Condividi", "Partilhar"],
"log_send": ["Envoyer au développeur…", "Send to the developer…", "Enviar al desarrollador…", "An den Entwickler senden…", "Invia allo sviluppatore…", "Enviar ao programador…"],
"log_send_body": ["Décrivez le problème : heure, chaînes, ce que vous avez vu ou entendu.", "Describe the problem: time, channels, what you saw or heard.", "Describa el problema: hora, canales, lo que vio u oyó.", "Beschreiben Sie das Problem: Uhrzeit, Sender, was Sie gesehen oder gehört haben.", "Descrivete il problema: ora, canali, che cosa avete visto o sentito.", "Descreva o problema: hora, canais, o que viu ou ouviu."],
"log_send_web": ["Aucune messagerie sur cet appareil. Sur un téléphone ou un PC du même réseau, ouvrez cette adresse :\n\n%1$s\n\nTéléchargez-y le journal, puis envoyez-le à :\n%2$s\n\nGardez cette fenêtre ouverte jusqu'à la fin du téléchargement. Le journal contient des noms de chaînes et des adresses de votre réseau local.", "There is no e-mail app on this device. On a phone or PC on the same network, open this address:\n\n%1$s\n\nDownload the log there, then send it to:\n%2$s\n\nKeep this window open until the download is finished. The log contains channel names and addresses on your local network.", "No hay aplicación de correo en este dispositivo. En un teléfono o PC de la misma red, abra esta dirección:\n\n%1$s\n\nDescargue allí el registro y envíelo a:\n%2$s\n\nMantenga esta ventana abierta hasta que termine la descarga. El registro contiene nombres de canales y direcciones de su red local.", "Auf diesem Gerät gibt es keine E-Mail-App. Öffnen Sie auf einem Telefon oder PC im selben Netzwerk diese Adresse:\n\n%1$s\n\nLaden Sie dort das Protokoll herunter und senden Sie es an:\n%2$s\n\nLassen Sie dieses Fenster bis zum Ende des Downloads offen. Das Protokoll enthält Sendernamen und Adressen Ihres lokalen Netzwerks.", "Nessuna app di posta su questo dispositivo. Su un telefono o PC della stessa rete, aprite questo indirizzo:\n\n%1$s\n\nScaricate il log, poi inviatelo a:\n%2$s\n\nTenete aperta questa finestra fino alla fine del download. Il log contiene nomi di canali e indirizzi della rete locale.", "Não há aplicação de e-mail neste dispositivo. Num telefone ou PC da mesma rede, abra este endereço:\n\n%1$s\n\nTransfira o registo e envie-o para:\n%2$s\n\nMantenha esta janela aberta até ao fim da transferência. O registo contém nomes de canais e endereços da sua rede local."],
"log_send_nonet": ["Aucune messagerie et aucun réseau local sur cet appareil : le journal ne peut pas être envoyé d'ici.", "No e-mail app and no local network on this device: the log cannot be sent from here.", "Sin aplicación de correo ni red local en este dispositivo: no se puede enviar el registro desde aquí.", "Keine E-Mail-App und kein lokales Netzwerk auf diesem Gerät: Das Protokoll kann von hier nicht gesendet werden.", "Nessuna app di posta e nessuna rete locale su questo dispositivo: il log non può essere inviato da qui.", "Sem aplicação de e-mail nem rede local neste dispositivo: não é possível enviar o registo daqui."],
"log_page_1": ["1. Téléchargez le journal", "1. Download the log", "1. Descargue el registro", "1. Protokoll herunterladen", "1. Scaricate il log", "1. Transfira o registo"],
"log_page_2": ["2. Joignez-le à un e-mail pour %s", "2. Attach it to an e-mail to %s", "2. Adjúntelo a un correo para %s", "2. An eine E-Mail an %s anhängen", "2. Allegatelo a un'e-mail per %s", "2. Anexe-o a um e-mail para %s"],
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
"km_help_tv": ["Choisissez une action pour lui donner une touche ou un bouton. « Tester » affiche la touche reçue sans agir, et se ferme après 6 s sans appui. Dans la liste et le guide, les flèches, OK et Retour gardent leur rôle.", "Choose an action to give it a key or a button. “Test” shows the key received without acting, and closes after 6 s without a press. In the list and the guide, the arrows, OK and Back keep their role.", "Elija una acción para darle una tecla o un botón. «Probar» muestra la tecla recibida sin actuar y se cierra tras 6 s sin pulsaciones. En la lista y la guía, las flechas, OK y Atrás conservan su función.", "Wählen Sie eine Aktion, um ihr eine Taste zuzuweisen. „Testen“ zeigt die empfangene Taste, ohne etwas auszulösen, und schließt nach 6 s ohne Druck. In Liste und Programm behalten Pfeile, OK und Zurück ihre Funktion.", "Scegliere un'azione per assegnarle un tasto o un pulsante. «Prova» mostra il tasto ricevuto senza agire e si chiude dopo 6 s senza pressioni. Nell'elenco e nella guida, frecce, OK e Indietro mantengono il loro ruolo.", "Escolha uma ação para lhe dar uma tecla ou um botão. «Testar» mostra a tecla recebida sem agir e fecha após 6 s sem premir. Na lista e no guia, as setas, OK e Voltar mantêm a sua função."],
"km_test_btn": ["Tester", "Test", "Probar", "Testen", "Prova", "Testar"],
"km_sum": ["Essayer les touches et choisir leur rôle", "Test the keys and choose what they do", "Probar las teclas y elegir su función", "Tasten testen und ihre Funktion wählen", "Provare i tasti e sceglierne il ruolo", "Testar as teclas e escolher a sua função"],
"set_ac4_direct": ["Son AC-4 direct : l'envoyer sans conversion à la sortie audio", "Direct AC-4 sound: send it unconverted to the audio output", "Sonido AC-4 directo: enviarlo sin conversión a la salida de audio", "AC-4-Ton direkt: ohne Umwandlung an den Audioausgang senden", "Audio AC-4 diretto: inviarlo senza conversione all'uscita audio", "Som AC-4 direto: enviá-lo sem conversão para a saída de áudio"],
"set_ac4_direct_help": ["Le boîtier ou la télé décode le son : presque pas de charge pour le processeur. Image principale seulement ; réglez le volume avec la télécommande de la télé. Sous-titres et pause en différé indisponibles sur ces chaînes. En cas d'échec, l'appli revient à la conversion.", "The box or the TV decodes the sound: almost no processor load. Main picture only; set the volume with the TV remote. Subtitles and time shift are not available on these channels. If it fails, the app goes back to conversion.", "El dispositivo o el televisor decodifica el sonido: casi sin carga para el procesador. Solo la imagen principal; ajuste el volumen con el mando del televisor. Sin subtítulos ni pausa en diferido en estos canales. Si falla, la app vuelve a la conversión.", "Die Box oder der Fernseher dekodiert den Ton: kaum Prozessorlast. Nur Hauptbild; Lautstärke mit der Fernbedienung des Fernsehers einstellen. Untertitel und Timeshift sind auf diesen Sendern nicht verfügbar. Bei einem Fehler kehrt die App zur Umwandlung zurück.", "Il box o la TV decodifica l'audio: quasi nessun carico per il processore. Solo immagine principale; regolate il volume con il telecomando della TV. Sottotitoli e pausa in differita non disponibili su questi canali. In caso di errore, l'app torna alla conversione.", "A box ou a TV descodifica o som: quase sem carga para o processador. Só a imagem principal; ajuste o volume com o comando da TV. Legendas e pausa em diferido indisponíveis nestes canais. Se falhar, a app volta à conversão."],
"set_ac4_direct_none": ["La sortie audio de cet appareil n'accepte pas l'AC-4 (Android 10 au minimum).", "This device's audio output does not accept AC-4 (Android 10 or later required).", "La salida de audio de este dispositivo no acepta AC-4 (se requiere Android 10 o posterior).", "Der Audioausgang dieses Geräts nimmt kein AC-4 an (mindestens Android 10).", "L'uscita audio di questo dispositivo non accetta l'AC-4 (serve Android 10 o successivo).", "A saída de áudio deste dispositivo não aceita AC-4 (requer Android 10 ou posterior)."],
"ac4_direct": ["Son AC-4 : envoyé directement à la sortie audio", "AC-4 sound: sent directly to the audio output", "Sonido AC-4: enviado directamente a la salida de audio", "AC-4-Ton: direkt an den Audioausgang gesendet", "Audio AC-4: inviato direttamente all'uscita audio", "Som AC-4: enviado diretamente para a saída de áudio"],
"ac4_direct_failed": ["AC-4 direct impossible sur cette chaîne : retour à la conversion", "Direct AC-4 failed on this channel: back to conversion", "AC-4 directo imposible en este canal: vuelta a la conversión", "AC-4 direkt auf diesem Sender nicht möglich: zurück zur Umwandlung", "AC-4 diretto impossibile su questo canale: ritorno alla conversione", "AC-4 direto impossível neste canal: regresso à conversão"],
"set_ac4_hw": ["Son AC-4 : utiliser d'abord le décodeur de l'appareil", "AC-4 sound: use this device's own decoder first", "Sonido AC-4: usar primero el decodificador del dispositivo", "AC-4-Ton: zuerst den Decoder dieses Geräts verwenden", "Audio AC-4: usa prima il decoder del dispositivo", "Som AC-4: usar primeiro o descodificador do dispositivo"],
"set_ac4_hw_found": ["Décodeur trouvé : %s. Pas de conversion ; ffmpeg prend la suite en cas d'échec, s'il est activé.", "Decoder found: %s. No conversion needed; ffmpeg takes over if it fails and is enabled.", "Decodificador encontrado: %s. Sin conversión; si falla, ffmpeg lo sustituye si está activado.", "Decoder gefunden: %s. Keine Umwandlung; bei einem Fehler übernimmt ffmpeg, falls aktiviert.", "Decoder trovato: %s. Nessuna conversione; se non riesce, subentra ffmpeg, se attivo.", "Descodificador encontrado: %s. Sem conversão; se falhar, o ffmpeg assume, se estiver ativado."],
"set_ac4_hw_none": ["Cet appareil ne propose aucun décodeur AC-4 aux applications : la conversion par ffmpeg reste nécessaire.", "This device offers no AC-4 decoder to apps: conversion by ffmpeg is still needed.", "Este dispositivo no ofrece ningún decodificador AC-4 a las aplicaciones: sigue siendo necesaria la conversión con ffmpeg.", "Dieses Gerät stellt Apps keinen AC-4-Decoder bereit: Die Umwandlung mit ffmpeg ist weiterhin nötig.", "Questo dispositivo non offre alle app alcun decoder AC-4: la conversione con ffmpeg resta necessaria.", "Este dispositivo não oferece nenhum descodificador AC-4 às aplicações: a conversão com ffmpeg continua a ser necessária."],
"ac4_device": ["Son AC-4 : décodeur de l'appareil", "AC-4 sound: using this device's decoder", "Sonido AC-4: decodificador del dispositivo", "AC-4-Ton: Decoder dieses Geräts", "Audio AC-4: decoder del dispositivo", "Som AC-4: descodificador do dispositivo"],
"set_pip_dec": ["Décodage de l'image du PIP", "PiP picture decoding", "Decodificación de la imagen del PiP", "Dekodierung des PiP-Bildes", "Decodifica dell'immagine del PiP", "Descodificação da imagem do PiP"],
"about_title": ["À propos et contact", "About and contact", "Acerca de y contacto", "Info und Kontakt", "Informazioni e contatti", "Acerca de e contacto"],
"about_sum": ["Version, page du projet, questions et bugs", "Version, project page, questions and bugs", "Versión, página del proyecto, preguntas y errores", "Version, Projektseite, Fragen und Fehler", "Versione, pagina del progetto, domande e bug", "Versão, página do projeto, perguntas e erros"],
"about_contact": ["Contact", "Contact", "Contacto", "Kontakt", "Contatti", "Contacto"],
"about_text": ["Lecteur TV gratuit et indépendant pour les tuners HDHomeRun.\n\nQuestions, bugs et demandes :\n%1$s\n\nPage du projet :\n%2$s", "Free, independent TV player for HDHomeRun tuners.\n\nQuestions, bugs and requests:\n%1$s\n\nProject page:\n%2$s", "Reproductor de TV gratuito e independiente para sintonizadores HDHomeRun.\n\nPreguntas, errores y peticiones:\n%1$s\n\nPágina del proyecto:\n%2$s", "Kostenloser, unabhängiger TV-Player für HDHomeRun-Tuner.\n\nFragen, Fehler und Wünsche:\n%1$s\n\nProjektseite:\n%2$s", "Lettore TV gratuito e indipendente per i sintonizzatori HDHomeRun.\n\nDomande, bug e richieste:\n%1$s\n\nPagina del progetto:\n%2$s", "Leitor de TV gratuito e independente para sintonizadores HDHomeRun.\n\nPerguntas, erros e pedidos:\n%1$s\n\nPágina do projeto:\n%2$s"],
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
"lang_labels": [
    [d, "Français", "English", "Español", "Deutsch", "Italiano", "Português"] for d in
    ["Langue du système", "System language", "Idioma del sistema", "Systemsprache", "Lingua di sistema", "Idioma do sistema"]],
"hud_labels": [[n, "3 s", "5 s", "8 s", "10 s"] for n in ['aucune (touche I seulement)', 'none (I key only)', 'ninguna (solo tecla I)', 'keine (nur Taste I)', 'nessuna (solo tasto I)', 'nenhuma (só tecla I)']],
"pip_labels": [["15 %", "20 %", "25 %", "32 %", "40 %", "50 %"]] * 6,
"pip_dec_labels": [
    ["Automatique", "Matériel", "Logiciel (si l'image est verte ou saccadée)"],
    ["Automatic", "Hardware", "Software (if the picture is green or choppy)"],
    ["Automática", "Hardware", "Software (si la imagen sale verde o a saltos)"],
    ["Automatisch", "Hardware", "Software (bei grünem oder ruckelndem Bild)"],
    ["Automatica", "Hardware", "Software (se l'immagine è verde o a scatti)"],
    ["Automática", "Hardware", "Software (se a imagem ficar verde ou aos saltos)"]],
"audio_delay_labels": [["−500 ms", "−250 ms", "−100 ms", "0", "+100 ms", "+250 ms", "+500 ms"]] * 6,
"timefmt_labels": [
    ["Celui du système (automatique)", "24 heures (20:30)", "12 heures (8:30 PM)"],
    ["System setting (automatic)", "24-hour (20:30)", "12-hour (8:30 PM)"],
    ["El del sistema (automático)", "24 horas (20:30)", "12 horas (8:30 PM)"],
    ["Wie im System (automatisch)", "24 Stunden (20:30)", "12 Stunden (8:30 PM)"],
    ["Quello di sistema (automatico)", "24 ore (20:30)", "12 ore (8:30 PM)"],
    ["O do sistema (automático)", "24 horas (20:30)", "12 horas (8:30 PM)"]],
}
ARRAY_VALUES = {
"timefmt_values": ["0", "1", "2"],
"hud_values": ["0", "3", "5", "8", "10"],
"pip_values": ["15", "20", "25", "32", "40", "50"],
"pip_dec_values": ["auto", "hw", "sw"],
"audio_delay_values": ["-500", "-250", "-100", "0", "100", "250", "500"],
"cache_values": ["300", "1000", "2000", "3000", "5000"],
"deint_values": ["off", "yadif", "yadif2x", "bob", "linear", "blend"],
"aspect_values": ["", "16:9", "4:3", "16:10", "21:9", "235:100"],
"lang_values": ["", "fr", "en", "es", "de", "it", "pt"],
}


def esc(s: str) -> str:
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("\\", "\\\\").replace("'", "\\'").replace('"', '\\"').replace("\n", "\\n")
    if s[:1] in ("@", "?"):
        s = "\\" + s
    return s


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "src", "main", "res")
    for li, lang in enumerate(LANGS):
        d = os.path.join(root, "values" if lang == "en" else "values-" + lang)
        os.makedirs(d, exist_ok=True)
        out = ['<?xml version="1.0" encoding="utf-8"?>',
               "<!-- Généré par tools/gen_strings.py : modifier la table du script, pas ce fichier. -->",
               '<resources xmlns:tools="http://schemas.android.com/tools">']
        for k, v in S.items():
            extra = ' formatted="false"' if "%%" in v[li] and "%d" not in v[li] and "%s" not in v[li] else ""
            tl = ""
            out.append(f'    <string name="{k}"{extra}{tl}>{esc(v[li])}</string>')
        for k, v in PLURALS.items():
            one, other = v[li]
            out.append(f'    <plurals name="{k}">')
            out.append(f'        <item quantity="one">{esc(one)}</item>')
            out.append(f'        <item quantity="other">{esc(other)}</item>')
            out.append("    </plurals>")
        for k, v in ARRAYS.items():
            out.append(f'    <string-array name="{k}">')
            out += [f"        <item>{esc(x)}</item>" for x in v[li]]
            out.append("    </string-array>")
        if lang == "en":
            for k, v in ARRAY_VALUES.items():
                out.append(f'    <string-array name="{k}" translatable="false">')
                out += [f"        <item>{esc(x)}</item>" for x in v]
                out.append("    </string-array>")
        out.append("</resources>")
        with open(os.path.join(d, "strings.xml"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(out) + "\n")
    print("ok:", len(S), "textes,", len(LANGS), "langues")


if __name__ == "__main__":
    main()
