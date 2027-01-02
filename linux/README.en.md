# HomeRun Player — Linux

🇫🇷 [Version française](README.md) · 🇬🇧 English

Native Linux version (C + GTK 4 + libVLC 3) of the TV player for HDHomeRun tuners.
Works on X11 and Wayland (libVLC's picture is rendered in memory, then shown by GTK).
Features and texts follow the Windows version (`src/`) and the Android version (`android` branch).

## Features

- **Launch animation**: at startup the icon animates for 2 s (antennas, screen switching on, name and version), then
  fades out; playback starts underneath and a click closes it (`src/splash.c`; `HR_NO_SPLASH=1` turns it off).
- **Playback**: playlist `http://<ip>/lineup.m3u` (⚙ Settings, default `http://192.168.1.90/lineup.m3u`;
  a local `.m3u` file is accepted too), channel list with the current programme, zapping
  (◀ ▶, ← →, Page ↑/↓, digits), volume (bar, ↑ ↓, wheel, M = mute), full screen (F11, double-click),
  pause (Space), stop (S: "Playback stopped", Space or double-click to resume), resume of the last
  channel and autoplay at startup (otherwise the first one in the list; "Start playback automatically"
  option), automatic retry if the stream cuts out (growing delay, 12 tries), audio delay in ms (⚙ › Playback).
- **IPTV playlists**: `group-title`, `tvg-id`, `tvg-name`, `tvg-country` attributes; group menu above the list
  (first choice: the group of the user's country), YouTube / Dailymotion / Twitch links hidden unless the option
  is on (right-click the list › "✓"), dead stream reported instead of retrying forever.
- **Channels your way** (⚙ Settings › Channels, like the Windows "Channels" tab): every channel with a checkbox
  (unticked = hidden from the list), ▲ Up / ▼ Down (Alt+↑/↓), Rename (F2), Original name, Show all;
  double-click = watch.  Also by right-clicking the list: Rename…, Hide from list.
  Saved in `~/.config/homerun-player/channels.ini` ([names] [hidden] [order]), key = FNV-1a hash of the
  stream address, like [Noms] [Masquees] [Ordre] on Windows; the guide stays linked by the original name.
- **5 saved playlists** (⚙ › Playback, free name; Ctrl+1…5, AZERTY keyboards too) each with an optional
  **XMLTV guide** (address or file, `.xml`, `.gz` or `.zip`), read again every 6 h; channels are matched to the
  guide by `tvg-id`, then by name (accents and case ignored).
- **Time-shift pause** (option, ⚙ › Playback): during the pause, the stream keeps being copied into temporary
  segments (`~/.cache/homerun-player/timeshift`, 32 MB each); Space resumes where the programme stopped,
  D or the time-shift badge at the top right goes back to live.
- **One tuner to watch and record**: the channel you watch while it records is read from the recording file
  (≈ 0.5 s behind live), and pause keeps the time-shift even without the option; when the recording ends, the
  tuner takes over with no gap (not on the AC-4 relay).
- **Window**: L = show / hide the channel list, H = hide the whole interface, B = thin border
  (window without a title bar), T = next preset picture size ("1080p, 720p, 480p, 240p" by default,
  ⚙ › Interface; also by right-clicking the picture): the window is resized so the picture has exactly that
  size, without going past the screen.  Dragging the bottom-right corner of the picture resizes
  the window in the proportions of the picture shown; with the other corners or the edges of the picture (the pointer turns into arrows over all of them) or of the window, the window takes those
  proportions as soon as the mouse stops (GTK 4 cannot enforce them during the drag).  A window adjusted this way stays so
  when the picture format, the list or the border change.  HUD (I) shown for 3 s on each channel, adjustable duration (0 = never).
  With the thin border, the window edges still work with the mouse, dragging the picture moves the window, and the control
  bar hides (it comes back when the mouse nears the bottom; option in ⚙ › Interface).  Narrow window: the bar's buttons
  turn into icons.  Right-click the picture: aspect ratio and deinterlacing, and every function of the bar when it is hidden.
  **Control bar** to choose (⚙ › Interface): automatic (hidden in full screen, back near the bottom of the picture),
  always visible, or hidden (right-click the picture, thin-border window).  It appears over the picture, which does
  not move.
- **PiP inset**: if left open, it is reopened at startup on its channel; in the list, the **TV** and **PIP** marks show both
  channels, with ♪ on the one you hear.  Each channel also shows how far its current programme has got.
- **HDHomeRun discovery**: ⚙ Settings › "Find HDHomeRun" broadcasts SiliconDust's discovery request (UDP,
  port 65001) to 255.255.255.255 and to each network card's broadcast address, twice, then confirms each answer
  with `http://IP/discover.json`.  One tuner: its `lineup.m3u` becomes the playlist (reloaded); several: pick one in
  a menu; none: message (same network; firewall: let in UDP coming from port 65001, e.g.
  `sudo ufw allow proto udp from any port 65001` or `sudo firewall-cmd --add-source-port=65001/udp`).  At startup,
  if no address was ever typed and the default address does not answer, discovery runs without asking and a single
  tuner is adopted.
- **TV guide** (G): `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php`, `&Start=` pages
  up to ~24 h; time grid (mouse or arrows), channel logos (HDHomeRun guide, or `<icon>` in an XMLTV guide), fixed channel column and hours;
  a cell → details, Watch, Record (programme on air), Schedule.  Refreshed every 3 h.
  Times in the system format, 24 h or 12 h (⚙ › Interface).
- **Scheduled recordings**: right-click (or R) an upcoming programme in the guide › "Schedule recording";
  the cell gets a red frame.  Starts and stops according to two margins set in seconds (⚙, 60 s before by
  default); list and cancellation at the top of the Recordings window (`~/.config/homerun-player/schedules.ini`).
  The app must stay open: automatic sleep is blocked while a schedule is waiting, and closing asks for
  confirmation; a missed programme is reported.
- **Languages** (♫ button, V = next audio, U = subtitles): dubbed, original (qaa), audio description (qad), DVB
  subtitles; the choice is remembered and applied again on other channels.
- **Recording** (R): stream copied to `.ts` "YYYY-MM-DD HHhMM - Channel - Programme.ts", until the end of the
  programme + margin, 30 min…3 h or no limit. List (E): stop, play with position resume, play from the start,
  delete (moved to the Trash), open the folder (by default `~/Videos/HomeRun`).
- **PIP** (X): second channel in an inset; click the inset (or Tab) = inset sound; W = swap the pictures;
  move, close; size 15…50 % of the picture width (⚙ › Interface).
  **With the mouse**: drag the inset and it snaps to the nearest corner; when hovered, the "◀ channel ▾ ▶" bar changes its
  channel without touching the sound (click the name for the list).
- **Side by side** (J, ◫ button): both channels at the same size, orange border on the one that has the sound; J goes back to
  the inset. The choice is kept at startup.
- **About and contact** (bottom of ⚙): version, project page, address for questions and bugs.
- **Tuner** (⚙ › HDHomeRun tuner): name, model, firmware, available update (installed from the tuner's page,
  "Tuner page" button), channel scan (`lineup.post?scan=start`, progress from `lineup_status.json`, stop); the
  playlist is read again at the end.
- **Updates**: banner if the latest GitHub release (`Popov2026/VlcMaster-V2`) is newer and contains a Linux
  package (`.deb`, `.AppImage` or `*linux*.tar.gz`); "✕" = don't report this version again.
- **Encrypted ATSC 3.0 channels** (United States): shown with a padlock 🔒, from `lineup.json`, but not playable here: they
  only play on devices that hold the ATSC 3.0 licences.  The Android version can play them on such a device (experimental).
  Zapping skips them; ⚙ › Channels can hide them.
- **ATSC 3.0 channel sound (AC-4, United States)**: VLC 3 does not decode Dolby AC-4 (picture without sound).
  Why a separate ffmpeg? Decoding Dolby AC-4 requires a paid Dolby licence: if HomeRun Player built in this
  decoder, it could not stay free. The app therefore contains none: AC-4 is decoded by ffmpeg, a separate program
  installed only when you ask for it.
  ⚙ Settings › Playback › "ATSC 3.0 channel sound": the button downloads `ffmpeg-ac4-linux-x86_64.tar.gz`
  (static ffmpeg built from [librempeg](https://github.com/librempeg/librempeg), which contains an AC-4 decoder,
  AGPL v3+ licence) from the `ffmpeg-ac4-3` pre-release, checks its SHA-256 (constant in `src/ac4.c`) and installs
  it in `~/.local/share/homerun-player/ffmpeg-ac4/`.  4 s after a channel starts, if VLC sees the picture but no
  audio track it can decode, the channel is noted (`~/.config/homerun-player/ac4.ini`) then played through a relay:
  ffmpeg reads the tuner stream, copies the picture and converts the sound to AC-3, served to libVLC by a small
  local HTTP server (127.0.0.1).  Without the option or without ffmpeg: "AC-4 sound (ATSC 3.0) cannot be played
  by VLC" message.
  Second picture (inset or side by side): its sound is converted only while you listen to it; it then restarts once.
  ffmpeg stops when zapping and with the app.
  Languages: only one language is converted, the one chosen with ♫ Language (otherwise the first): half the processor work on a channel with two. Choosing another one reopens the channel; recordings keep every language.
  **Recordings**: an AC-4 channel is recorded by ffmpeg with the sound converted to AC-3 (picture copied, original
  AC-4 track not kept); watching it while it records reads that file (a single tuner, a single ffmpeg), and the
  relay takes over when the recording ends.
  If ffmpeg stops, the picture shows the reason instead of just "Stream interrupted": "AC-4 sound: ffmpeg
  stopped — <first ffmpeg error> (code N)", or "AC-4 sound: ffmpeg could not start (<reason>)"; retries go on.
  **Logs** (⚙ Settings › Playback › "AC-4 logs…" opens them), in `$XDG_RUNTIME_DIR` (often `/run/user/1000`,
  otherwise `/tmp`), capped at 4 MB (the old one is kept as `.old`);
    *Send to the developer…* button: puts the end of both logs into `HomeRunPlayer-log.txt` and opens an e-mail to
    contact.popovradio@gmail.com; the file to attach
    is in the Downloads folder, and nothing is sent without you:
  - `HomeRunPlayer-ac4.log`: what the app does, timestamped to the millisecond — header (version, option, ffmpeg
    present or not, path, size), tracks seen by detection, relay (channel, source, generation, local address),
    libVLC connections, ffmpeg command line and pid, delay to first bytes, bytes relayed every 30 s, end of the
    relay (reason, KB, duration, exit code or signal), libVLC events during the relay, download and SHA-256;
  - `HomeRunPlayer-ffmpeg.log`: ffmpeg's output (`-loglevel level+verbose`, statistics every 10 s), appended,
    each start preceded by a `=== date  HomeRun Player version — command line` line.
  - **sound drop-outs** (`HomeRunPlayer-ac4.log`): those the app detects are recorded with their time and likely cause (hole in the stream, network wait, tuner
    reception, ffmpeg errors, processor, sound that arrived too late), with a summary every 30 s.

  To read them: `less "$XDG_RUNTIME_DIR/HomeRunPlayer-ac4.log"`, or errors only:
  `grep -E '\[(error|fatal)\]' "$XDG_RUNTIME_DIR/HomeRunPlayer-ffmpeg.log"`.
- **6 languages** (fr, en, es, de, it, pt), system language by default, ⚙ › Language.

Settings: `~/.config/homerun-player/settings.ini` (playback positions of recordings: `positions.ini`).

## Shortcuts

The same as on Windows (`?` or F1 shows them):

| Key | Action |
|---|---|
| ← / → (or Page Up/Down) | Previous / next channel |
| 0-9 | Go to channel no. (auto confirm or Enter) · Backspace: previous channel |
| ↑ / ↓, wheel on the picture | Volume |
| Space | Pause / play (with time-shift pause: the programme resumes where it stopped) |
| D | Back to live (time-shift pause) |
| S | Stop |
| Ctrl+1 … Ctrl+5 | Saved playlist 1 to 5 |
| M | Mute |
| F, F11, double-click | Full screen · Esc: leave full screen |
| L | Show / hide the channel list |
| H | Hide / show the whole interface |
| P, F2 | Settings |
| I | Show the HUD |
| V · U | Next audio track · next subtitles |
| X · W · Tab | PIP on / off · swap PIP and main picture · give the sound to the other picture |
| J | Two pictures side by side / back to the inset |
| G | TV guide (in the guide: R = schedule / unschedule the selected programme) |
| R · E | Record · Recordings window |
| B | Thin border / normal window |
| T | Next preset size |
| Right-click the picture | Menu (guide, recording, language, PiP, sizes, aspect ratio, sleep timer, settings…); with the bar hidden, it also holds every function of the bar (channels, volume…) |
| Right-click a channel | Watch / record / inset / rename / hide |
| F2 · Alt+↑ / Alt+↓ | In ⚙ Settings › Channels: rename · move the selected channel up / down |

Differences from Windows: no A key (on top) — GTK 4 cannot keep a window above the others (on GNOME:
Alt+Space › "Always on Top"); no MPC-HC / MPC-BE engine and no "Download VLC" button (libVLC comes from the
distribution's packages).

## USB remote and gamepad

A USB remote for PCs acts as a keyboard. **OK** (Enter) opens the channel list, even in full screen: ↑ ↓ choose, OK watches, Esc or
Backspace cancels. Media keys handled: play / pause, stop, next / previous track or channel, record, guide, info, back, colours (red =
record, green = PiP, yellow = language, blue = guide). On X11, keys whose code is above 255 (CH±, OK, guide, info) never reach
applications: Wayland is needed.

Gamepads (Xbox, PlayStation, Nintendo…) are read straight from `/dev/input/event*` (`src/pad.c`), with no library; the system gives the
logged-in user access to them. Only the active window reacts. In a menu or dialog, the D-pad moves the selection, A confirms, B closes.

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

## Building

Debian 13 / Ubuntu 24.04 or newer (GTK ≥ 4.14):

```sh
sudo apt install meson ninja-build gcc pkg-config libgtk-4-dev libvlc-dev libcurl4-openssl-dev vlc-plugin-base
cd linux
meson setup build
meson compile -C build
meson test -C build          # core tests (playlist, guide, JSON, tracks, file names)
./build/homerun-player
```

Fedora: `gtk4-devel vlc-devel libcurl-devel` (VLC from RPM Fusion). Arch: `gtk4 vlc curl meson`.

Packages: `sh packaging/make_dist.sh <version> build dist` → `HomeRunPlayer-<version>-linux-<arch>.tar.gz`
(with `install.sh`, installs into `~/.local` by default) and `HomeRunPlayer-<version>-linux-<arch>.deb`.

Texts are generated by `python3 tools/gen_strings.py` (→ `src/strings_ids.h`, `src/strings_gen.h`);
edit the script's table, not the generated files.

## Installing

```sh
sudo apt install ./HomeRunPlayer-3.7-linux-amd64.deb
```

or, from the archive: `tar xzf HomeRunPlayer-3.7-linux-x86_64.tar.gz && ./HomeRunPlayer-3.7-linux-x86_64/install.sh`
(dependencies: `libgtk-4-1 libvlc5 vlc-plugin-base libcurl4t64`).

## Tests

- `tests/test_core.c` (`meson test`): JSON, M3U playlist, paged guide (fake network), track keys,
  versions, file names. Optionally takes a real `guide.json` and a real `lineup.m3u`.
- `tests/fake_tuner.py`: local fake HDHomeRun (same addresses as `android/tools/fake_tuner.py`, simulated scan
  ~20 s). `--ts file.ts` serves a test stream for each channel; `--real http://192.168.1.90:5004/auto`
  redirects to the real tuner (read only). Playlist: `http://127.0.0.1:8090/lineup.m3u`.
  **Never run a scan on the real tuner for testing.**
- `tests/smoke.sh <binary>`: end-to-end test under Xvfb (fake tuner + test stream generated by ffmpeg):
  playlist loaded, last channel resumed, pictures shown, screenshot.
  Then the AC-4 relay test: channel 3 (picture only, like an ATSC 3.0 channel for VLC) must be noted,
  played through ffmpeg (`FFMPEG_AC4`, otherwise the system one) and its pictures shown.
  Then the fake tuner serves unreadable bytes on that channel (`--bad-ac4`): ffmpeg must fail and the
  picture must show "AC-4 sound: ffmpeg stopped — … Invalid data found when processing input (code N)".
  Finally discovery: with no address typed, the UDP request must reach the fake tuner (`--udp`), whose
  lineup is adopted and loaded.
- `HR_NO_SPLASH=1`: no launch animation (2 s, fade; `src/splash.c`).
- `HR_DEBUG=1 ./build/homerun-player`: diagnostic messages (libVLC events, picture size, AC-4 relay).
  `HR_AC4_DIR=<folder>`: another folder for the AC-4 ffmpeg (testing).

GitHub Actions: `.github/workflows/linux.yml` (ubuntu-24.04) builds, runs the tests and the Xvfb test,
builds the `.tar.gz` and the `.deb`, checks the `.deb` installs and publishes the `HomeRunPlayer-linux` artifact
(+ `smoke-test`: logs and screenshot). When a release is published on GitHub, the same workflow attaches the
`.tar.gz` and the `.deb` to it (it never creates a release itself).

`.github/workflows/ffmpeg-ac4-linux.yml` builds the AC-4 ffmpeg (librempeg at a pinned commit, Alpine container,
fully static binary), checks it has the `ac4` decoder and does the app's conversion (HTTP stream → picture copied +
AC-3 sound on standard output), produces `ffmpeg-ac4-linux-x86_64.tar.gz` (ffmpeg, LICENSE.txt, SOURCE.txt) and its
SHA-256, then tries the app with that ffmpeg (`tests/smoke.sh`).  Manual run with `publish`: the archive is attached
to the `ffmpeg-ac4-3` pre-release.  The published archive must be the one whose fingerprint is in `src/ac4.c`
(`AC4_PKG_SHA`): otherwise the app refuses it; after a new build, update the constant.

## Layout

| File | Role | Windows / Android |
|---|---|---|
| `src/main.c` | main window, playback, zapping, PIP, HUD, keyboard | `vlcmaster.c`, `pip.h` / `MainActivity.kt` |
| `src/video.c` | libVLC picture (vmem RV32) → `GdkMemoryTexture`, aspect ratio | — |
| `src/core.c`, `src/json.c` | playlist, guide, tracks, versions, file names (no GTK) | `guide_data.h` / `Net.kt`, `Guide.kt` |
| `src/net.c` | HTTP (libcurl), background jobs | WinINet / `Net.kt` |
| `src/tracks.c` | audio languages / subtitles | `tracks.h` / `Tracks.kt` |
| `src/guide_ui.c` | guide grid | `guide_ui.h` / `GuideActivity.kt` |
| `src/rec.c` | recording, list, player | `record.h` / `RecordService.kt`… |
| `src/tuner_ui.c` | tuner, firmware, scan | `tuner.h` / `TunerActivity.kt` |
| `src/settings_ui.c`, `src/config.c` | Settings | `SettingsActivity.kt` |
| `src/update.c` | new version banner | `update.h` / `Updater.kt` |
| `src/i18n.c`, `tools/gen_strings.py` | 6 languages | `lang.h`, `lang_table.h` / `gen_strings.py` |
| `src/discover.c` | HDHomeRun discovery (UDP 65001); packet and CRC in `core.c` | `discover.h` / — |
| `src/ac4.c` | AC-4 sound (ATSC 3.0): detection, ffmpeg relay, download | `ac4.h` / — |
| `src/xmltv.c` | XMLTV guide (`.xml`, `.gz`, `.zip`), channel matching (no GTK) | `xmltv.h` / — |
| `src/timeshift.c` | time-shift pause: local server, temporary segments | `timeshift.h` / — |
| `src/sched.c` | scheduled recordings from the guide | `sched.h` / — |
| `src/splash.c` | launch animation | `splash.h` / `SplashView.kt` |

## To do / not checked

- Developed on Windows without WSL: the GTK interface is built and tried only in continuous integration
  (Xvfb, test stream: playlist loaded, last channel resumed, pictures shown). Not yet tried on a real Linux
  desktop or with the real HDHomeRun (the core — playlist, guide — was checked against the tuner's real data).
- No AppImage (GTK 4 + libVLC and its plugins to bundle): `.deb` and `.tar.gz` using the system's packages.
- Hardware decoding: with in-memory rendering, VA-API is only used if libVLC can copy the picture back;
  otherwise software decoding. Turn off "Hardware decoding" if the picture is green or jerky.
- Recordings (scheduled or not) stop if the app is closed (confirmation asked).
- No infrared remote / LIRC. Gamepad and USB remote: tried with a virtual gamepad (uinput), not with a real device.
- Thin border, preset sizes and the window matching the picture depend on the window manager (on Wayland, the app does not choose the position);
  not tried on a real desktop.
- AC-4 sound: relay tried in continuous integration only (simulated channel with no playable sound); no real
  ATSC 3.0 channel could be tried.  AC-4 ffmpeg provided for x86_64 only.
