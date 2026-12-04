# Changelog

All notable changes to **SourceMediaPlayer** are documented in this file.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and Semantic Versioning.

## [1.0.0] — 2026-12-04

### Added
- **Core Playback Engine (`libmpv` + OpenGL FBO)**: Deterministic `renderReady` gating, OpenGL context recovery, selectable decoder mode (`Auto HW` / `HW Copy` / `Software CPU`), DVD / Blu-ray disc folder (`VIDEO_TS` / `BDMV`) & `.iso` playback, frame stepping, A–B loops, speed/volume boost (`0–200%`), and chapter/track navigation.
- **Adaptive Cinema Glass UI & Privacy-First Resume**: Frameless dark interface, auto-hiding HUD & title bar with pixel-centered playback controls, native Pin (`_NET_WM_STATE_ABOVE` / Win32), Mini-Player (`Ctrl+M`), right-click context menu, scrollable track popups, clean private welcome screen, PotPlayer-style **`Space` / Play ▶ instant resume**, live theme accent picker (`Blue` / `Amber` / `Emerald` / `Crimson` / `Violet`), and configurable mouse wheel gesture (`Volume` / `Seek` / `Disabled`).
- **Zero-Server Local Cinema Library Hub (`H`)**: Async incremental SQLite media library (`LibraryStore`, `LibraryParser`) grouping TV seasons/episodes, movies, and music with background poster card thumbnails.
- **Unified Pro Studio Drawer (`E`)**:
  - **Video Studio**: Color grading, aspect ratio, zoom, Pan X/Y, rotate/flip, deband, deinterlace, HDR tone-mapping (`Auto` / `BT.2446a` / `Hable` / `Clip`), HW/CPU decoder switch, and bundled/custom `.glsl` shaders.
  - **Audio Studio**: 10-band FFmpeg `lavfi` equalizer (`31Hz–16kHz`), dynamic loudness normalization, ReplayGain, audio sync delay, channel layout (`Auto` / `Stereo` / `5.1` / `7.1`), **HDMI Bitstream Passthrough (`AC3`/`DTS`/`TrueHD`)**, and filtered cross-platform Audio Output Device switching.
  - **Dual Subtitles & Styling**: Secondary subtitles (`secondary-sid`), timing offset, scale, vertical position, font family (`Default` / `Sans` / `Serif` / `Mono`), text color swatches, outline thickness, and background box opacity.
- **Audiophile Music Mode**: Embedded/folder FFmpeg album art, blurred ambient backdrop, audio spec telemetry badge, spectrum visualizer, and gapless playback.
- **Creator Export Studio (`Ctrl+E`) & Screenshots (`Ctrl+S`)**: Native `libavformat` lossless stream-copy video clips, palette-tuned Animated GIF/WebP (`480p`/`640p`/`960p`, `12`/`15`/`24` fps), MP3/FLAC audio extraction, and async PNG capture.
- **Smart `yt-dlp` Auto-Installer & IPTV Playlist Manager (`Ctrl+U` / `L`)**: Lazy auto-download of official `yt-dlp` on first HTTP/HTTPS playback or quality inspection, 1-click updater, JS runtime (`deno`/`node`) detection, smart `HTTP 403` hint, plus `.m3u` / `.m3u8` IPTV `#EXTINF` playlist load, save, and row reordering.
- **Desktop Integration & Persistence**: INI `SettingsStore`, `HotkeyStore` rebinding (`Ctrl+,`), **Media Info & Properties Dialog (`Ctrl+I`)** with clipboard export, **Clear Watch History** action, OpenSubtitles lookup (`Ctrl+Shift+S`), isolated `config=no` user scripts, `QLocalServer` single-instance IPC, Linux MPRIS2 D-Bus integration, Freedesktop desktop/AppStream metadata, and `CPack` `.deb` (with explicit Qt6 QML runtime dependencies) / `.tar.gz` packages.
- **Verification & CI/CD**: 11 `Qt6::Test` + `CTest` suites and GitHub Actions workflows for Linux, macOS, and Windows.
