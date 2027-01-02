# HomeRun Player — macOS

🇫🇷 [Version française](README.md) · 🇬🇧 English

Native macOS version (Swift + AppKit + VLCKit 3.7) of the TV player for HDHomeRun tuners.
macOS 11 Big Sur or newer, Apple Silicon and Intel Macs (universal app arm64 + x86_64).

## Features

- **Launch animation**: at startup the icon animates for 2 s (antennas, screen switching on, name and version), then
  fades out; playback starts underneath and a click closes it (`Sources/App/SplashView.swift`).
- **HDHomeRun discovery**: "Find HDHomeRun" button (⚙ Settings, under the playlist address).
  SiliconDust protocol: UDP packet on port 65001 (type 0x0002, all devices, CRC32) sent twice to
  255.255.255.255 and to each interface's broadcast address; each answer (type 0x0003, CRC checked) is
  confirmed with `http://IP/discover.json`. One tuner: adopted (playlist `http://IP/lineup.m3u` reloaded, message
  "HDHomeRun found: name (IP)"); several: choice menu; none: message (same network, and *Local Network*
  permission in System Settings › Privacy & Security, macOS 15 and newer). At startup, if no address was typed
  and the default address does not answer, discovery runs without asking and a single tuner is adopted.
- **Playback**: playlist `http://<ip>/lineup.m3u` (⚙ Settings, default `http://192.168.1.90/lineup.m3u`),
  channel list with the current programme, zapping (◀ ▶, ↑ ↓, Page Up/Down, number on the keyboard),
  volume (bar, ← →, + −, M = mute), full screen (F, double-click, Esc to leave; the bar comes back when the
  mouse moves), resume of the last channel, autoplay at startup (⚙ › Interface option: otherwise the channel is
  only selected), audio delay (⚙ › Playback, in ms, −10000 to 10000), automatic retry if the stream cuts out
  (5 tries, then the message "all tuners may be busy").
  Under each channel in the list, a thin bar shows the progress of the current programme.
- **Window**: ▲ On top / ▽ Behind (button, A key, TV menu or ⚙ › Interface); **thin border**
  (B, TV menu, right-click the picture or ⚙): window without a title bar, 2-point edge, moved by dragging the
  picture, the control bar hides and comes back when the mouse nears the bottom (option in ⚙ › Interface); **▣ Size** (button or Z = next size, ⌥-click or right-click the picture = list): the picture takes exactly
  a preset size, in screen pixels (`1080p, 720p, 480p, 240p` by default, or `1280x720`…, ⚙ › Interface), within
  the screen's limit (message "limited by the screen").
  **Control bar** to choose (⚙ › Interface): automatic (hidden in full screen, back near the bottom of the picture),
  always visible, or hidden (right-click the picture, thin-border window). It appears over the picture, which does
  not move, and only when the mouse is over the window.
  Dragging a **corner or an edge of the picture** (the pointer turns into arrows), or a window edge, sets its size while keeping the proportions of the picture shown;
  a window adjusted this way stays so when the picture format, the list or the border change. Narrow window: the bar's
  buttons turn into icons. **H** hides the list and the bar (H or C brings them back).
- **TV guide** (G): `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php`, pages chained
  with `&Start=` up to ~24 h, over **IPv4** (Network framework: over IPv6, which macOS prefers, the service does not
  recognise the tuner; if IPv4 is unreachable, ordinary request); an answer that is not a guide is shown
  ("unexpected answer (N bytes): start…"); time grid (fixed channel column and hours), channel logos (HDHomeRun guide, or `<icon>` in an XMLTV guide); clicking a channel (left
  column) starts it; a cell → details, Watch, Record (programme on air) or Schedule recording (upcoming
  programme). Keyboard in the grid: arrows (channel, previous / next programme), Page Up/Down, Enter = watch,
  Space = details, Home = now, Esc = close; on opening, the cell of the channel being watched is selected.
