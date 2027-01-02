# Change log

🇫🇷 [Version française](CHANGELOG.fr.md) · 🇬🇧 English

The main changes in each HomeRun Player version; the number links to the full notes and the files.
Unless stated otherwise, a change applies to Windows, Linux, macOS and Android (Windows only up to 3.7).

## [3.25.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.25.1) — 2027-01-02

- **Right-click on the picture (Windows, Linux, macOS)**: the detailed menu, with every function of the control bar, now only shows when the bar is hidden (“Hidden” setting or H key). Otherwise the short menu is back, with the sleep timer added.

## [3.25](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.25) — 2027-01-02

- **Sleep timer (Windows, Linux, macOS, Android)**: ☾ button in the bar or right-click on the picture, in 15, 30, 45, 60 or 90 minutes, or at the end of the programme. Choose between shutting down the computer, putting it to sleep or closing the app. One minute before, a message offers 15 more minutes or to cancel. A recording in progress or scheduled is never cut short: the timer waits for it to finish. On Android, an app cannot switch the device off: playback stops and the app closes.

## [3.24.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24.2) — 2027-01-02

- **Thumbnails in the channel list (Windows, Linux, macOS, Android)**: a picture illustrates the programme now on air on each channel (HDHomeRun guide, or an XMLTV guide that provides them; otherwise the channel logo). A box in the settings hides them.
- **Right-click on the picture (Windows, Linux, macOS)**: the menu now holds every function of the control bar, so you can do without it when it is hidden: channel choice, previous and next channel, pause, mute, volume, guide, recording and its length, recordings, PiP…
- **Linux and macOS**: with the bar hidden, menus opened from the keyboard (record, language, PiP) show up at the mouse position.

## [3.24.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24.1) — 2027-01-02

- **Control bar (Windows, Linux, macOS)**: choose in ⚙ Settings › Interface between automatic, always visible, or replaced by a right-click on the picture. The picture keeps its size and place when the bar appears.
- **macOS and Linux**: in full screen, the bar no longer shows at the slightest mouse movement, only near the bottom of the picture; on macOS, moving the mouse on another monitor no longer brings it up.
- **AC-4 sound (Windows)**: FFmpeg comes in the zip, in the `ffmpeg-ac4-3` folder to keep next to the exe; the app no longer downloads any program, which could alarm antivirus software. An FFmpeg already installed by 3.24 keeps working.
- **Free software**: HomeRun Player is now under the GPL v3.

## [3.24](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.24) — 2026-12-31

- **Direct AC-4 sound (Android, option)**: on boxes whose audio output accepts AC-4, the main picture's sound is sent unconverted and the box or the TV decodes it. Almost no processor load; if it fails, the app goes back to conversion. Not tried with real AC-4 sound yet.
- **Lighter AC-4 conversion**: only the language you listen to is converted (♫ Language to change it), and the sample rate step takes about half the processor work. Windows, Linux and macOS download the new FFmpeg once.

## [3.23](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.23) — 2026-12-30

- **Send the AC-4 logs to the developer**: a button prepares the e-mail and the file to attach. On a TV box without an e-mail app, the app shows an address where a phone or PC on the same network can get the log.

## [3.22.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.22.1) — 2026-12-30

- **Two AC-4 channels side by side (Android)**: when the second picture closes, the main channel takes the device's decoder back instead of staying on FFmpeg until the app is force-stopped.
- **Fast channel changes**: an FFmpeg that starts late is stopped (Android) and no longer cuts the new channel's sound (Windows, Linux).
- A channel with ordinary AAC sound is no longer taken for AC-4.

## [3.22](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.22) — 2026-12-29

- **Channel logos** in the TV guide: from the HDHomeRun guide, or from an XMLTV guide that has them.
- **AC-4 sound (ATSC 3.0)**: the log now records the sound drop-outs the app detects, with the time and what came with them: hole in the stream, network wait, the tuner's reception quality, ffmpeg errors, processor load, sound that arrived too late.
- **Change log**: this page, linked from “About”.

## [3.21.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.21.1) — 2026-12-27

- **Two AC-4 channels at once**: the second picture (inset or side by side) now has sound when you listen to it.

## [3.21](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.21) — 2026-12-26

- **Encrypted ATSC 3.0 channels** shown in the list with a padlock; an option hides them.
- **Android**: plays these channels if the manufacturer put the ATSC 3.0 Widevine licences on the device.

## [3.20](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.20) — 2026-12-25

- **Inset**: drag it with the mouse or a finger and it snaps to the nearest corner; a “◀ channel ▾ ▶” bar changes its channel in place.
- Windows with MPC: fixed black pictures when switching to side by side in a small window.

