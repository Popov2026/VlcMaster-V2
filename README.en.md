# HomeRun Player

<img src="res/app.ico" width="64" align="right" alt="">

🇫🇷 [Version française](README.md) · 🇬🇧 English

Project page: https://popov2026.github.io/VlcMaster-V2/ · **[Change log](CHANGELOG.md)**

Native TV player for **HDHomeRun** (or any M3U playlist), written in **C / Win32**, with a TV guide and recording.
Formerly *VLC Master*.
The video is drawn **directly inside the application window** by libVLC:
no need to start an external VLC or turn on its HTTP interface.

📺 HomeRun Player 3 — watch, browse the guide, record

## 💻 Other systems

Since 3.8, every release also contains native versions for **Linux** (GTK + libVLC, `.deb` package and `.tar.gz`
archive, `linux/` folder), **macOS** (Swift/Cocoa + VLCKit, unsigned universal `.dmg`, `macos/` folder) and **Android**
(Kotlin + libVLC, `.apk`, `android/` folder). They are built and attached to the release automatically by GitHub Actions;
the project page has one download button per system.

**Since 3.13, the four versions have the same features** (time-shift pause, IPTV groups, HDHomeRun discovery,
5 playlists and XMLTV guide, time format, scheduled recordings, channel management, ATSC 3.0 sound…), and since 3.18 also the
last watched channel, the PiP inset reopened at startup, the TV / PiP marks in the list, aspect ratio and deinterlacing from the
picture menu, resuming recordings and the shortcut list. Only the
MPC engine and the "Download VLC" button are Windows-only; on Linux, GTK 4 cannot keep the window on top. Details for
each system are in `linux/README.en.md`, `macos/README.en.md` and `android/README.en.md`.

## ✨ Features

- **Launch animation**: at startup the icon animates for 2 s (antennas, screen switching on, name and version), then
  fades out; playback starts underneath and a click closes it. All four versions.
- **Built-in video**: libVLC draws the picture inside the window (Direct3D 11, hardware decoding).
- **Automatic channel list**: read from `lineup.m3u` (tuner names and numbers), can be shown or hidden.
- **IPTV playlists (http or https)**: with a playlist that sorts its channels into groups (`group-title`, for example
  the Free-TV list: 2,190 channels sorted by country), a **menu above the list** picks the group shown
  ("France (25)"…); zapping and channel numbers stay inside that group, and the choice is remembered. On first load,
  the group for the country set in Windows is picked automatically (`tvg-country`), as is that country's guide if the
  playlist offers several. An IPTV channel that does not answer (stream stopped or restricted to another country) is
  reported with a clear message. YouTube, Dailymotion and Twitch links (web pages, which VLC often cannot play) are
  hidden; right-click the list to show them. With an HDHomeRun lineup, nothing changes.
- **5 saved playlists**: the tuner, one or more IPTV lists… Each has a name, its own TV guide and its last channel.
  Switch between them with the **menu above the channel list** (shown as soon as there are two), with
  **Ctrl+1 … Ctrl+5**, or in ⚙ Settings › Source (*Playlist* menu and *Name* field).
- **Instant zapping**: ← →, mouse wheel, typing the channel number; quick presses are grouped.
- **HDHomeRun** (Settings › Source): model, number of tuners, firmware version and **available firmware update**
  (also shown at startup); **Scan channels** button (tuner scan with progress, list reloaded at the end) and a link to the
  tuner's web page.
- **HomeRun Player updates**: at startup (then every 12 h), the app compares its version with the latest GitHub
  release; if a newer one exists, a **banner** appears at the top of the window with **Download** (zip) and **What's new**.
  ✕ hides the banner for that version; can be turned off, and "Check now" is in Settings › Interface.
- **Languages and subtitles** (♫ Language button, or right-click the picture): the channel's audio tracks (French, original
  version, audio description, other languages) and subtitles (including hard of hearing). V = next audio track, U = next
  subtitles. The choice is remembered and applied again on channels that offer the same track (e.g. always the original
  version when there is one).