- **Picture**: wheel = volume; Space = pause / play; X or ⌘. = stop (frees the tuner, Space starts again);
  ⌫ = last watched channel; I = overlay (channel, programme, time, resolution, volume);
  overlay duration when zapping and changing volume is adjustable (⚙ › Interface, 0 = none);
  right-click = aspect ratio, deinterlacing, PIP, sleep timer… and every function of the bar when it is hidden.
- **Languages** (L = menu, V = next audio, U = next subtitles): dubbed, original (`qaa`), audio description
  (`qad`), DVB subtitles; the choice is remembered and applied again on other channels.
- **Recording** (R): stream copied to `.ts` "YYYY-MM-DD HHhMM - Channel - Programme.ts", until the end of the
  programme + margin, 30 min…3 h or no limit; retries if the stream cuts out; sleep is prevented while recording.
  List (E): stop, play with position resume, play from the start, move to the Trash (recoverable), open the folder.
  Default folder: `~/Movies/HomeRun Player` (can be changed in ⚙). Scheduled recordings start before the beginning
  according to the margin set in seconds (⚙; 60 s by default, as well as the margin after the end) if the app is
  open (it can be minimized); while a schedule is waiting, automatic sleep is blocked; a missed programme (app closed,
  computer asleep) is reported, at the next startup if needed; quitting asks for confirmation.
- **PIP** (P): second channel in an inset (2nd tuner), reopened at startup if it was left open; clicking a picture gives it the sound; swap
  (double-click the inset), move (4 corners), inset size 15 to 50 % of the picture width (right-click the inset or
  ⚙ › Interface), corner and size restored at startup; orange edge when the inset has the sound;
  in the list, "TV" (main picture) and "PIP" badges, "♪" = the one with sound. "Floating window": the main picture
  moves into a small window always on top, on every Space (see limits).
  **With the mouse**: drag the inset and it snaps to the nearest corner; when hovered, the "◀ channel ▾ ▶" bar changes its
  channel without touching the sound (click the name for the list).
- **Side by side** (J, ⇧⌘J, ◫ button): both channels at the same size, orange border on the one that has the sound; J goes back
  to the inset, Tab gives the sound to the other picture, W swaps them. The choice is kept at startup.
- **About and contact** (HomeRun Player menu, right-click on the picture, bottom of ⚙): version, project page, address for
  questions and bugs.
- **Tuner** (T, or ⚙ › HDHomeRun tuner): name, model, firmware, available update (installed from the tuner's
  page), channel scan (`lineup.post?scan=start`, progress from `lineup_status.json`, stop); the channel list is
  reloaded when the scan ends.
- **Updates**: banner if the latest GitHub release (`Popov2026/VlcMaster-V2`) is newer **and** contains a `.dmg`;
  checked at startup then every 12 h; "Download" opens the browser, "What's new" the release page, "Ignore"
  hides that version.
- **Time-shift pause** (option, ⚙ › Playback, off by default): Space pauses and keeps live TV in memory; on
  resume, the programme carries on where it stopped. Counter at the top right of the picture:
  "Paused · time-shift −05:12", then "Time-shift −05:12 · Live ▶". Back to live: D key, click the counter,
  right-click the picture › *Back to live*, ⇧⌘D, or change channel. Time-shift limited to 30 min (playback then
  resumes). The app reads the tuner stream continuously and serves it to VLC through a local server
  (`127.0.0.1`, `/live/<generation>`), in 32 MB temporary segments in `$TMPDIR/HomeRunPlayer-timeshift`,
  deleted as soon as they are read, when going back to live, when zapping and on closing (and those of an
  interrupted session at the next startup). Only one tuner used; tuner channels only, not on the AC-4 relay.
- **One tuner to watch and record**: the channel you watch while it records is read from the recording file
  (≈ 0.5 s behind live), and pause keeps the time-shift even without the option; when the recording ends, the
  tuner takes over with no gap (not on the AC-4 relay).
- **Encrypted ATSC 3.0 channels** (United States): shown with a padlock 🔒, from `lineup.json`, but not playable here: they
  only play on devices that hold the ATSC 3.0 licences.  The Android version can play them on such a device (experimental).
  Zapping skips them; ⚙ › Channels can hide them.