## [3.19.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19.2) — 2026-12-22

- **Resize the window from the picture's edges**, with an arrow cursor (Windows, Linux, macOS).

## [3.19.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19.1) — 2026-12-19

- Android: the second picture moves to the hardware decoder as soon as possible; sound you are not listening to is no longer decoded.

## [3.19](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.19) — 2026-12-14

- **Two pictures side by side** (J key).
- “About and contact” on Windows, Linux and macOS; Linux: fixed pictures stretched by about 2%.

## [3.18.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.18.1) — 2026-12-14

- Android: the device's AC-4 decoder is tried first if there is one; choice of decoding for the inset; “About and contact”.

## [3.18](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.18) — 2026-12-13

- **Same features everywhere**: last channel, hidden interface, shortcut list, resuming recordings, inset reopened at startup, TV / PiP marks, thin border on Linux.

## [3.17.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.17.1) — 2026-12-13

- Windows: fixed resizing with the thin border and the “Gamepad / remote” tab.

## [3.17](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.17) — 2026-12-13

- **“Gamepad / remote” tab**: test the buttons and choose what they do.

## [3.16](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.16) — 2026-12-13

- **The window keeps the picture's proportions** when resized.
- **USB remotes and gamepads** (Xbox, PlayStation…).

## [3.15.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.15.1) — 2026-12-08

- Startup animation.

## [3.15](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.15) — 2026-12-07

- **Recording margins** before and after, set to the second.
- **Watch and record the same channel with a single tuner.**

## [3.14.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.14.1) — 2026-12-06

- Windows: time-shift pause, possible fix for a jump back to live, and a log.

## [3.14](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.14) — 2026-12-06

- Windows: picture-in-picture with MPC-HC and MPC-BE.

## [3.13.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.13.1) — 2026-12-06

- AC-4 sound: fixed “Stream interrupted”, exact error on screen, logs.

## [3.13](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.13) — 2026-12-05

- **Linux, macOS and Android catch up with Windows**: time-shift pause, HDHomeRun discovery, IPTV groups, 5 playlists, XMLTV guides, time format.

## [3.12.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.12.1) — 2026-12-02

- Windows: 12 h / 24 h time format, click a channel in the guide to start it. Linux: fixed TV guide and window width.

## [3.12](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.12) — 2026-12-02

- **Sound for ATSC 3.0 channels (AC-4)**, converted by ffmpeg, on all four systems.

## [3.11.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.11.1) — 2026-11-29

- Windows: IPTV playlists open on your country's group and guide; clear message when a channel does not answer.

## [3.11](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.11) — 2026-11-28

- Windows: **5 saved playlists** and **XMLTV guide of your choice**.

## [3.10](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.10) — 2026-11-28

- Windows: **automatic HDHomeRun discovery**, group filter for IPTV playlists.

## [3.9.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.9.1) — 2026-11-28

- Windows: button to download VLC when it is missing.

## [3.9](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.9) — 2026-11-28

- Windows: **time-shift pause**, up to 30 min.

## [3.8](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.8) — 2026-11-27

- **Linux, macOS and Android versions.**

## [3.7](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.7) — 2026-11-27

- **Scheduled recordings** from the TV guide.

## [3.6.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6.2) — 2026-11-26

- Picture-in-picture: independent sound for each picture.

## [3.6.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6.1) — 2026-11-26

- Picture-in-picture: choose the sound with a right-click.

## [3.6](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.6) — 2026-11-26

- Channel scan, tuner information and firmware, app update notice.

## [3.5](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.5) — 2026-11-26

- Choice of audio track and subtitles, remembered from one channel to the next.

## [3.4](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.4) — 2026-11-26

- **Picture-in-picture (PiP).**

## [3.3.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.3.1) — 2026-11-17

- Missing translations added.

## [3.3](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.3) — 2026-11-17

- Settings in tabs; interface in 6 languages.

## [3.2.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.2.1) — 2026-11-17

- Fixed missing sound with MPC.

## [3.2](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.2) — 2026-11-17

- Choice of playback engine: VLC, MPC-HC or MPC-BE.

## [3.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.1) — 2026-11-17

- Control bar switches to icons when the window is narrow.

## [3.0](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v3.0) — 2026-11-17

- New name, HomeRun Player; **recording** and the Recordings window.

## [2.1](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v2.1) — 2026-11-10

- **TV guide**, on-screen display, thin border, picture sizes.

## [2.0](https://github.com/Popov2026/VlcMaster-V2/releases/tag/v2.0) — 2026-11-10

- First version in C: the picture is inside the app's window.