- **Picture-in-picture (PIP)** (◲ PIP button or X key): a second tuner channel in an inset, in the corner of your choice:
  - **click a picture = sound from that picture** (orange border on the inset when it has the sound; Tab switches);
  - zapping, number entry and the list act on the picture that has the sound; double-click the inset (or W) to swap the two channels;
  - in the list, "TV" (main picture) and "PIP" badges, ♪ on the one with sound; right-click a channel › *Watch in PIP*;
  - **with the mouse**: drag the inset and it snaps to the nearest corner; hover it and a "◀ channel ▾ ▶" bar changes the inset's
    channel without touching the sound (click the name for the list);
  - position (4 corners) and size (15 to 50 % of the width) in Settings › Interface or by right-clicking the inset; restored at startup;
  - uses a second tuner; works with the VLC engine and with MPC-HC / MPC-BE (a second MPC instance in the inset;
    MPC needs about 443 px of width at least, the inset is widened if needed).
  - **two pictures side by side** (◫ Side by side button or J key): both channels at the same size, in the middle of the window;
    J goes back to the inset. The orange border shows the picture that has the sound; Tab, W and X work as with the inset. The
    choice is kept at startup; a window fitted to the picture takes the shape of both pictures.
- **About and contact** (bottom of ⚙ Settings): version, project page, address for questions and bugs.
- **Time-shift pause** (option, ⚙ Settings › Playback): pause keeps live TV in memory; when you resume, the programme
  carries on where you stopped it:
  - a **counter** at the top right of the picture (and in the status bar) shows how far behind live you are:
    "Paused · time-shift −05:12", then "Time-shift −05:12 · Live ▶";
  - **back to live**: D key, click the counter, right-click › *Back to live*, or change channel;
  - time-shift **limited to 30 min**: beyond that, playback resumes on its own;
  - the memory is a temporary file (`%TEMP%\HomeRunPlayer-timeshift`) that only holds what has not been watched yet
    (1 to 4 GB at most for 30 min depending on the channel), deleted as you go and when the app closes;
  - how it works: the app reads the tuner stream continuously and serves it to libVLC through a small local server
    (127.0.0.1); only one tuner is used, as without the option. VLC engine only.
  - **log**: `%TEMP%\HomeRunPlayer-timeshift.log` (connections, pauses, end of the tuner stream); if the time-shift is
    lost, the "DIFFÉRÉ PERDU" (time-shift lost) line gives the reason (back to live requested, channel change, stream cut…).
- **Watch and record with a single tuner**: while the channel you are watching is being recorded, the picture is read
  from the recording file (≈ 0.5 s behind live) instead of opening a second tuner. Starting a recording of the channel
  you are watching switches the picture to the file. Pause then keeps the time-shift, even without the option and with
  MPC-HC / MPC-BE. When the recording ends, the tuner takes over with no gap and no jump back to live.
  AC-4 channels relayed by ffmpeg: only if the recording is converted (see below). All four versions.
