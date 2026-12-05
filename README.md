<p align="center">
  <img src="resources/desktop/org.aisdevlab.SourceMediaPlayer.png" width="128" alt="SourceMediaPlayer Logo" />
</p>

<h1 align="center">SourceMediaPlayer</h1>

**SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) by **AisDevLab** is a fast, cross-platform desktop flagship media player built with **C++20**, **Qt 6 (QML)**, **`libmpv`**, and **`FFmpeg`**. It pairs MPV-grade GPU playback with a distraction-free **Adaptive Cinema Glass** interface, a zero-server Local Cinema Library Hub, and built-in creator tools.

---

## Screenshots

| Full-Window Adaptive Cinema Glass Playback | Compact Window Responsive HUD |
| :---: | :---: |
| ![SourceMediaPlayer Cinema Playback](docs/screenshots/cinema-playback.png) | ![SourceMediaPlayer Compact HUD](docs/screenshots/compact-hud.png) |

---

## Key Features (`v1.0.0`)

- **GPU-Accelerated Playback (`libmpv` + OpenGL FBO)**: Renders video directly into Qt's OpenGL scene graph (`QQuickFramebufferObject` + `mpv_render_context`) with deterministic `renderReady` gating, automatic GL context recovery, and hardware decoding (`Auto HW` / `HW Copy` / `Software CPU`), plus **DVD / Blu-ray folder (`VIDEO_TS` / `BDMV`) & `.iso`** playback.
- **Adaptive Cinema Glass Interface & Privacy-First Instant Resume**: Frameless dark window with native edge resize/drag, responsive centered HUD pill, 1-click Always-on-Top (`Pin` via EWMH / Win32 / Qt), Mini-Player (`Ctrl+M`), right-click context menu, clean private startup card, PotPlayer-style **`Space` / Play ▶ instant resume**, live **Control Theme Accent Picker** (`Blue`, `Amber`, `Emerald`, `Crimson`, `Violet`), and configurable **Mouse Wheel Action** (`Volume` / `Seek` / `Disabled`).
- **Zero-Server Local Cinema Library Hub (`H`)**: Async SQLite-backed library that groups TV series into seasons & episodes, parses movies/music with format badges, generates background card thumbnails, and lets you browse, search, and resume instantly without external media servers.
- **Unified Pro Studio Drawer (`E`)**:
  - **Video Studio**: Brightness/Contrast/Saturation/Gamma/Hue, Aspect Ratio, Zoom, Pan X/Y, Rotate/Flip, Deband, Deinterlace, HDR Tone-Mapping (`Auto`, `BT.2446a`, `Hable`, `Clip`), HW/Software decoder switch, and bundled or custom `.glsl` shaders.
  - **Audio Studio**: 10-band equalizer (`31Hz–16kHz`) with presets, dynamic loudness normalization (`dynaudnorm`), ReplayGain (`Off` / `Track` / `Album`), Audio Sync Delay, Channel Layout (`Auto` / `Stereo` / `5.1` / `7.1`), **HDMI Bitstream Passthrough (`AC3`/`EAC3`/`DTS`/`TrueHD`)**, and live **Audio Output Device** switching.
  - **Dual Subtitles & Styling**: Simultaneous primary + secondary subtitles, timing offset, scale, vertical position, font family (`Default` / `Sans` / `Serif` / `Mono`), text color swatches, outline thickness, and background box opacity.
- **Creator Export Studio (`Ctrl+E`) & Instant Screenshots (`Ctrl+S`)**: Export **Lossless Video Clips** (zero-copy `libavformat` remuxer), palette-optimized **Animated GIF / WebP**, or extracted **MP3 / FLAC** audio segments synced with A–B loop points, plus async PNG frame capture.
- **Smart Web Streams (`Ctrl+U`) & IPTV Playlists (`L`)**: Plays HTTP/HTTPS, HLS/M3U8, IPTV, RTSP, and web links via `yt-dlp` — with **automatic managed `yt-dlp` installation on first web URL**, 1-click **Update `yt-dlp`**, JS runtime auto-detection (`deno` / `node`), optional **Fetch Qualities** picker (`4K` / `1080p` / `720p` / `Audio Only`), plus **`.m3u` / `.m3u8` IPTV playlist load, save, and ▲/▼ track reordering**.
- **Audiophile Music Mode**: Automatic audio-only detection with FFmpeg album art extraction, `MultiEffect` blurred ambient backdrop, spec badge (codec / sample rate / bit depth / bitrate), spectrum visualizer, and **gapless playback**.
- **Power Utilities**: Async FFmpeg seekbar hover thumbnails, live `Tab` Stats HUD, **Media Info & Properties (`Ctrl+I`)** with 1-click Copy Info, frame stepping (`.` / `,`), A–B loop (`R`), SQLite watch history & bookmarks (`B`) with **Clear Watch History** in Preferences, OpenSubtitles lookup (`Ctrl+Shift+S`), isolated `config=no` user Lua/JS scripts, customizable hotkeys (`Ctrl+,`), Linux **MPRIS2** D-Bus integration, and single-instance IPC (`--new-instance` opt-out).