- **ATSC 3.0 sound (AC-4, United States)**: Why a separate ffmpeg? Decoding Dolby AC-4 requires a paid Dolby
  licence: if HomeRun Player built in this decoder, it could not stay free. The app therefore contains none: AC-4
  is decoded by ffmpeg, a separate program installed only when you ask for it.  VLCKit 3 does not decode Dolby
  AC-4 (picture without sound). 4 s after a channel starts, if the picture is there with no audio track VLC can
  play, the channel is noted as AC-4.
  Option ⚙ › *ATSC 3.0 sound*: "Download ffmpeg AC-4 and enable" installs `ffmpeg-ac4-macos-universal.zip`
  (`ffmpeg-ac4-3` pre-release, SHA-256 checked) into `~/Library/Application Support/HomeRun Player/ffmpeg-ac4-3/`.
  An AC-4 channel is then played through a relay: ffmpeg reads the tuner stream, copies the picture, converts the
  sound to AC-3, and a small local HTTP server (`127.0.0.1`, `/ac4/<generation>`) passes the result to VLC.
  ffmpeg is stopped when zapping, on stop and on closing.
  Second picture (inset or side by side): its sound is converted only while you listen to it; it then restarts once.
  Languages: only one language is converted, the one chosen with ♫ Language (otherwise the first): half the processor work on a channel with two. Choosing another one reopens the channel; recordings keep every language.
  Recordings: an AC-4 channel is recorded by ffmpeg with the sound converted to AC-3 (picture copied, original
  AC-4 track not kept); watching it while it records reads that file (a single tuner, a single ffmpeg), and the
  relay takes over when the recording ends. Without the option: message "AC-4 sound (ATSC 3.0) cannot be played…".
  If ffmpeg stops, the picture shows the reason instead of just "Stream interrupted":
  "AC-4 sound: ffmpeg stopped — Connection to tcp://…:5004 failed: Connection refused (code 1)" (first
  `[error]`/`[fatal]` of the last start, otherwise its last useful line, and the exit code or signal),
  or "AC-4 sound: ffmpeg could not start (…)"; retries keep that message.
- **AC-4 logs** (⚙ › ATSC 3.0 sound › *AC-4 logs…*, opened in Console; capped at 4 MB, the old one as `.old`):
  - `$TMPDIR/HomeRunPlayer-ac4.log`: what the app does, timestamped to the millisecond — session header (version,
    option, ffmpeg present or not with path, size, permissions, architectures, quarantine; app architecture,
    Rosetta, Mac model), tracks seen by detection and decision, relay (channel, source, generation, local address),
    each VLC connection (accepted or 404), ffmpeg start (full command line and pid, or the `Process.run` failure),
    delay before the first bytes, bytes relayed every 30 s, end of the relay (reason, KB, duration, ffmpeg exit code
    or signal), VLCKit events during the relay, download and SHA-256;
  - `$TMPDIR/HomeRunPlayer-ffmpeg.log`: ffmpeg's output (`-loglevel level+verbose -stats -stats_period 10`),
    appended, each start preceded by "=== date HomeRun Player version — command line".
  - **Sound drop-outs** (`HomeRunPlayer-ac4.log`): those the app detects are recorded with their time and likely cause (hole in the stream,
    network wait, tuner reception, ffmpeg errors, processor, sound that arrived too late); summary every 30 s.
  - *Send to the developer…* button: puts the end of both logs into `HomeRunPlayer-log.txt` and opens an e-mail to
    contact.popovradio@gmail.com; the file is attached
    when the e-mail app allows it, otherwise shown in the Finder; nothing is sent without you.
  - To read them: *AC-4 logs…* button, or in Terminal:
    `cat "$TMPDIR/HomeRunPlayer-ac4.log"` and `cat "$TMPDIR/HomeRunPlayer-ffmpeg.log"`
    (`open -R "$TMPDIR/HomeRunPlayer-ac4.log"` shows them in the Finder).
