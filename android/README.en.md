# HomeRun Player — Android

🇫🇷 [Version française](README.md) · 🇬🇧 English

Native Android version (Kotlin + libVLC `org.videolan.android:libvlc-all` 3.x) of the TV player
for HDHomeRun tuners. Phones, tablets and Android TV (remote / D-pad), Android 5.0+.

## Features

- **Launch animation**: at startup the icon animates for 2 s (antennas, screen switching on, name and version), then
  fades out; playback starts underneath and a tap closes it (`SplashView.kt`; not shown again when the screen rotates).
- **Playback**: playlist `http://<ip>/lineup.m3u` (⚙ Settings, default `http://192.168.1.90/lineup.m3u`) or an M3U file on
  the device (⚙ › "Choose a playlist file"),
  channel list with the current programme, zapping (◀ ▶, horizontal swipe, D-pad up/down,
  CH+/CH−, digits), volume (bar, vertical swipe on the right, M = mute), full screen,
  resume of the last channel, automatic playback at startup or not (⚙), automatic retry if the stream cuts out.
- **Picture menu** (long press on the picture or ⋮ button): stop / play, last channel, languages, aspect ratio,
  deinterlacing, PiP, list of shortcuts and gestures.
- **TV guide** (G): `discover.json` → `DeviceAuth` → `api.hdhomerun.com/api/guide.php` (up to ~24 h),
  time grid (finger or D-pad), channel logos (HDHomeRun guide, or `<icon>` in an XMLTV guide); a cell → details, Watch, Record.
- **Languages** (L, V = next audio, U = subtitles): dubbed, original (qaa), audio description (qad), DVB subtitles;
  the choice is remembered and applied again on other channels.