---

## Default Keyboard & Mouse Shortcuts

*(All hotkeys can be customized in **Preferences (`Ctrl+,`)**.)*

| Action | Default Shortcut |
| :--- | :--- |
| Play / Pause | `Space` |
| Seek `-5s` / `+5s` | `Left` / `Right` |
| Seek `-30s` / `+30s` | `Shift+Left` / `Shift+Right` |
| Volume `+5%` / `-5%` | `Up` / `Down` |
| Mute / Unmute | `M` |
| Toggle Fullscreen | `F` *(or double-click canvas)* |
| Cinema Library Hub | `H` |
| Open File / Folder / URL | `O` / `Ctrl+Shift+O` / `Ctrl+U` |
| Playlist Drawer | `L` |
| Pro Studio Drawer | `E` |
| Live Stats HUD | `Tab` |
| Always on Top (Pin) | `T` |
| Mini-Player | `Ctrl+M` |
| Cycle A–B Loop | `R` |
| Add Bookmark | `B` |
| Take Screenshot | `Ctrl+S` |
| Creator Export Studio | `Ctrl+E` |
| Online Subtitles | `Ctrl+Shift+S` |
| Media Info & Properties | `Ctrl+I` |
| Preferences & Hotkeys | `Ctrl+,` |

---

## Architecture

SourceMediaPlayer enforces strict layer separation across static C++20 libraries and declarative QML:

```text
SourceMedia/
├── src/
│   ├── engine/     # MpvController, VideoSurface (OpenGL FBO), FilterBuilder, MpvTypes
│   ├── media/      # ThumbnailExtractor/Provider, MediaInspector, AlbumArtProvider,
│   │               # ClipExporter (libavformat + FFmpeg), StreamInspector, SubtitleSearchService
│   ├── library/    # PlaylistModel, MediaScanner, HistoryStore (SQLite), LibraryParser/Store
│   └── app/        # App settings (SettingsStore), HotkeyStore, WindowController,
│                   # SingleInstanceGuard (IPC), MprisController (Linux D-Bus)
├── qml/            # Declarative Adaptive Cinema Glass UI (never touches C APIs)
├── resources/      # Brand SVG icon, HUD icons, GLSL shaders, .desktop & AppStream metadata
├── tests/          # 11 Qt6::Test + CTest unit test suites
└── docs/           # Architectural & systems interview Q&A study guide
```

---

## Building from Source

### Linux (Ubuntu 24.04 / 26.04 / Debian)
```bash
sudo apt update && sudo apt install -y \
  cmake ninja-build pkg-config \
  qt6-base-dev qt6-declarative-dev qt6-wayland \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtquick-effects \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates \
  libgl-dev libmpv-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev \
  libsqlite3-dev libqt6sql6-sqlite ffmpeg
```

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

### macOS (Homebrew)
```bash
brew install qt@6 mpv ffmpeg sqlite ninja pkg-config
export PKG_CONFIG_PATH="$(brew --prefix mpv)/lib/pkgconfig:$(brew --prefix ffmpeg)/lib/pkgconfig:$(brew --prefix sqlite)/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6)"
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

### Windows (MSYS2 UCRT64)
```bash
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-declarative \
  mingw-w64-ucrt-x86_64-mpv mingw-w64-ucrt-x86_64-ffmpeg \
  mingw-w64-ucrt-x86_64-sqlite3

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

---

## Running & Packaging

```bash
# Run built binary
./build/sourcemediaplayer [--wayland] [--new-instance] [files-folders-or-url...]

# Install locally
cmake --install build --prefix ~/.local

# Build native packages (.deb / .tar.gz on Linux, ZIP / NSIS / DragNDrop via CPack)
cpack --config build/CPackConfig.cmake -B build/packages
```

---

## Contributing & Security

- Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.
- Report security concerns safely via [SECURITY.md](SECURITY.md).
- See what changed in [CHANGELOG.md](CHANGELOG.md).

## License

Licensed under the **GNU General Public License v3.0 (GPLv3)** — see [LICENSE](LICENSE).