- **ATSC 3.0 channel sound** (United States, option, ⚙ Settings › Engine): these channels broadcast their sound in
  Dolby **AC-4**, which VLC cannot decode (picture without sound):
  - **why a separate ffmpeg**: decoding Dolby AC-4 requires a paid Dolby licence; if HomeRun Player built in this
    decoder, it could not stay free. The app therefore contains none: AC-4 is decoded by **ffmpeg**, a separate
    program that is only used if you turn the option on;
  - on Windows, `ffmpeg.exe` (built from [librempeg](https://github.com/librempeg/librempeg), which contains an AC-4 decoder, by the
    `ffmpeg-ac4.yml` workflow; AGPL v3 licence, source in `SOURCE.txt`) **comes in the zip**, in the `ffmpeg-ac4-3\` folder, which must
    stay next to `HomeRunPlayer.exe`: just tick the box. The app downloads no program; if you took the exe alone, the
    **ffmpeg AC-4 download page…** button opens the page in your browser and tells you where to extract the file;
  - a channel where VLC plays no audio track (picture present) is detected after 4 s, remembered, then played through ffmpeg:
    picture copied as it is, sound converted to AC-3, served to libVLC by a small local server;
  - without the option, a message explains how to get the sound; unticking the box goes back to VLC alone;
  - second picture (inset or side by side): its sound is converted only while you listen to it; it then restarts once;
  - no time-shift pause on these channels; log of the last relay:
    `%TEMP%\HomeRunPlayer-ffmpeg.log`. The librempeg AC-4 decoder is not an official Dolby decoder.
  - **logs** (*AC-4 logs…* button): `%TEMP%\HomeRunPlayer-ac4.log` (tracks seen, relay, ffmpeg start, bytes relayed,
    exit code, libVLC events) and `%TEMP%\HomeRunPlayer-ffmpeg.log` (ffmpeg in verbose mode);
    *Send to the developer…* button: puts the end of both logs into `HomeRunPlayer-log.txt` and opens an e-mail to
    contact.popovradio@gmail.com; the file to attach is shown in its folder, and nothing is sent without you;
    if the relay fails, the picture shows the exact ffmpeg error;
    **sound drop-outs**: those the app detects are recorded with their time and likely cause (hole in the stream, network wait, tuner
    reception, ffmpeg errors, processor, sound that arrived too late), with a summary every 30 s.
  - only one language is converted, the one chosen with ♫ Language (otherwise the first): half the processor work on a channel with two. Choosing another one reopens the channel; recordings keep every language;
  - **recordings**: an AC-4 channel is recorded by ffmpeg with the sound **converted to AC-3** (picture copied as it
    is), so VLC can play it back; the original AC-4 track is not kept. Watching the channel while it records reads that
    file (a single tuner, a single ffmpeg); when the recording ends, the relay takes over again.
  - same option on Linux (⚙ Settings › Playback, x86_64) and macOS (Apple and Intel) with their own downloaded ffmpeg;
    on Android, ffmpeg is included in the apk (arm64, armv7, x86_64) and the option is turned on in the settings.
- **Encrypted ATSC 3.0 channels** (United States): shown with a padlock 🔒, from `lineup.json`, but not playable here: they
  only play on devices that hold the ATSC 3.0 licences.  The Android version can play them on such a device (experimental).
  Zapping skips them; ⚙ › Channels can hide them.
- **Choice of playback engine** (⚙ Settings › Playback engine): **VLC** (built-in libVLC, default), **MPC-HC** or **MPC-BE**:
  - MPC is started in remote-control mode (`/slave`) and its picture is embedded in the window, without its bars; its own settings are not changed (video renderer, LAV decoding, madVR… are set in MPC);
  - everything else is the same: list, guide, HUD, recording, playing recordings with seeking, thin border, sizes;
  - volume goes through the Windows mixer (100 % maximum); aspect ratio and deinterlacing are set in MPC;
  - MPC is found automatically (registry, `Program Files`, K-Lite), otherwise point to its executable; changing engine restarts the app;
  - MPC opens network streams more slowly than VLC: count about 10 s per channel change with MPC-BE, against 1 to 2 s with VLC.
- **⚙ Settings button**: compact window with **tabs** (Source, Playback, Interface, Engine, Channels; Ctrl+Tab to move between them), always fitted to the screen, settings **applied immediately**:
  - source: playlist URL or file, hot reload; **Find HDHomeRun** button: looks for tuners on the local network
    (SiliconDust discovery protocol, UDP 65001) and fills in the address on its own (menu if there are several tuners); on first launch, if the default address does not answer, the search runs on its own;
  - playback: network cache, hardware decoding (Auto / D3D11VA / DXVA2 / software), deinterlacing (Yadif, Yadif 2x, Bob…), aspect ratio, audio delay, time-shift pause;
  - interface: always on top, resume last channel, autoplay, side list;
  - channels: rename (F2), hide (checkbox), reorder (▲ ▼ or Alt+↑/↓), original name;
  - engine: VLC folder (otherwise found automatically).
- **Full screen** (F, double-click, Esc to leave); the control bar comes back when the mouse nears the bottom of the screen.
- **XMLTV guide of your choice** (Windows, ⚙ Settings › Source, one per playlist): http(s) address or `.xml`, `.xml.gz` or
  `.zip` file (for example `https://xmltvfr.fr/xmltv/xmltv_tnt.zip` for French DTT). It replaces the SiliconDust guide, and
  also serves IPTV playlists; a playlist that announces its guide (`#EXTM3U url-tvg="…"`) uses it on its own. Channels are
  matched by `tvg-id`, otherwise by name (accents removed, "HD" ignored, names shortened by the tuner understood); the number
  of matched channels is shown next to the *TV guide* box. Programmes from 6 h before to 4 days after now, guide downloaded
  again every 6 h.
- **TV guide** (automatic with an HDHomeRun, about 24 h of programmes):
  - **thumbnails**: in the channel list, a picture illustrates the programme now on air (otherwise the channel logo); a box in the settings hides them;
  - **TV guide** window as a time grid, with the "now" line, the progress of each programme, channel logos (HDHomeRun guide, or `<icon>` in an XMLTV guide) and the details (episode, duration, summary); double-click or Enter to watch; clicking a channel's number or name (left column) starts it;
  - current programme (with progress bar) under each channel in the list and in the status bar;
  - current and next programme in the HUD;
  - source: the SiliconDust guide service (api.hdhomerun.com), queried with your tuner's ID; it can be turned off in Settings.
- **Recording** (**● Record** button or R key):
  - the tuner stream is copied as it is into a `.ts` file (no re-encoding, original quality);
  - by default until the end of the current programme (according to the guide, + adjustable margin), or 30 min / 1 h / 2 h / 3 h / no limit with the button's arrow;
  - you can record one channel and watch another, or record several channels at once (each stream uses a tuner); right-click a channel → *Record*;
  - indicators: red dot in the list, "● REC" in the status bar and the HUD; automatic reconnection if the stream is cut.
- **Scheduled recordings from the TV guide**: right-click a programme › *Schedule recording*, R key
  or the ● Schedule button. The programme is framed in red in the grid and appears at the top of the Recordings window
  (Delete = cancel). Recording starts before the beginning and stops after the end according to two margins set to the
  second (⚙ Settings › Source; 60 s before and 120 s after by default, 30 min at most); a programme already on air is
  recorded at once.
  ⚠ **HomeRun Player must stay open** (it can be minimized) **and the computer switched on** at the scheduled time: nothing
  happens when the app is closed. Automatic sleep is blocked while a schedule is waiting; a missed programme is reported
  at startup, and closing the app asks for confirmation.
- **Recordings window** (▤ button or E key): programme, channel, date, duration, size, status (recording, playing);
  - playback in the main player, even while recording; position bar, pause, −10 s / +30 s (← → in the main window too), *Back to live*;
  - the position is remembered: playback resumes where you left it, even after closing the app (*Play from the start* to begin again);
  - deletion to the Recycle Bin, open the folder;
  - folder: `Videos\HomeRun Player` by default, can be changed in Settings. If Windows protects it (*Controlled folder access*), the app switches by itself to an allowed folder (`Enregistrements\` next to the exe) and says so.
- **HUD** over the picture: channel number and name, status and resolution, time, volume bar (mute, >100 %). It shows when zapping, changing volume, on every action, or with the I key; its duration is set in Settings (0 = off).
- **Window matching the picture's shape**: grab a corner or an edge of the picture with the mouse (the pointer turns into resize arrows as soon as you hover them, even over the inset) to set the window size; it always keeps the proportions of the picture shown, with no black bars. Dragging the window edges does the same. When a channel with another format comes up (4:3 after 16:9…), or when the list is shown or hidden, the window adjusts itself. On Windows, Linux and macOS; a preset size (▣ Size button) goes back to a fixed size.
- **Thin border**: window without a title bar, 2 px edge; move it by dragging the picture and resize it from the edges. The control bar can hide and come back on hover.
- **Control bar**, your choice (Settings › Interface): *automatic* (hidden in full screen, it comes back when the mouse nears the bottom of the picture), *always visible*, or *hidden*: it never appears, all its functions are in the right-click menu of the picture, and the window switches to the thin border. The picture keeps its size and place when the bar appears.
- **Adaptive control bar**: when the window is narrow (small size, thin border), buttons turn into icons instead of disappearing; Size, Record, Settings and zapping always stay reachable.
- **Sleep timer** (☾ button, or right-click on the picture): in 15 to 90 minutes or at the end of the programme, shuts down the computer, puts it to sleep or closes the app, as you choose.
  Off at every launch. One minute before, a message offers 15 more minutes (Enter) or to cancel (Esc). It waits for recordings in progress or scheduled to finish, and never forces
  the shutdown: an unsaved document in another program can hold it back. On Android, playback stops and the app closes.
- **Hidden interface** (H): nothing but the picture; H, L or a right-click brings everything back.
- **▣ Size button**: sets the picture to a preset size (by default 1080p, 720p, 480p, 240p, or `1280x720`…, defined in Settings). A click moves to the next one, the arrow opens the list.
- **On top / Behind button**: keep the window above the others, or not.
- **Automatic reconnection** if the stream is cut.
- **6 languages**: French, English, Spanish, German, Italian, Portuguese (Settings › Interface › Language; Windows' language by default).
- **Time format** (Settings › Interface): Windows' format by default ("8:30 PM" in the United States, "20:30" in France), or 24 h /
  12 h forced; guide dates follow Windows' day / month order.
- **High resolution (DPI)** handled per screen.
- Settings saved in `HomeRunPlayer.ini` (next to the exe, otherwise in `%APPDATA%\HomeRunPlayer`); settings from an old `VlcMaster.ini` are picked up automatically.

## ⌨️ Shortcuts

| Key | Action |
|---|---|
| ← / → (or Page Up/Down) | Previous / next channel (while playing a recording: −10 s / +30 s) |
| R | Record the channel / stop recording |
| E | Recordings window |
| 0-9 | Go to channel no. (auto confirm or Enter) |
| Backspace | Last watched channel |
| Enter | Open the channel list and choose with the arrows |
| ↑ / ↓, wheel on the picture | Volume |
| Space | Pause / play (with time-shift pause: the programme resumes where it stopped) |
| D | Back to live (time-shift pause) |
| Ctrl+1 … Ctrl+5 | Saved playlist 1 to 5 |
| S | Stop |
| M | Mute |
| F, F11, double-click | Full screen |
| Esc | Leave full screen |
| L | Show / hide the channel list |
| H | Hide / show the whole interface |
| P, F2 | Settings (Ctrl+Tab: next tab) |
| I | Show the HUD |
| V · U | Next audio track (dubbed, original, audio description…) · next subtitles |
| X · W · Tab | PIP on / off · swap PIP and main picture · give the sound to the other picture |
| J | Two pictures side by side / back to the inset (opens the PIP if it is closed) |
| G | TV guide (in the guide: arrows, Enter = watch, Home = now, Esc = close) |
| B | Thin border / normal window |
| T | Next preset size |
| A | On top / behind |
| F1 | List of shortcuts |
| Right-click the picture | Menu (guide, recording, language, PiP, sizes, aspect ratio, sleep timer, settings…); with the bar hidden, it also holds every function of the bar (channels, volume…) |
| Right-click a channel | Watch / rename / hide |

## 🎮 USB remote and gamepad

**USB remote**: the ones sold for PCs (2.4 GHz USB dongle, or "Media Center") act as a keyboard, with nothing to install or set up.

- **OK** (Enter) opens the **channel list**, even in full screen: ↑ ↓ choose (← → : 8 channels at a time), OK watches, Back cancels;
  the list closes by itself after 12 s.
- Arrows, digits, CH+ / CH−, play, pause, stop, next / previous track and back work; so do record, guide, info and the colour keys
  if the remote sends them: red = record, green = PiP, yellow = language, blue = guide.
- The volume and mute keys set the Windows volume; ↑ ↓ set the app's own.
- The power key often puts the PC to sleep, which stops a recording: turn it off in the Windows power options.

**Gamepad**: Xbox and compatible (XInput), PlayStation and others. It is recognised as soon as it is plugged in, and only acts while
HomeRun Player is in the foreground.

| Button | Action |
|---|---|
| D-pad or left stick | ← → : previous / next channel · ↑ ↓ : volume |
| A (✕ on PlayStation) | Pause / play; OK in a list or in the guide |
| B (○) | Back: closes the list or window, leaves full screen |
| X (□) | Record / stop; in the guide: schedule the programme |
| Y (△) | Open / close the TV guide |
| LB · RB | Previous / next channel; 8 rows at a time in a list |
| LT · RT | Picture-in-picture · next audio track |
| Start (Menu) | Open the channel list |
| Back (View) | On-screen display: channel, programme |
| Left · right stick (click) | Mute · full screen |

**Choosing what the keys do**: Settings > **Gamepad / remote** tab. Every press is shown there without acting (“Received: X → …”),
to check that the gamepad or remote is recognised. Choose an action, then “Assign…”, and press the key or button you want; “Clear”
removes the keys of the action, “Reset all” restores the original roles. Digits stay reserved for channel numbers, and the arrows,
OK and Back keep their role in lists and in the guide.

## 🚀 Installation

Requirement: **VLC 3.x 64-bit** installed (https://www.videolan.org).
The app finds VLC on its own (registry, `Program Files`, the exe folder or a `vlc\` subfolder).
**No VLC?** The picture shows a **Download VLC (free)** button (official VideoLAN page) and a **Retry** button; once VLC
is installed, just come back to HomeRun Player: it is detected automatically, without restarting.
The same button is in ⚙ Settings › Engine.
With the "zip" version of VLC, just give its folder in ⚙ Settings → *VLC engine*.
The first time a portable VLC starts, the plugin cache (`plugins\plugins.dat`) is created:
later starts are almost instant.

Launch: `HomeRunPlayer.exe` (option: `HomeRunPlayer.exe <playlist or stream>`).

## 🙏 Thanks

- **SiliconDust**, maker of the [HDHomeRun](https://www.silicondust.com/) tuners: open network tuners (HTTP streams,
  channel list as `lineup.m3u`, JSON information, TV guide service) that let any program watch TV.
- **VideoLAN** and the [VLC](https://www.videolan.org/) volunteers for the **libVLC** library (LGPL 2.1+), which decodes and
  shows every picture in HomeRun Player: libVLC on Windows and Linux, VLCKit on macOS, libVLC for Android.
- The **MPC-HC** and **MPC-BE** projects, optional playback engines on Windows.

HDHomeRun is a trademark of SiliconDust USA Inc.; VLC and VideoLAN are trademarks of VideoLAN. HomeRun Player is an
independent project, not affiliated with SiliconDust or VideoLAN.

## 🛠️ Building

MinGW-w64 64-bit (gcc + windres), no VLC SDK needed (libVLC is loaded dynamically):

```bat
build.bat
```

Result: `build\HomeRunPlayer.exe` (standalone, statically linked executable).

The [`windows.yml`](.github/workflows/windows.yml) workflow runs the same build on GitHub.

## ⚖️ Licence, signing and privacy

HomeRun Player is free software under the **[GPL v3](LICENSE)**: you may use, study, modify and redistribute it; a modified
version that you distribute must stay under the same licence, with its source code.
The `ffmpeg` supplied next to it is a separate program, under the AGPL v3.

- [Code signing policy](https://popov2026.github.io/VlcMaster-V2/#code-signing-policy)
- [Privacy](https://popov2026.github.io/VlcMaster-V2/#privacy)

## 📂 Layout

- `src/vlcmaster.c`: application (window, playback, settings, playlist).
- `src/libvlc_dyn.h`: dynamic binding to the libVLC 3.x API.
- `src/guide_data.h` / `src/guide_ui.h`: TV guide (download, small JSON reader, grid window).
- `src/lang.h` / `src/lang_table.h`: interface translation (6 languages).
- `src/mpc.h`: MPC-HC / MPC-BE engines (/slave API, embedding, volume through the Windows mixer).
- `src/record.h`: recording (stream copy threads) and Recordings window.
- `src/splash.h`: launch animation.
- `res/`: icon, manifest (themes, DPI) and version information.
- `legacy/VlcMaster.pyw`: old Python/tkinter remote control (HTTP control of VLC).

By Popov ©2026