- **Time format** (⚙ › Interface): the system's (default, macOS 12/24 h setting), 24 hours (20:30)
  or 12 hours (8:30 PM), for every time shown (guide, list, overlay, recordings, schedules); day/month dates
  in the system's order (month first in the United States).
- **IPTV playlists** (M3U file or address): group menu (`group-title`) above the list, shown as soon as there
  are at least two groups with one named; choice remembered per playlist, and on first load the group of the
  user's country (`tvg-country`). YouTube, Dailymotion and Twitch links (rarely playable) are hidden;
  right-click the list to show them. An IPTV channel that never showed a picture is not restarted in a loop:
  message "This channel does not answer…".
- **5 saved playlists** (⚙ Settings: *Playlist* menu, *Name* field): the tuner, one or more IPTV lists…
  Each keeps its name, address, TV guide and last channel. Switch between them with the menu above the channel
  list (shown as soon as there are two), with **⌘1 … ⌘5** or with Television › Playlists.
- **Channels your way** (⚙ › *Channels…*, like the Windows "Channels" tab): every channel with a checkbox
  (unticked = hidden from the list, zapping and groups), ▲ Up / ▼ Down (⌥↑ / ⌥↓), Rename (F2),
  Original name, Show all; double-click = watch. Also by right-clicking the list: *Rename…*, *Hide from list*.
  Key = FNV-1a hash of the stream address (as on Windows and Linux), so valid for all 5 playlists: changing one
  playlist keeps the settings of the others. The guide stays linked by the original name.