- **Recording** (R): stream copied to `.ts` "YYYY-MM-DD HHhMM - Channel - Programme.ts", until the end of the
  programme + margin, 30 min…3 h or no limit; foreground service (keeps going when the app is closed).
  List (E): stop, play with position resume, delete. Folder:
  `Android/data/fr.popov.homerun/files/Movies` (deleted if the app is uninstalled), or your choice (⚙ › "Recordings
  folder") of an SD card, a USB drive, or the public Movies folder (Android 11 and later, kept after uninstalling).
- **One tuner to watch and record**: the channel you watch while it records is read from the recording file
  (≈ 0.5 s behind live), and pause keeps the time-shift even without the option; when the recording ends, the
  tuner takes over with no gap (not on the AC-4 relay).
- **PIP** (P): second channel in an inset (2nd tuner); touching a picture gives it the sound; swap, move.
  If left open, it is reopened at startup; **TV** / **PIP** marks in the list, with ♪ on the channel you hear.
  Home button → Android system PIP.
  **With a finger or a mouse**: drag the inset and it snaps to the nearest corner; tap its label (or hover it with a mouse) to
  show the "◀ channel ▾ ▶" bar, which changes its channel without touching the sound (name = list).
  **Side by side** (◫ button, J key, or the PIP menu): both channels at the same size, one above the other if the screen is
  upright; blue border on the one that has the sound; J goes back to the inset. The choice is kept at startup.
  Inset decoding: automatic, hardware or software (⚙). In automatic mode, boxes with an Amlogic chip, whose second
  video decoder often gives a green or choppy picture, decode the inset on the processor, except for HEVC.
  HEVC channels are remembered: their inset then opens directly with the hardware decoder. The sound of the picture you are
  not listening to is not decoded. The log (⚙ › AC-4 logs) gives the decoding used and the CPU load with two pictures.
- **Tuner** (⚙ › HDHomeRun tuner): model, firmware, available update, channel scan
  (`lineup.post?scan=start`, progress from `lineup_status.json`, stop).
- **AC-4 sound (ATSC 3.0 channels, United States)**: libVLC 3 does not decode Dolby AC-4 (picture without sound).
  Why a separate ffmpeg? Decoding Dolby AC-4 requires a paid Dolby licence: if HomeRun Player built in this
  decoder, it could not stay free. The app therefore contains none: AC-4 is decoded by ffmpeg, a separate program
  (shipped next to the app in the apk and only started if the option is on).
  **Recordings** of an AC-4 channel also go through ffmpeg: sound converted to AC-3 (picture copied, original
  AC-4 track not kept); watching the channel while it records reads that file (a single tuner).
  A channel whose picture plays with no playable audio track is detected after 4 s; with the option
  ⚙ › "ATSC 3.0 channel sound" (off by default), it is played through **ffmpeg included in the APK**
  (librempeg, AC-4 decoder), which keeps the picture and converts the sound to AC-3, served to libVLC by a small
  local HTTP server (127.0.0.1).
  Second picture (inset or side by side): its sound is converted only while you listen to it; it then restarts once.
  Licence (AGPL v3) and source: ⚙ › "ffmpeg: licence and
  source".  Code: `Ac4.kt` (↔ `src/ac4.h` on Windows).
  - **Logs** (⚙ › "AC-4 logs…": shown, then *Send to the developer…*: an e-mail to
    contact.popovradio@gmail.com with the log attached; without an e-mail app (TV box), the app shows an address to open
    on a phone or PC on the same network to download the log, as long as the window stays open;
    *Share* sends it to another app) — in the
    app's private folder (`/data/data/fr.popov.homerun/files/`), capped at 4 MB (the old one kept as `.old`):
    `HomeRunPlayer-ac4.log` (version, ABI and ffmpeg present, tracks seen by detection, relay, libVLC connections,
    ffmpeg command line and pid, bytes relayed, end and exit code, libVLC events) and
    `HomeRunPlayer-ffmpeg.log` (ffmpeg with `-loglevel level+verbose`, statistics every 10 s, each start preceded
    by a `===` header).  Without the app: `adb shell run-as fr.popov.homerun cat files/HomeRunPlayer-ac4.log`
    (debug build) or `adb logcat -s HomeRun-AC4`.
  - **Sound drop-outs** in `HomeRunPlayer-ac4.log`: those the app detects are recorded with their time and likely cause (hole in the
    stream, network wait, tuner reception, ffmpeg errors, processor, sound that arrived too late); summary every 30 s.
  - **Error on screen**: if ffmpeg stops, the picture shows "AC-4 sound: ffmpeg stopped — <first ffmpeg error>
    (code N)" (or "ffmpeg could not start (…)"), kept during the retries.
  - **Direct AC-4** (⚙ › "Direct AC-4 sound", off by default): some boxes offer no AC-4 decoder to apps but accept this
    sound as it is on their audio output, where the box's Dolby chip or the TV decodes it (Android 10 or later; the option is
    greyed out otherwise).  The channel is then played by Media3 (`DashPlayer.kt`) without ffmpeg, so with almost no
    processor load.  Main picture only; the second picture still uses the device's decoder or ffmpeg.  Set the volume on
    the TV (0 in the app does mute the sound); no subtitles, no live pause.  If it fails on a channel, the app goes back
    to conversion until it is closed.
  - **Languages**: only one language is converted, the one chosen with ♫ Language (otherwise the first): half the processor work on a channel with two. Choosing another one reopens the channel; recordings keep every language.
  - **The device's own decoder**: if the box offers an AC-4 decoder to apps (MediaCodec `audio/ac4`), it is tried
    first, without ffmpeg (can be turned off in ⚙): `Ac4Remux.kt` replaces the AC-4 tracks of the stream with PCM
    (SMPTE 302M) that libVLC can read. If it fails, ffmpeg takes over, if enabled. Recordings always go through
    ffmpeg. The AC-4 log lists the device's decoders.
- **Encrypted ATSC 3.0 channels** (United States, experimental): missing from `lineup.m3u`, they are read from
  `lineup.json` (`DashStreamURL`) and shown with a padlock 🔒 (can be hidden in ⚙).  They only play if the manufacturer
  put the ATSC 3.0 Widevine licences on the device; otherwise a message says so.  The app decrypts nothing itself: the
  device's Widevine module does.  `Dash.kt` receives the tuner's "dashstream" archive, `DashPlayer.kt` plays it with
  Media3; other channels stay on libVLC.  Main picture only: no inset, side by side, recording or live pause.  AC-4 sound:
  only if the device has a decoder.  Everything is written to the AC-4 log.  Tried with
  `tools/fake_tuner.py 8090 --dash folder` (unencrypted stream); confirmed by a user on a GTMEDIA X1 box.
