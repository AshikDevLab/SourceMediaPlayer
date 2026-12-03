# SourceMediaPlayer

**SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) by **AisDevLab** is a cross-platform desktop flagship media player built with **C++20**, **Qt 6 (QML)**, **`libmpv`**, and **`FFmpeg`**. It combines MPV-grade playback quality, PotPlayer-class power features, and an Adaptive Cinema Glass UI.

## Current Status — Phase 3 Complete (v0.1.0 Universal Media Suite)
- **Adaptive Cinema Glass Frameless Window**: Seamless top/bottom cinema vignettes, 28 custom SVG ghost icons + brand app icon, native `startSystemMove()` / `startSystemResize()`, 1-click `Pin` (EWMH / Win32), `Mini-Player` (`Ctrl+M`), and remembered window geometry.
- **Desktop Integration & Persistence**: INI `SettingsStore` (volume, speed, studio presets/custom EQ, subtitles, playlist modes, window size), `QLocalServer` single-instance IPC (`--new-instance` opt-out), Linux **MPRIS2** D-Bus media-key integration, Freedesktop `.desktop` + MIME associations, AppStream metadata, and `CPack` packaging.
- **Audiophile Music Mode**: Automatic detection of audio-only streams (ignoring embedded cover-art streams), async FFmpeg embedded/folder album art with blurred ambient backdrop, audio format spec badge, subtle spectrum visualizer, **gapless playback**, and **ReplayGain** (`Off` / `Track` / `Album`).
- **Native Lossless Clip Trimmer (`Ctrl+E`) & Instant PNG Screenshots (`Ctrl+S`)**: Direct `libavformat` stream-copy remuxer integrated with A–B loop points, plus async deadlock-free PNG capture saved to `Pictures/SourceMediaPlayer`.
- **GPU-Accelerated Playback**: Direct `libmpv` OpenGL FBO rendering (`QQuickFramebufferObject` + `mpv_render_context`) with deterministic `renderReady` gating, GL context recovery, and hardware decoding.
- **Unified Pro Studio Drawer (`E`)**:
  - **Video Studio**: Color EQ (brightness, contrast, saturation, gamma, hue), aspect ratio, zoom, rotate/flip, deband, and bundled GLSL sharpening/detail shaders.
  - **Audio Studio**: 10-band equalizer (`31Hz–16kHz`) with presets, dynamic loudness normalization (`dynaudnorm`), ReplayGain mode, and audio delay sync.
  - **Dual Subtitles**: Simultaneous primary + secondary (`secondary-sid`) subtitles with live timing offset, scale, and vertical position controls.
- **Async FFmpeg Thumbnails & `Tab` Live Stats HUD**: Dedicated worker thread + `QQuickAsyncImageProvider` + request coalescing + LRU cache, plus on-demand live telemetry overlay.
- **Frame Stepping, A–B Loop & SQLite Auto-Resume**: `.`/`,` frame stepping, `R` A–B loop, `B` bookmarks, WAL-mode SQLite persistence, and async `QtConcurrent` folder playlist (`L`).
- **`Qt6::Test` + `CTest`**: 8 unit test suites covering engine types, controller bounds/gating, playlist scanning, SQLite history, FFmpeg thumbnail extraction, `lavfi` filter graphs, FFmpeg metadata/lossless clip export, settings persistence, single-instance IPC, and MPRIS2 lifecycle.

## Tech Stack
- **Language & Build**: C++20, CMake (3.24+), Ninja, CPack
- **UI**: Qt 6 (Core, Concurrent, DBus, Gui, Network, Quick, QuickControls2, QuickEffects, OpenGL)
- **Media Engine & Persistence**: `libmpv`, `FFmpeg` (`libavformat`, `libavcodec`, `libavutil`, `libswscale`), and `SQLite3`

## Building on Ubuntu (24.04 / 26.04)

Install dependencies:
```bash
sudo apt update && sudo apt install -y \
  qt6-base-dev qt6-declarative-dev qt6-wayland \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtquick-effects \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates \
  libgl-dev libmpv-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev \
  libsqlite3-dev libqt6sql6-sqlite
```

Configure, build, and run tests:
```bash
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Run the player:
```bash
./build/sourcemediaplayer [--wayland] [--new-instance] [optional-media-files-folder-or-url...]
```

Install locally or build a package (`.deb` / `.tar.gz`):
```bash
cmake --install build --prefix ~/.local
cpack --config build/CPackConfig.cmake -B build/packages
```

## License
Licensed under the **GNU General Public License v3.0 (GPLv3)** — see [LICENSE](LICENSE).