- **XMLTV TV guide** (one per playlist): http(s) address or `.xml`, `.xml.gz` or `.zip` file (*Choose…* button),
  decompressed by the system (Compression framework). Without an address: the guide announced by the playlist
  (`#EXTM3U url-tvg` / `x-tvg-url`, the country's one if it announces several), otherwise the tuner's SiliconDust
  guide. Channels matched by `tvg-id`, otherwise by name (no accents or punctuation, "HD" ignored, "+" = "plus"),
  otherwise by the start of a guide name (6 characters at least, names shortened by the tuner). Programmes from
  6 h before to 4 days after now, guide downloaded again at most every 6 h; the number of matched channels is shown
  next to the *TV guide* box and in the Guide window.
- **6 languages** (fr, en, es, de, it, pt): system language, or forced in ⚙ (at the next startup).
  Texts generated by `tools/gen_strings.py` (table taken from `src/lang_table.h`, like the Android version).

Shortcuts with ⌘ in the "Television" menu (⌘1 … ⌘5 playlists, ⌘G guide, ⌘E recordings, ⌘R record, ⌘L language,
⌃⌘F full screen, ⌥⌘P floating window, ⇧⌘J side by side, ⇧⌘T tuner, ⇧⌘R reload the playlist, ⌘. stop, ⌘, settings). **F1** or ⌘? shows the list of keys.

## USB remote and gamepad

Enter (the OK key of a USB remote) opens the channel list, even in full screen: ↑ ↓ choose, Enter watches, Esc cancels. Media keys
(play / pause, next / previous track = channel) go through the macOS media controls (MediaPlayer). Gamepads (Xbox, PlayStation, Switch
Pro…) through GameController (`Sources/App/Remote.swift`), while the app is in the foreground:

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

## Files

| File | Role | Windows equivalent |
|---|---|---|
| `Sources/Core/*.swift` | core without interface: HTTP, playlist, guide, tuner/scan, updates, file names, tracks | `guide_data.h`, `tuner.h`, `update.h`, `record.h`, `tracks.h` |
| `Sources/App/MainWindow.swift` | playback, list, zapping, volume, PIP, banner, keyboard | `vlcmaster.c`, `pip.h` |
| `Sources/App/GuideWindow.swift` | guide grid | `guide_ui.h` |
| `Sources/App/ChannelsWindow.swift` | rename, hide, reorder channels (`ChannelPrefs` in `Playlist.swift`) | Channels tab in `vlcmaster.c` |
| `Sources/Core/Xmltv.swift`, `Sources/Core/PlaylistSlots.swift` | XMLTV guide (gzip/zip, parsing, channel matching), 5 saved playlists | `xmltv.h`, `guide_data.h` |
| `Sources/App/Recorder.swift` | recordings and scheduling | `record.h`, `sched.h` |
| `Sources/App/RecordingsWindow.swift` | recordings list and player | `record.h` |
| `Sources/Core/Timeshift.swift` | time-shift pause: local server, segments, counter | `timeshift.h` |
| `Sources/Core/Discover.swift` | HDHomeRun discovery (UDP 65001, CRC32, discover.json) | `discover.h` |
| `Sources/Core/Ac4.swift`, `Sources/App/Ac4Support.swift` | AC-4 sound: detection, zip install, local ffmpeg relay, option | `ac4.h` |
| `Sources/App/SplashView.swift` | launch animation | `splash.h` |
| `Sources/App/TunerWindow.swift`, `SettingsWindow.swift`, `TracksMenu.swift`, `TVPlayer.swift`, `AppDelegate.swift`, `L10n.swift` | tuner, settings, languages, VLCKit player, menus, texts and settings | |
| `Resources/*.lproj/Localizable.strings` | texts (generated) | `lang_table.h` |
| `project.yml` | Xcode project (XcodeGen) | `build.bat` |
| `Package.swift`, `Tests/` | core tests (`swift test`) | |
| `tools/` | `fetch_vlckit.sh`, `make_icon.sh`, `gen_strings.py`, `fake_tuner.py` | |

## Building

**GitHub Actions**: `.github/workflows/macos.yml` (`macos-15` runner) runs the core tests against the fake
tuner, builds the universal app and publishes the `HomeRunPlayer-macos` artifact (`HomeRunPlayer-<version>-macos.dmg`).
Can be started by hand ("Run workflow") with a version number. When a release is published on GitHub, the
workflow builds with the tag's version and attaches the `.dmg` to that release (`gh release upload --clobber`);
it never creates a release itself.

**On a Mac** (Xcode 15+ and `brew install xcodegen`), from `macos/`:

```bash
./build.sh            # or ./build.sh 3.7
```

The script downloads VLCKit 3.7.3 (official VideoLAN archive, SHA-256 checked) into `Vendor/`, creates the icon
from `res/app.ico`, generates `HomeRunPlayer.xcodeproj`, builds with `xcodebuild`, signs ad hoc and creates
`dist/HomeRunPlayer-<version>-macos.dmg`. To work in Xcode: `tools/fetch_vlckit.sh && xcodegen generate`,
then open `HomeRunPlayer.xcodeproj`.

After changing the text table: `python3 tools/gen_strings.py`.

### AC-4 ffmpeg

`.github/workflows/ffmpeg-ac4-macos.yml` builds ffmpeg from [librempeg](https://github.com/librempeg/librempeg)
(pinned commit `d921505c`, AC-4 decoder) for arm64 and x86_64, joined with `lipo`, signed ad hoc. Same options as
the Windows version (`--enable-gpl --enable-version3 --enable-agpl`, `--disable-everything` then http/tcp/file/pipe,
mpegts, ac4/ac3/eac3/aac/mp2/mp3 decoders, ac3 encoder), with no dependency other than libSystem. Checks:
`ac4` decoder present (x86_64 run through Rosetta), test conversion (h264 + aac → picture copied + ac3), test of the
app's relay (`swift test --filter Ac4Tests` with this ffmpeg). `ffmpeg-ac4-macos-universal` artifact (zip: `ffmpeg`,
`LICENSE.txt` AGPL v3, `SOURCE.txt`) and its SHA-256, written into `Ac4.zipSHA` (`Sources/Core/Ac4.swift`): zip from
run 53015078438, SHA-256 `6a4c0292d16e18c0c274728969ea8421639b7748b39c2e6c9143da0ba16a3d65`.

Publishing (with approval): "Run workflow" with `publish` ticked **and** `from_run` = number of the run whose
SHA-256 is written in the app: the zip from that run is attached to the `ffmpeg-ac4-3` pre-release without
rebuilding (a new build would give another fingerprint).

## Installing

Open the `.dmg` and drag *HomeRun Player* into *Applications*. The app is **not signed by Apple**
(ad hoc signature only): on first launch, macOS blocks it. Then open
*System Settings › Privacy & Security* › "Open Anyway" (macOS 15), or right-click › Open
(macOS 14 and earlier). In Terminal: `xattr -dr com.apple.quarantine "/Applications/HomeRun Player.app"`.
macOS also asks for **local network** access (needed to reach the tuner).

## Tests

- `swift test`: M3U playlist, merging of guide pages, version comparison, file names,
  track keys. With `FAKE_TUNER=http://127.0.0.1:8090` (fake tuner started with
  `python3 tools/fake_tuner.py 8090`): tuner info, full scan, scan stop, paged guide.
  The test refuses any address other than `127.0.0.1` / `localhost`: never a scan on a real tuner.
- Discovery (`DiscoverTests`): packet and CRC32 (zlib reference values), parsing of answers (good, wrong CRC,
  request, truncated), UDP exchange with a fake tuner on `127.0.0.1` (duplicate answer counted once).
- AC-4 sound (`Ac4Tests`): detection by codecs, zip install (good and bad SHA-256), local relay with a
  fake ffmpeg (stream served, old generation refused, ffmpeg stopped when zapping and on stop); with the real AC-4
  ffmpeg in `ffmpeg-ac4-macos.yml` (`FFMPEG_AC4`, `AC4_SRC`): MPEG-TS stream relayed, sound converted to AC-3.
- AC-4 recordings (`Ac4RecTests`): fake ffmpeg whose output is appended to the file, ffmpeg that stops, ffmpeg
  that cannot start.
- AC-4 error and logs (`Ac4ErrorTests`): extraction of the error to show, Mach-O architectures, timestamped log
  and rotation at 4 MB, fake ffmpeg that fails (reason and code shown, one header per start), ffmpeg missing
  (503, "could not start"); in `macos.yml`, the **real AC-4 ffmpeg from the release** (zip downloaded, SHA-256
  checked): unreachable tuner ("Connection refused"), invalid stream ("Invalid data found…") and end-to-end relay
  (fake tuner → ffmpeg → relay → HTTP client, MPEG-1 sound converted to AC-3), messages as annotations.
- `tools/fake_tuner.py` is a copy of the Android version's, with `/fake_guide.php` added
  (imitation of the guide service).

## Limits and unchecked points

Developed **without a Mac**: CI builds and tests. The app was run on GitHub's virtual Mac (macOS 15, 3.18): list and
programmes, keys, last channel, stop, reopened inset, thin border and mouse checked; **the picture could not be** (no accelerated
OpenGL on that machine). Never tried on a personal Mac.

- Not tested (no Mac): VLCKit playback (picture, sound, VideoToolbox hardware
  decoding, deinterlacing), full screen, the PIP picture, the floating window, the launch animation, playing
  recordings and resuming, sleep prevention, the local network access request, installing the unsigned `.dmg`.
- Tested in CI (after the first push): universal build, core logic, scan and guide logic against the fake tuner.
  Real scan deliberately never run.
- **System PIP**: VLCKit 3 does not allow macOS's native PIP (AVKit); replaced by a floating window always on top.
  Native PIP would need VLCKit 4 (still in alpha).
- AC-4 sound: no real AC-4 stream tested (no ATSC 3.0 tuner); detection on VLCKit and the relay inside the app
  have not run on a Mac. If the app crashes, ffmpeg stops by itself at its next write (output closed).
- Scheduled recordings: only if the app is open (no background agent).
- The tuner's firmware update is done from its web page ("Tuner page" button), as on Android.
- App not signed/notarized by Apple: Gatekeeper warning on first launch.
- Resizing from the right edge: checked on the virtual Mac; from the corners of the picture: never tried.
- Gamepad and media keys: compiled, never tried on a real Mac with a real device.