- **About and contact** (bottom of ⚙): version, project page, address for questions and bugs.
- **Updates**: banner if the latest GitHub release is newer and contains an APK.
- **6 languages** (fr, en, es, de, it, pt); choice in ⚙ › Language (or the app's Android settings).
  Texts are generated by `tools/gen_strings.py` (taken from `src/lang_table.h`).

Keyboard/remote shortcuts (F1 lists them): S = Settings, F or H = show/hide the interface, OK = interface,
J = two pictures side by side, X or the Stop key = stop, Backspace or the Last channel key = previous channel,
D-pad left = list, D-pad right = main sound/inset.

Gamepad (Xbox, PlayStation…): the D-pad works as usual; A = pause (OK while the list is shown), B = back, X = record,
Y = guide, LB / RB = channels, LT = PiP, RT = audio track, Start = list, Back = on-screen display, stick clicks = mute /
interface. Next / previous track keys = channel. Compiled, not tried with a real gamepad.

**Choosing what the keys do**: Settings > **Gamepad / remote**. “Test” shows the key received without acting; choosing an action
offers “Assign…” or “Clear”. Digits stay reserved for channel numbers; the arrows, OK and Back keep their role in the list and the
guide.

## Building

Requirements: JDK 17 or 21, Android SDK (platform 36). From `android/`:

```powershell
.\gradlew.bat assembleRelease
```

APK: `app/build/outputs/apk/release/app-release.apk` (signed with `debug.keystore`, a versioned test key:
APKs built locally and by GitHub Actions install over each other).
`local.properties` must contain `sdk.dir=C:/Android/sdk` (or set `ANDROID_HOME`).

If Gradle fails with "Unable to establish loopback connection" (Windows), set beforehand:
`$env:JAVA_TOOL_OPTIONS='-Djdk.net.unixdomain.tmpdir=C:/Android/tmp'`.

**AC-4 ffmpeg**: built by `.github/workflows/ffmpeg-ac4-android.yml` (NDK, script
`tools/build_ffmpeg_ac4.sh`, one ABI per job, cached) and placed by `android.yml` into
`app/src/main/jniLibs/<abi>/libffmpeg_ac4.so` (the executable, renamed: since Android 10 an app can only
start a program installed in its `nativeLibraryDir`) and `app/src/main/assets/ffmpeg-ac4/`
(LICENSE.txt, SOURCE.txt).  ABIs: arm64-v8a, armeabi-v7a, x86_64 (not 32-bit x86: librempeg's assembly is not
PIE-compatible there; the option is greyed out).  A local build has no ffmpeg: the option is then greyed out.

GitHub Actions: `.github/workflows/android.yml` builds the APK and publishes it as the
`HomeRunPlayer-android` artifact.

## Installing

Copy the APK to the device and open it (allow "unknown sources"), or:

```powershell
adb install -r app\build\outputs\apk\release\app-release.apk
```

## Tests

- `tools/fake_tuner.py`: local fake HDHomeRun (simulated scan); in the emulator, playlist
  `http://10.0.2.2:8090/lineup.m3u`.  With a 2nd argument (`fake_tuner.py 8090 silent.ts`), adds the channel
  "99 Muet" (file played in a loop) to test AC-4 detection and the relay with a stream without sound.
- Emulator: hardware decoding gives a black picture (emulator limit) — turn off
  "Hardware decoding" in ⚙ to test.

## To do / not checked

- Real scan not run (on purpose); simulated scan checked to the end on the fake tuner
  (progress, end, list reload).
- Not tested on Android TV or on a real device (hardware decoding, launch animation).
- Control bar: turns into icons when it does not fit in width (phone);
  not checked on a very small screen in portrait.
- Universal APK (~100 MB, every architecture); per-ABI APKs would reduce the size.
