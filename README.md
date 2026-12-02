# SourceMediaPlayer

**SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) by **AisDevLab** is a cross-platform desktop flagship media player built with **C++20**, **Qt 6 (QML)**, **`libmpv`**, and **`FFmpeg`**. It combines MPV-grade playback quality, PotPlayer-class power features, and an Adaptive Cinema Glass UI.

## Current Status — Milestone 1B (Daily-Driver MVP)
- **Adaptive Cinema Glass Frameless Window**: Auto-hiding translucent Title Bar + floating HUD pill with native Wayland/X11/Windows/macOS `startSystemMove()` / `startSystemResize()`, Always-on-Top (`T`), and Mini-Player mode (`Ctrl+M`).
- **GPU-Accelerated Playback**: Direct `libmpv` OpenGL FBO rendering (`QQuickFramebufferObject` + `mpv_render_context`) with deterministic `renderReady` gating and zero-copy hardware decoding.
- **Smart Auto-Loading Playlist Drawer (`L`)**: Non-blocking `QtConcurrent` folder scanning, natural episode sorting (`QCollator`), instant filter, shuffle, repeat (`Off` / `All` / `1`), and auto-advance.
- **Pro Daily-Driver Controls**: Chapter ticks & chapter hover tooltips on the seekbar, audio/subtitle track switchers (`A` / `S`), drag-and-drop external subtitles, playback speed (`0.25x–4.0x`), 0–200% volume boost, and Open File / Folder / URL (`yt-dlp`).
- **`Qt6::Test` + `CTest`**: Unit-tested engine types, controller bounds/gating, natural folder scanning, and async playlist logic.

## Tech Stack
- **Language & Build**: C++20, CMake (3.24+), Ninja
- **UI**: Qt 6 (Core, Gui, Quick, QuickControls2, OpenGL)
- **Media Engine**: `libmpv` (plus `FFmpeg` & `SQLite` in upcoming milestones)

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
