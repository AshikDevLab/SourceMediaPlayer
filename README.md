# SourceMediaPlayer

**SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) by **AisDevLab** is a cross-platform desktop flagship media player built with **C++20**, **Qt 6 (QML)**, **`libmpv`**, and **`FFmpeg`**. It combines MPV-grade playback quality, PotPlayer-class power features, and an Adaptive Cinema Glass UI.

## Current Status — Milestone 2A (PotPlayer-Class Pro Features)
- **Adaptive Cinema Glass Frameless Window**: Auto-hiding translucent Title Bar + floating HUD pill with native Wayland/X11/Windows/macOS `startSystemMove()` / `startSystemResize()`, Always-on-Top (`T`), and Mini-Player mode (`Ctrl+M`).
- **GPU-Accelerated Playback**: Direct `libmpv` OpenGL FBO rendering (`QQuickFramebufferObject` + `mpv_render_context`) with deterministic `renderReady` gating and zero-copy hardware decoding.
- **Async FFmpeg Hover Thumbnails**: Dedicated worker thread + `QQuickAsyncImageProvider` + request coalescing + LRU cache for instant seekbar frame previews.
- **PotPlayer-Style `Tab` Live Stats HUD**: On-demand live video/audio codec, FPS, bitrate, `hwdec`, pixel format/HDR primaries, dropped frames, A-V sync, and cache telemetry.
- **Frame Stepping, A–B Loop & Bookmarks**: `.`/`,` frame stepping, `R` / `Shift+A` / `Shift+B` A–B loop with seekbar range highlight, and `B` timestamped bookmarks.
- **SQLite Auto-Resume & Smart Playlist (`L`)**: Persistent SQLite resume positions + bookmarks, non-blocking `QtConcurrent` folder scanning, natural sorting (`QCollator`), tracks (`A`/`S`), and `yt-dlp` streams (`Ctrl+U`).
- **`Qt6::Test` + `CTest`**: 5 unit test suites covering engine types, controller clamping/gating, playlist scanning, SQLite persistence, and FFmpeg thumbnail extraction.

## Tech Stack
- **Language & Build**: C++20, CMake (3.24+), Ninja
- **UI**: Qt 6 (Core, Concurrent, Gui, Quick, QuickControls2, OpenGL)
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
./build/sourcemediaplayer [optional-media-file-or-url]
```

## License
Licensed under the **GNU General Public License v3.0 (GPLv3)** — see [LICENSE](LICENSE).
