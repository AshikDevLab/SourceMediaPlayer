# SourceMediaPlayer

**SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) by **AisDevLab** is a cross-platform desktop flagship media player built with **C++20**, **Qt 6 (QML)**, **`libmpv`**, and **`FFmpeg`**. It combines MPV-grade playback quality, PotPlayer-class power features, and an Adaptive Cinema Glass UI.

## Current Status — Milestone 1A (Core Engine & GPU Playback Proof)
- Direct `libmpv` OpenGL FBO rendering inside Qt Quick (`QQuickFramebufferObject` + `mpv_render_context`) for native Linux Wayland, X11, Windows, and macOS compatibility.
- Thread-safe event/property marshaling (`MpvController`) with C++20 RAII wrappers for all C handles.
- Minimal Adaptive Cinema Glass QML shell with drag-and-drop, Open File dialog, interactive seekbar, volume boost (0–200%), fullscreen, and keyboard/mouse shortcuts.
- `Qt6::Test` unit tests integrated with `CTest`.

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
