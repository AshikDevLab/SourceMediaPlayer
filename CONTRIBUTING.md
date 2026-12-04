# Contributing to SourceMediaPlayer

Thank you for helping improve **SourceMediaPlayer**! Every contribution is licensed under the **GPLv3** (see [LICENSE](LICENSE)).

## Architectural Guidelines

1. **Strict Layer Separation**:
   - `src/engine/`: `libmpv` lifecycle, OpenGL `QQuickFramebufferObject` rendering, and filter graph builders.
   - `src/media/`: Background `FFmpeg` / `yt-dlp` / HTTP subtitle workers.
   - `src/library/`: Playlists, library filename parsing, and SQLite persistence (`history.db`, `library.db`).
   - `src/app/`: Settings, hotkeys, single-instance IPC, window integration, and OS media keys (MPRIS2).
   - `qml/`: Strictly declarative Qt Quick UI — never call `libmpv`, `FFmpeg`, or `SQLite` C APIs directly from QML.
2. **Never Block the GUI Thread**: Keep filesystem scans, FFmpeg probes/exports, `yt-dlp` JSON inspection, and heavy SQLite work on worker threads, `QtConcurrent`, or async `QProcess`/`QNetworkAccessManager`.
3. **C++20 & RAII**: Wrap every C API resource (`mpv_handle`, `AVFormatContext`, `sqlite3`, etc.) in RAII guards or smart pointers, prefer `[[nodiscard]]`, and keep builds warning-free under `-Wall -Wextra -Wpedantic`.
4. **Cross-Platform Discipline**: Isolate Linux (`_NET_WM_STATE_ABOVE`, MPRIS2 D-Bus), Windows (Win32 topmost), and macOS platform differences cleanly so all 3 desktop builds stay green in CI.

## Submitting Changes

1. Fork and create a focused branch from `main`.
2. Build in Release/Debug and ensure all tests pass:
   ```bash
   cmake -B build -G Ninja
   cmake --build build
   ctest --test-dir build --output-on-failure
   ```
3. Add or update unit tests in `tests/` for new C++ logic.
4. Open a Pull Request describing the motivation, design choice, and verification results.
