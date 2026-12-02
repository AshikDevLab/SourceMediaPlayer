---
trigger: always_on
description: Core C++20, Qt 6, libmpv, FFmpeg, performance, thread-safety, and cross-platform standards for SourceMedia.
---

# Architecture & Engineering Standards

## 1. Strict Layer Separation
Keep responsibilities strictly decoupled across layers:
- `src/engine/`: `libmpv` lifecycle, property/command bridge, and OpenGL `QQuickFramebufferObject` rendering surface.
- `src/media/`: `FFmpeg` background workers (thumbnail extraction, metadata inspection, lossless clip export).
- `src/library/`: Playlists, folder natural sorting, SQLite watch history, resume state, and bookmarks.
- `src/app/`: Application bootstrap, settings persistence, hotkey mapping, single-instance/CLI handling, and OS integration.
- `qml/`: Declarative UI only. Never call `libmpv` or `FFmpeg` C APIs directly from QML or leak engine/FFmpeg structs into UI layers.

## 2. Performance & Startup Budgets
- Target cold startup under **0.4 seconds** and minimal idle memory footprint.
- **Never block the Qt GUI thread** with filesystem scans, `FFmpeg` decoding, thumbnail generation, SQLite migrations/heavy queries, or network/stream resolution (`yt-dlp`). Offload all blocking or compute-heavy work to worker threads or `QThreadPool`.

## 3. `libmpv` Thread Safety & GPU Rendering
- Always marshal `mpv` event and property-change callbacks cleanly onto the Qt main/GUI thread (e.g., `QMetaObject::invokeMethod` with `Qt::QueuedConnection` or queued signals).
- Render video via `mpv_render_context` into Qt's OpenGL FBO (`QSGRendererInterface::OpenGL` / `QQuickFramebufferObject`). Never rely on native window handle (`wid`) embedding hacks that break on Wayland or prevent translucent QML overlays.

## 4. Cross-Platform Discipline
- Keep core C++20, Qt 6, and CMake code portable across **Linux (Wayland & X11), Windows, and macOS**.
- Isolate any OS-specific features (media keys / MPRIS / SMTC, file associations, frameless window resize/drag edge cases, taskbar progress) behind clean platform-abstraction interfaces.

## 5. C++20 Hygiene & RAII
- Wrap all C API handles (`mpv_handle`, `mpv_render_context`, `AVFormatContext`, `AVCodecContext`, `AVFrame`, `SwsContext`, `sqlite3`, etc.) in dedicated RAII smart pointers or wrapper classes—no manual raw cleanup paths.
- Use smart pointers, `const`-correctness, `[[nodiscard]]` where appropriate, and keep compiler warnings clean under `-Wall -Wextra`.
- Write unit tests under `tests/` for non-UI logic (playlist sorting, time formatting, history store, settings, media parsing).

## 6. Verification Rule
- Every code change must configure, compile cleanly, and pass `ctest --test-dir build --output-on-failure` (when tests exist) before reporting completion.
