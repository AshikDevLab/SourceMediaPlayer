# SourceMediaPlayer — Technical Interview Q&A Guide

A living engineering study guide grounded directly in the **SourceMediaPlayer** (`org.aisdevlab.SourceMediaPlayer`) codebase. Every Q&A explains the real architectural and C++/Qt/`libmpv` decisions implemented in each milestone.

---

## Milestone 1A — Core Engine & GPU Playback Proof

### 1. Why use `QQuickFramebufferObject` + `mpv_render_context` instead of passing a native window handle (`wid`) to `libmpv`?

- **Concise Answer (20–30s)**:
  > Embedding `libmpv` via a native window handle (`wid`) lets `mpv` hijack a child OS window, which breaks on Linux Wayland subsurfaces and blocks translucent Qt overlays like frosted-glass HUDs. Instead, we configure Qt Quick to use OpenGL and pass an offscreen `QOpenGLFramebufferObject` to `mpv_render_context`. `libmpv` renders decoded frames straight into that GPU texture, and Qt composites our QML controls cleanly on top with zero CPU readback across Linux, Windows, and macOS.

- **Deep-Dive & Trade-offs**:
  - **`wid` embedding (rejected)**: Forces `libmpv` to manage its own video output (`vo=gpu` child surface). On Wayland, reparenting arbitrary native subsurfaces is restricted/fragile, and native child windows always punch above or fight translucent QML overlays (`Rectangle` / `MultiEffect`), causing z-order glitches and resize flicker.
  - **OpenGL FBO rendering (chosen)**: We call `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)` in `src/main.cpp` and implement `smp::VideoSurface` (`QQuickFramebufferObject`) + `VideoRenderer` in `src/engine/VideoSurface.cpp`. `mpv` receives `vo="libmpv"` and renders directly into the FBO handle via `mpv_render_context_render()`.
  - **Trade-off**: Requires Qt Quick to use its OpenGL RHI backend rather than Vulkan/Metal/D3D11 RHI directly, which is a proven, portable choice because `libmpv`'s `render_gl` API is mature across Wayland, X11, Windows, and macOS.

- **Relevant Files & Concepts**:
  - [`src/main.cpp`](../src/main.cpp), [`src/engine/VideoSurface.hpp`](../src/engine/VideoSurface.hpp), [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp)
  - Concepts: `QSGRendererInterface::OpenGL`, `QQuickFramebufferObject::Renderer`, `mpv_render_context`, Wayland surface compositing.

---

### 2. How is thread safety maintained across `libmpv` threads, the Qt GUI thread, and the Qt Quick OpenGL render thread (including shutdown)?

- **Concise Answer (20–30s)**:
  > We deal with three separate threads: `libmpv`'s internal playback/demuxer threads, the Qt GUI thread owning `MpvController`, and Qt Quick's OpenGL render thread owning `VideoRenderer`. `libmpv` never touches Qt UI objects directly; it fires lightweight C callbacks (`onMpvWakeup` and `onMpvRenderUpdate`) that post queued invocations (`Qt::QueuedConnection`) back onto Qt's event loop. And during shutdown, `main.cpp` constructs `MpvController` before `QQmlApplicationEngine` so QML's `mpv_render_context` is destroyed before `mpv_handle`.

- **Deep-Dive & Trade-offs**:
  - **Event & Property Marshaling**: `MpvController` registers `mpv_set_wakeup_callback(m_mpv.get(), &MpvController::onMpvWakeup, this)`. When `mpv` has events/property changes, `onMpvWakeup` runs on an `mpv` thread and immediately queues `MpvController::processEvents()` onto the Qt GUI thread with `Qt::QueuedConnection`. `processEvents()` drains `mpv_wait_event(..., 0)` non-blockingly and emits `Q_PROPERTY` signals safely on the GUI thread.
  - **Render Thread Isolation**: `VideoRenderer` lives exclusively on Qt's scene-graph render thread. `synchronize(QQuickFramebufferObject *)` runs at the thread-safe sync barrier where the GUI thread is blocked, safely copying `mpv_handle *` and native display pointers into `VideoRenderer`. `mpv_render_context` is lazily created and rendered only when `QOpenGLContext::currentContext()` is active on the render thread.
  - **Safe Teardown Order**: C++ destroys stack objects in reverse declaration order. By declaring `smp::MpvController mpvController;` *before* `QQmlApplicationEngine engine;` in `src/main.cpp`, `engine` tears down `VideoSurface` and `VideoRenderer` (calling `mpv_render_context_set_update_callback(nullptr)` + `mpv_render_context_free`) *before* `~MpvController()` detaches its wakeup callback and calls `mpv_terminate_destroy()`.

- **Relevant Files & Concepts**:
  - [`src/main.cpp`](../src/main.cpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp)
  - Concepts: `Qt::QueuedConnection`, `mpv_set_wakeup_callback`, `QQuickFramebufferObject::synchronize`, reverse stack destruction order.

---

### 3. Why wrap `mpv_handle` and `mpv_render_context` in custom C++20 RAII smart pointers instead of calling `mpv_terminate_destroy` / `mpv_render_context_free` manually?

- **Concise Answer (20–30s)**:
  > C API handles like `mpv_handle*` and `mpv_render_context*` have paired teardown functions (`mpv_terminate_destroy` and `mpv_render_context_free`) that are easy to leak on early returns, failed initialization, or exceptions. Wrapping them in `std::unique_ptr` with zero-overhead custom deleter structs (`MpvHandlePtr` and `MpvRenderContextPtr`) makes ownership explicit, non-copyable, move-safe, and leak-proof.

- **Deep-Dive & Trade-offs**:
  - In [`src/engine/MpvTypes.hpp`](../src/engine/MpvTypes.hpp), `MpvHandleDeleter` and `MpvRenderContextDeleter` are empty stateless functors (`sizeof(MpvHandlePtr) == sizeof(void*)`, zero heap or runtime overhead compared to raw pointers).
  - If `mpv_initialize()` fails in `MpvController`'s constructor, `m_mpv.reset()` destroys the handle cleanly with one call, and we still explicitly clear `mpv_set_wakeup_callback` / `mpv_render_context_set_update_callback` before resetting so no background callback races destruction.
  - **Alternative considered**: `std::shared_ptr` with a custom deleter—rejected because it adds unnecessary atomic reference-counting and hides single ownership; `unique_ptr` enforces clear ownership boundaries.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvTypes.hpp`](../src/engine/MpvTypes.hpp), [`tests/test_mpv_types.cpp`](../tests/test_mpv_types.cpp)
  - Concepts: C++20 RAII, zero-overhead `std::unique_ptr` custom deleters, move semantics.

---

### 4. Why is `std::setlocale(LC_NUMERIC, "C")` called right after `QGuiApplication`, and why pass `MPV_RENDER_PARAM_WL_DISPLAY` / `MPV_RENDER_PARAM_X11_DISPLAY`?

- **Concise Answer (20–30s)**:
  > Two subtle Linux/desktop integration requirements: first, `QGuiApplication` initializes the OS locale—if the user's locale uses commas for decimals (like German or French), `libmpv`'s internal parser breaks unless we reset `LC_NUMERIC` to `"C"` immediately after `QGuiApplication` is constructed. Second, on Linux EGL (Wayland or X11), `libmpv` needs the native `wl_display*` or `Display*` pointer inside `mpv_render_context_create()` to enable zero-copy VA-API GPU hardware decoding.

- **Deep-Dive & Trade-offs**:
  - **`LC_NUMERIC`**: `libmpv` explicitly aborts or misparses floating-point options/timestamps if `LC_NUMERIC` is not `"C"`. Calling `std::setlocale(LC_NUMERIC, "C")` *before* `QGuiApplication` gets overwritten by Qt's constructor, so placing it immediately *after* `QGuiApplication app(argc, argv);` is essential.
  - **Native Display Interop**: In `MpvController::captureNativeDisplay()`, we query Qt 6's `QNativeInterface::QWaylandApplication` and `QNativeInterface::QX11Application` cleanly on the GUI thread, storing `MPV_RENDER_PARAM_WL_DISPLAY` or `MPV_RENDER_PARAM_X11_DISPLAY` so `VideoRenderer::ensureRenderContext()` can pass it into `mpv_render_context_create()`. On Windows, macOS, or Qt `offscreen` test platforms, it falls back cleanly to `MPV_RENDER_PARAM_INVALID` (omitted).

- **Relevant Files & Concepts**:
  - [`src/main.cpp`](../src/main.cpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp)
  - Concepts: `LC_NUMERIC`, Qt 6 `QNativeInterface`, Linux Wayland/X11 VA-API EGL zero-copy interop.

---

### 5. Why pass `MPV_RENDER_PARAM_FLIP_Y = 0` and call `QQuickOpenGLUtils::resetOpenGLState()` inside `VideoRenderer::render()`?

- **Concise Answer (20–30s)**:
  > Because `QQuickFramebufferObject` renders into an offscreen FBO texture rather than the default window backbuffer, `libmpv` already writes textures in the orientation Qt Quick expects when `MPV_RENDER_PARAM_FLIP_Y` is `0` (with default `mirrorVertically() == false`). And because `libmpv` modifies OpenGL state (viewport, blend state, active FBO/programs) while drawing the frame, calling `QQuickOpenGLUtils::resetOpenGLState()` right afterward restores Qt Quick's expected GL state so QML overlays render without visual corruption.

- **Deep-Dive & Trade-offs**:
  - `MPV_RENDER_PARAM_FLIP_Y = 1` is only needed when rendering to OpenGL's default framebuffer `0`, which uses bottom-left origin coordinates. Rendering upside-down or double-flipping via `setMirrorVertically(true)` + `flipY = 1` is unnecessary; `flipY = 0` keeps coordinates aligned cleanly.
  - Skipping `QQuickOpenGLUtils::resetOpenGLState()` can cause missing QML text, broken alpha blending, or clipped HUD elements after `libmpv` draws a video frame.

- **Relevant Files & Concepts**:
  - [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp)
  - Concepts: OpenGL FBO coordinate conventions, Qt Quick RHI/OpenGL state isolation.

---

### 6. How did we diagnose and fix the startup race where audio played while video rendered black on CLI launch?

- **Concise Answer (20–30s)**:
  > Calling `mpv_command("loadfile")` from `main()` before `app.exec()` started Qt Quick's render thread caused `libmpv` (`vo=libmpv`) to initialize video before `mpv_render_context_create()` had run inside `VideoSurface`'s OpenGL thread—so `libmpv` disabled video output and played audio only. Instead of a fragile fixed timer delay, we added a deterministic `renderReady` handshake: `openMedia()` queues media until `VideoRenderer::ensureRenderContext()` creates `mpv_render_context` and notifies `MpvController` via `Qt::QueuedConnection`, and we forward `MPV_EVENT_LOG_MESSAGE` warnings so GPU/codec diagnostics are always observable.

- **Deep-Dive & Trade-offs**:
  - **Root Cause**: Per `libmpv`'s `render.h`, video initialization fails if `mpv_render_context_create()` has not run before playback begins. Qt Quick only creates the OpenGL context and calls `QQuickFramebufferObject::Renderer::createFramebufferObject()` / `render()` once the event loop starts rendering the first frame (~170ms on our GTX 1650).
  - **Fixed `QTimer` delay (rejected)**: A `200ms` timer is a guess—it fails on slower GPUs/VMs and wastes time on faster machines.
  - **Deterministic `renderReady` Gate (chosen)**: `MpvController` starts with `m_renderReady = false` and stores any pre-GL `openMedia()` request in `m_pendingMedia`. Inside `VideoRenderer::ensureRenderContext()`, immediately after `mpv_render_context_create()` succeeds, it posts `MpvController::notifyRenderContextReady()` with `Qt::QueuedConnection`, which sets `m_renderReady = true` and dispatches `startPlayback()` for the queued file at the earliest valid moment.
  - **Observability**: Calling `mpv_request_log_messages(m_mpv.get(), "warn")` and handling `MPV_EVENT_LOG_MESSAGE` in `processEvents()` prevents `libmpv` VO/hwdec warnings from failing silently.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.hpp`](../src/engine/MpvController.hpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp), [`tests/test_mpv_controller.cpp`](../tests/test_mpv_controller.cpp)
  - Concepts: Cross-thread initialization barriers, deterministic handshakes vs. arbitrary timers, `MPV_EVENT_LOG_MESSAGE`.

---

## Milestone 1B — Daily-Driver MVP (Frameless Wayland UX, Tracks, Chapters & Async Playlist)

### 7. Why use Qt 6's `startSystemMove()` and `startSystemResize()` for the frameless window instead of updating `window.x` / `window.y` / `window.width` manually in QML?

- **Concise Answer (20–30s)**:
  > On Linux Wayland, applications cannot move or position their own top-level windows directly—the compositor owns global window coordinates for security. Instead of manual mouse-delta math (`window.x += dx`), our frameless `TitleBar` and 8 edge/corner `ResizeEdge` handles delegate straight to Qt's `startSystemMove()` and `startSystemResize(edges)`. The OS compositor/window manager handles dragging, resizing, aero/edge snapping, and HiDPI scaling natively across Wayland, X11, Windows, and macOS.

- **Deep-Dive & Trade-offs**:
  - **Manual delta positioning (rejected)**: Works inconsistently on X11/Windows, breaks completely on Wayland, lags during fast pointer motion, and loses OS edge-snap / tiling features.
  - **Native `DragHandler` + `TapHandler` + `startSystemMove()` (chosen)**: In `qml/controls/TitleBar.qml`, `DragHandler` triggers `targetWindow.startSystemMove()` only when an actual drag begins, while `TapHandler` handles `onDoubleTapped` to maximize/restore—so double-clicking the title bar never conflicts with window dragging. In `qml/Main.qml`, 8 thin `ResizeEdge` `MouseArea`s call `startSystemResize()` on edges/corners and disable themselves when maximized or fullscreen.

- **Relevant Files & Concepts**:
  - [`qml/controls/TitleBar.qml`](../qml/controls/TitleBar.qml), [`qml/Main.qml`](../qml/Main.qml)
  - Concepts: Wayland client-side decorations (CSD), `QWindow::startSystemMove()`, `QWindow::startSystemResize()`, Qt Input Handlers (`DragHandler` / `TapHandler`).

---

### 8. How does auto-loading sibling files in a folder work without blocking startup or lagging the Qt GUI thread?

- **Concise Answer (20–30s)**:
  > When the user opens a file—even on a slow external HDD or NAS—`PlaylistModel::openFromPath()` immediately populates a 1-item playlist and emits `playRequested()` so video starts in zero milliseconds. Simultaneously, it launches `MediaScanner::scanDirectory()` on Qt's thread pool via `QtConcurrent::run` with a monotonic generation counter (`m_scanGeneration`). When the background scan finishes, if the generation still matches, it replaces the model with the full sorted folder and preserves the active item index without interrupting playback.

- **Deep-Dive & Trade-offs**:
  - **Synchronous `QDir` scan on GUI thread (rejected)**: Stalls window creation and violates our `< 0.4s` cold-startup budget on large media folders or spinning HDDs.
  - **`QAbstractListModel` + `QtConcurrent` + Generation Token (chosen)**: `PlaylistModel` owns per-scan `QFutureWatcher<QStringList>` instances keyed by `m_scanGeneration`. Rapidly opening another file, folder, or calling `clear()` increments `m_scanGeneration`, so stale background results are safely discarded on arrival without blocking the GUI thread waiting for old I/O. And exposing the list through `QAbstractListModel` lets QML's `ListView` virtualize thousands of items smoothly.

- **Relevant Files & Concepts**:
  - [`src/library/PlaylistModel.hpp`](../src/library/PlaylistModel.hpp), [`src/library/PlaylistModel.cpp`](../src/library/PlaylistModel.cpp), [`tests/test_playlist_model.cpp`](../tests/test_playlist_model.cpp)
  - Concepts: `QAbstractListModel`, `QtConcurrent::run`, `QFutureWatcher`, monotonic generation tokens for stale async cancellation.

---

### 9. Why sort playlist directories with `QCollator` (`setNumericMode(true)`) instead of standard lexicographical `QString::operator<`?

- **Concise Answer (20–30s)**:
  > Standard ASCII/lexicographical sorting puts `"Episode 10.mkv"` before `"Episode 2.mkv"` because `'1' < '2'`. Enabling numeric collation via `QCollator::setNumericMode(true)` with case-insensitive comparison compares embedded numbers by numeric value while respecting locale-aware text ordering, so TV series and numbered music tracks always play in true human order (`E01`, `E2`, `E10`).

- **Deep-Dive & Trade-offs**:
  - Hand-rolled regex/substring parsers break on mixed prefixes (`S04E2` vs `S04E10` vs `1080p x265`) or Unicode titles. `QCollator` uses ICU / OS collation tables efficiently in `MediaScanner::scanDirectory()` and is verified directly in `tests/test_playlist_model.cpp`.

- **Relevant Files & Concepts**:
  - [`src/library/MediaScanner.cpp`](../src/library/MediaScanner.cpp), [`tests/test_playlist_model.cpp`](../tests/test_playlist_model.cpp)
  - Concepts: Natural sorting, `QCollator::setNumericMode(true)`, locale-aware string collation.

---

### 10. How does `MpvController` safely parse structured properties like `track-list` and `chapter-list` from `libmpv`?

- **Concise Answer (20–30s)**:
  > `libmpv` exposes hierarchical properties like `track-list` and `chapter-list` as `MPV_FORMAT_NODE` trees (`mpv_node_list` arrays and maps) allocated by `mpv` on the heap. We wrap the stack `mpv_node` inside a non-copyable RAII guard (`MpvNodeGuard`) whose destructor always calls `mpv_free_node_contents(&node)`, then convert the validated fields into clean `QVariantList` / `QVariantMap` models for QML so C structs never leak into the UI layer.

- **Deep-Dive & Trade-offs**:
  - We observe `track-list` and `chapter-list` with `MPV_FORMAT_NONE` (lightweight change notifications) plus `MPV_EVENT_FILE_LOADED`, then pull the full `MPV_FORMAT_NODE` tree on the Qt GUI thread only when changed.
  - Because `MpvNodeGuard` zero-initializes `mpv_node` (`MPV_FORMAT_NONE`), its destructor is exception- and early-return-safe even if `mpv_get_property` fails.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvTypes.hpp`](../src/engine/MpvTypes.hpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp)
  - Concepts: `MPV_FORMAT_NODE`, `mpv_free_node_contents`, C++20 RAII scope guards, C-to-QML boundary isolation.

---

## Milestone 2A — FFmpeg Thumbnails, `Tab` Stats HUD, Pro Controls & SQLite Persistence

### 11. How do seekbar hover thumbnails stay snappy during rapid mouse scrubbing without blocking playback or the Qt GUI thread?

- **Concise Answer (20–30s)**:
  > Our `ThumbnailProvider` (`QQuickAsyncImageProvider`) runs a single dedicated FFmpeg worker thread behind an 80-entry LRU cache and uses **request coalescing**. When the user scrubs rapidly across the seekbar, any queued-but-unstarted thumbnail request is immediately superseded and canceled so FFmpeg never builds a decode backlog—it always decodes only the latest cursor timestamp using `AVSEEK_FLAG_BACKWARD` and a reused demuxer/decoder session (`ThumbnailExtractor`).

- **Deep-Dive & Trade-offs**:
  - **Spawning `QThreadPool` tasks per hover pixel (rejected)**: Scrubbing 500px across a 4K HEVC MKV would flood all CPU cores with parallel `avformat_open_input` + decoder allocations, hurting playback smoothness.
  - **Single worker + Coalescing + Session Reuse (chosen)**:
    - QML snaps hover timestamps to 2-second buckets (`Math.floor(hoverSeconds / 2.0) * 2`) with `asynchronous: true` and `cache: false` (since `ThumbnailProvider` manages its own bounded LRU `QCache`!).
    - `ThumbnailProvider::requestImageResponse()` checks the LRU cache first; on miss, `std::exchange(m_pending, req)` replaces any unstarted pending request and finishes the old `ThumbnailResponse` immediately.
    - `ThumbnailExtractor` keeps the active `AVFormatContext`, `AVCodecContext`, and `SwsContext` open while scrubbing within the same file, seeking backward to the nearest keyframe (`AVSEEK_FLAG_BACKWARD`) and decoding straight into `QImage::Format_RGBA8888`.
    - Shared `std::shared_ptr<ResponseState>` guarded by `std::mutex` prevents any use-after-free if Qt Quick destroys a `ThumbnailResponse` mid-decode.

- **Relevant Files & Concepts**:
  - [`src/media/FfmpegTypes.hpp`](../src/media/FfmpegTypes.hpp), [`src/media/ThumbnailExtractor.hpp`](../src/media/ThumbnailExtractor.hpp), [`src/media/ThumbnailExtractor.cpp`](../src/media/ThumbnailExtractor.cpp), [`src/media/ThumbnailProvider.cpp`](../src/media/ThumbnailProvider.cpp)
  - Concepts: `QQuickAsyncImageProvider`, request coalescing / latest-wins queue, `AVSEEK_FLAG_BACKWARD`, C++20 RAII for FFmpeg handles.

---

### 12. Why query PotPlayer-style `StatsHud` telemetry on demand instead of observing 18 `mpv` properties continuously?

- **Concise Answer (20–30s)**:
  > Observing properties like bitrate, dropped frames, and A–V sync continuously wakes up the Qt GUI event loop every frame even when the user isn't looking at diagnostics. Instead, `StatsHud.qml` runs a `500ms` timer **only while `visible && mpvController.hasMedia`**, calling `MpvController::queryPlaybackStats()` on demand—giving zero runtime overhead during normal cinema viewing.

- **Deep-Dive & Trade-offs**:
  - Inside `queryPlaybackStats()`, all `mpv_get_property(..., MPV_FORMAT_STRING, &raw)` heap strings are wrapped in `std::unique_ptr<char, decltype(&mpv_free)>` so strings are automatically freed via `mpv_free()` on every path.
  - Only essential transport/UI properties (`time-pos`, `pause`, `ab-loop-a/b`, etc.) stay observed continuously.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`qml/overlays/StatsHud.qml`](../qml/overlays/StatsHud.qml)
  - Concepts: Pull-on-demand telemetry vs. continuous observation, `mpv_free` RAII cleanup.

---

### 13. How does `HistoryStore` guarantee safe SQLite persistence, clean auto-resume UX, and zero SQL injection?

- **Concise Answer (20–30s)**:
  > `HistoryStore` wraps raw `sqlite3*` and `sqlite3_stmt*` handles in C++20 `std::unique_ptr` RAII deleters (`sqlite3_close_v2` / `sqlite3_finalize`), uses `WAL` mode (`journal_mode=WAL`, `synchronous=NORMAL`) for fast non-stalling writes, and binds every parameter via `sqlite3_prepare_v2` + `sqlite3_bind_*`. For auto-resume UX, positions under 5 seconds or at >=96% completion reset to `0.0` so finished episodes always start fresh.

- **Deep-Dive & Trade-offs**:
  - **Direct C `sqlite3` RAII wrapper vs. `QSqlDatabase` (chosen)**: `QSqlDatabase` connections are thread-affine and awkward to manage across unit tests or background queries; direct `sqlite3` with `std::mutex` and RAII `SqliteDbPtr`/`SqliteStmtPtr` gives deterministic lifetimes, clean `:memory:` unit testing, and zero connection-name boilerplate.
  - **Lifecycle Flushing in QML**: `Main.qml` tracks `trackedPath` / `trackedPos` / `trackedDur` and flushes progress on pause, periodic 5s timer, track switch (`onCurrentPathChanged`), `onMediaFinished`, and window close (`onClosing`).

- **Relevant Files & Concepts**:
  - [`src/library/HistoryStore.hpp`](../src/library/HistoryStore.hpp), [`src/library/HistoryStore.cpp`](../src/library/HistoryStore.cpp), [`tests/test_history_store.cpp`](../tests/test_history_store.cpp)
  - Concepts: SQLite WAL mode, prepared statement parameter binding, C++20 RAII for `sqlite3`/`sqlite3_stmt`.

---

### 14. Why does `ThumbnailProvider` disable QML's internal `Image.cache` (`cache: false`) while maintaining its own `QCache`?

- **Concise Answer (20–30s)**:
  > Qt Quick's built-in `QPixmapCache` caches every unique URL indefinitely in global UI memory without knowing our media player's scrubbing access pattern. Setting `cache: false` on the QML `Image` delegates caching exclusively to `ThumbnailProvider`'s bounded 80-item LRU `QCache`, capping memory usage tightly even if the user scrubs through dozens of 4K movies in one session.

- **Deep-Dive & Trade-offs**:
  - Because `ThumbnailProvider` checks `m_cache` synchronously inside `requestImageResponse()` before waking the worker thread, revisiting a recent 2-second bucket still returns instantaneously with zero redundant FFmpeg decoding.

- **Relevant Files & Concepts**:
  - [`qml/controls/PlayerHud.qml`](../qml/controls/PlayerHud.qml), [`src/media/ThumbnailProvider.cpp`](../src/media/ThumbnailProvider.cpp)
  - Concepts: Bounded LRU cache, avoiding double-caching across QML and C++ image providers.

---

### 15. Why did toggling `Qt.WindowStaysOnTopHint` turn the `libmpv` video black, and how did `WindowController` + GL recovery solve it across Wayland, X11, Windows, and macOS?

- **Concise Answer (20–30s)**:
  > Mutating `Window.flags` at runtime forces Qt to destroy and recreate the native window and OpenGL context, which frees `mpv_render_context` mid-playback and permanently disables `vo=libmpv` video output while audio keeps running. We fixed this in two layers: `WindowController` toggles Always-on-Top in-place via native window-manager messages (EWMH `_NET_WM_STATE_ABOVE` on X11/XWayland, `SetWindowPos` on Windows) without touching `QWindow::flags`, and `MpvController` + `VideoSurface` automatically re-initialize `vid` if any OpenGL context teardown ever occurs.

- **Deep-Dive & Trade-offs**:
  - **Root Cause**: Per `libmpv`'s `render.h`, freeing `mpv_render_context` while a VO is active disables video until `vid` is re-initialized. Native Wayland (`xdg-shell`) also forbids programmatic Always-on-Top, whereas XWayland (`xcb`) allows GNOME's `mutter` compositor to honor `_NET_WM_STATE_ABOVE` cleanly (the same reason VLC works on Ubuntu GNOME).
  - **Two-Layer Defense**:
    1. **Zero-teardown `WindowController`**: On Linux desktops with `DISPLAY` (unless `--wayland` is passed), `main.cpp` selects `xcb` so `WindowController::setAlwaysOnTop()` sends an EWMH `_NET_WM_STATE_ABOVE` `XSendEvent` directly to the root window with zero GL context loss. On Windows it uses `SetWindowPos(HWND_TOPMOST/HWND_NOTOPMOST)`.
    2. **Automatic GL Recovery**: Whenever `VideoRenderer::releaseRenderContext()` fires while media is loaded, it notifies `MpvController::notifyRenderContextReleased()`, setting `m_needsVideoReinit = true`. Once the new GL context calls `notifyRenderContextReady()`, `MpvController` cycles `vid` (`"no"` → saved `vid`) so video immediately resumes rendering.

- **Relevant Files & Concepts**:
  - [`src/app/WindowController.hpp`](../src/app/WindowController.hpp), [`src/app/WindowController.cpp`](../src/app/WindowController.cpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/engine/VideoSurface.cpp`](../src/engine/VideoSurface.cpp), [`src/main.cpp`](../src/main.cpp)
  - Concepts: `QWindow::flags` GL context lifecycle, X11 EWMH `_NET_WM_STATE_ABOVE`, Win32 `SetWindowPos`, `libmpv` `vid` re-initialization.

---

## Milestone 2B — Video Studio, Audio Studio (10-Band EQ) & Dual Subtitles

### 16. How does `FilterBuilder` deliver a 10-band equalizer and loudness normalization with zero CPU overhead when flat?

- **Concise Answer (20–30s)**:
  > Instead of keeping 10 FFmpeg `equalizer` nodes permanently inserted into the audio pipeline at `0.0 dB`, our pure C++ `FilterBuilder::buildAudioFilterGraph()` omits any band whose gain is under `0.05 dB` and returns an empty filter string when all bands are flat and loudness normalization is off. Only active non-zero filters are composed into a `lavfi=[...]` graph for `libmpv`'s `af` property—giving true zero-overhead pass-through audio by default.

- **Deep-Dive & Trade-offs**:
  - Keeping `FilterBuilder` as a pure Qt-free-of-`mpv` C++ helper in `src/engine/FilterBuilder.cpp` allows deterministic unit testing (`tests/test_filter_builder.cpp`) of clamping (`[-12, +12]` dB), formatting, preset curves, and `hflip`/`vflip` video filter graphs without needing live audio hardware.
  - Using `equalizer=f=<freq>:t=q:w=1.4:g=<gain>` and `dynaudnorm=f=150:g=15` inside `lavfi=[...]` leverages the exact FFmpeg 8 DSP kernels compiled into `libmpv`.

- **Relevant Files & Concepts**:
  - [`src/engine/FilterBuilder.hpp`](../src/engine/FilterBuilder.hpp), [`src/engine/FilterBuilder.cpp`](../src/engine/FilterBuilder.cpp), [`tests/test_filter_builder.cpp`](../tests/test_filter_builder.cpp)
  - Concepts: Zero-overhead bypass, FFmpeg `lavfi` filter graphs, parametric peaking EQ, `dynaudnorm`.

---

### 17. Why materialize bundled GLSL shaders from Qt resources to `QStandardPaths::CacheLocation` instead of passing `qrc:/...` directly to `libmpv`?

- **Concise Answer (20–30s)**:
  > `libmpv` reads `glsl-shaders` paths using native OS file I/O (`fopen`), which cannot understand Qt's virtual `qrc:/` resource scheme. Keeping `.glsl` files bundled in Qt resources guarantees zero missing-file packaging bugs on Linux/Windows/macOS, and `MpvController::materializeShader()` extracts the selected preset cleanly to the app's cache directory on demand so `libmpv` loads a real local filesystem path.

- **Deep-Dive & Trade-offs**:
  - Both bundled shaders (`cinema_sharpen.glsl` and `vivid_detail.glsl`) use `//!HOOK MAIN` + `//!BIND HOOKED` with explicit neighborhood clamping (`clamp(..., minN, maxN)`) to prevent haloing/ringing, and explicit floating-point literals (`0.0`, `1.0`) for strict OpenGL ES 3.2 compatibility.

- **Relevant Files & Concepts**:
  - [`resources/shaders/cinema_sharpen.glsl`](../resources/shaders/cinema_sharpen.glsl), [`resources/shaders/vivid_detail.glsl`](../resources/shaders/vivid_detail.glsl), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp)
  - Concepts: `mpv` `//!HOOK` user shaders, Qt resource materialization, anti-ringing contrast-adaptive sharpening.

---

### 18. How does SourceMediaPlayer support simultaneous dual subtitles without custom subtitle rendering code?

- **Concise Answer (20–30s)**:
  > `libmpv` natively supports a second subtitle stream via the `secondary-sid` property rendered at the top of the video frame via `libass`, while the primary `sid` renders at the bottom. `MpvController` observes both `sid` and `secondary-sid` and exposes both alongside `sub-delay`, `sub-scale`, and `sub-pos` inside the Subtitle Studio tab—giving PotPlayer-class dual-language playback with full ASS/SSA fidelity.

- **Deep-Dive & Trade-offs**:
  - **Custom Qt subtitle text painter (rejected)**: Fails on styled ASS/SSA karaoke/typesetting and causes frame-sync drift relative to `libmpv` video frames.
  - **`libmpv` `sid` + `secondary-sid` (chosen)**: Frame-exact synchronization, hardware-composited directly into the FBO texture, and supports both embedded MKV tracks and drag-and-drop external `.srt`/`.ass` files.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`qml/panels/StudioDrawer.qml`](../qml/panels/StudioDrawer.qml)
  - Concepts: Dual subtitles (`secondary-sid`), `libass` FBO compositing, live subtitle sync.

---

## Milestone 3A — Audiophile Music Mode, Lossless Clip Trimmer & Screenshots

### 19. How does SourceMediaPlayer distinguish an audio-only track with embedded cover art from a real video file?

- **Concise Answer (20–30s)**:
  > Containers like FLAC, MP3, and M4A often embed cover artwork as a single-frame MJPEG/PNG stream labeled with type `video`. Checking `vid > 0` alone would wrongly treat albums as videos. Instead, both `MpvController::refreshTrackList()` (via `mpv`'s `albumart` flag) and `MediaInspector::inspect()` (via FFmpeg's `AV_DISPOSITION_ATTACHED_PIC`) filter out attached-picture streams so Music Mode engages accurately and switches seamlessly back to Video Mode on the next video in a mixed playlist.

- **Deep-Dive & Trade-offs**:
  - **File-extension whitelist alone (rejected)**: Fails on `.mp4`/`.mkv`/`.webm` audio-only podcasts and remote streams without extensions.
  - **Stream-disposition inspection (chosen)**: Works regardless of container extension, preserves embedded art for `AlbumArtProvider` (`image://albumart/cover?path=...` on a coalescing async worker thread), and keeps playback 100% non-blocking with gapless transition (`gapless-audio=yes`) and ReplayGain normalization (`no` / `track` / `album`).

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/media/MediaInspector.cpp`](../src/media/MediaInspector.cpp), [`src/media/AlbumArtProvider.cpp`](../src/media/AlbumArtProvider.cpp), [`qml/overlays/MusicView.qml`](../qml/overlays/MusicView.qml)
  - Concepts: `AV_DISPOSITION_ATTACHED_PIC`, `mpv` `albumart` track flag, `QQuickAsyncImageProvider`, `gapless-audio`, ReplayGain.

---

### 20. How does `ClipExporter` achieve instant lossless clip trimming with C++20 `libavformat`, and what timestamp edge cases must it handle?

- **Concise Answer (20–30s)**:
  > `ClipExporter::exportLosslessClip()` performs container-level stream copy (`avcodec_parameters_copy` + packet remuxing without decoding or re-encoding), completing multi-megabyte trims in milliseconds with zero generation loss. Because backward keyframe seeking lands before `startSec` and B-frame containers have out-of-order PTS/DTS, we anchor `originUs` at the first video keyframe, rebase timestamps to zero, and clamp strictly monotonic `dts`/`pts` per output stream before `av_interleaved_write_frame()`.

- **Deep-Dive & Trade-offs**:
  - **Spawning external `ffmpeg` CLI vs. direct `libavformat` RAII (chosen)**: Zero external CLI dependency, shared RAII cleanup (`AVFormatContextPtr`, `AVOutputFormatContextPtr`, `AVPacketPtr`), structured C++ error strings, and clean non-blocking execution on `QThreadPool` via `QtConcurrent::run` + `QFutureWatcher`.
  - **MP4 subtitle guard & output cleanup**: MP4/MOV muxers fail `avformat_write_header` on SSA/SRT subtitles, so incompatible subtitle streams are filtered when muxing MP4/WebM; partial output files are automatically unlinked if packet writing or `av_write_trailer()` fails.

- **Relevant Files & Concepts**:
  - [`src/media/FfmpegTypes.hpp`](../src/media/FfmpegTypes.hpp), [`src/media/ClipExporter.hpp`](../src/media/ClipExporter.hpp), [`src/media/ClipExporter.cpp`](../src/media/ClipExporter.cpp), [`tests/test_clip_exporter.cpp`](../tests/test_clip_exporter.cpp)
  - Concepts: Keyframe-anchored remuxing, PTS/DTS rebasing, monotonic DTS enforcement, RAII output context lifecycle.

---

### 21. Why must PNG screenshots use `mpv_command_async` + `MPV_EVENT_COMMAND_REPLY` instead of synchronous `mpv_command`?

- **Concise Answer (20–30s)**:
  > Under `vo=libmpv`, `screenshot-to-file` waits for the render thread to capture the compositor texture during a render pass. Calling synchronous `mpv_command` from the Qt GUI thread while the render thread waits or signals back risks blocking Qt's main event loop. Using `mpv_command_async` with a dedicated `reply_userdata` tag keeps the UI 100% responsive and emits `screenshotSaved(path)` cleanly on `MPV_EVENT_COMMAND_REPLY`.

- **Deep-Dive & Trade-offs**:
  - Passing `"subtitles"` mode writes both video and rendered dual subtitles cleanly into `Pictures/SourceMediaPlayer/SMP_<title>_<timestamp>.png` using PNG compression level `4` configured on startup.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`qml/Main.qml`](../qml/Main.qml)
  - Concepts: Asynchronous `mpv_command_async` reply correlation (`reply_userdata`), render-thread deadlock avoidance.

---

## Milestone 3B — Persistence, Single-Instance IPC, MPRIS2 & Cross-Platform Packaging

### 22. How does `SingleInstanceGuard` handle concurrent file opens cleanly and recover from crashes?

- **Concise Answer (20–30s)**:
  > Using `QLocalServer` and `QLocalSocket`, a secondary launch attempts `tryForwardToExisting()` with a compact JSON payload of CLI arguments (`--new-instance` bypasses this). If an active window acknowledges with `"OK"`, the second process exits cleanly in milliseconds while the primary window raises itself and loads the media. If a prior crash left an orphaned Unix domain socket, `startPrimaryServer()` removes the stale socket only after forwarding fails, preventing lockouts.

- **Deep-Dive & Trade-offs**:
  - **PID lockfiles (rejected)**: Vulnerable to PID reuse and offer no channel to pass opened file URLs from the OS file manager to the live player.
  - **`QLocalServer` + `UserAccessOption` (chosen)**: Cross-platform over Unix sockets on Linux/macOS and named pipes on Windows, restricts IPC to the current OS user, and cleanly supports both `--new-instance` and `--wayland` flags.

- **Relevant Files & Concepts**:
  - [`src/app/SingleInstanceGuard.hpp`](../src/app/SingleInstanceGuard.hpp), [`src/app/SingleInstanceGuard.cpp`](../src/app/SingleInstanceGuard.cpp), [`src/main.cpp`](../src/main.cpp)
  - Concepts: Domain-socket / named-pipe IPC, stale socket cleanup, single-instance window activation.

---

### 23. How does `MprisController` expose hardware media keys and GNOME/KDE OS controls without tight coupling?

- **Concise Answer (20–30s)**:
  > Under `#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)`, `MprisController` registers two `QDBusAbstractAdaptor` interfaces (`org.mpris.MediaPlayer2` and `org.mpris.MediaPlayer2.Player`) on `/org/mpris/MediaPlayer2` backed directly by `MpvController` and `PlaylistModel`, emitting explicit `org.freedesktop.DBus.Properties.PropertiesChanged` signals on track/state changes. If the D-Bus session bus is unavailable or on Windows/macOS, it degrades safely to a zero-overhead stub.

- **Deep-Dive & Trade-offs**:
  - Explicit `PropertiesChanged` emission ensures desktop lock-screen controls, panel media applets, and `playerctl` update immediately on title, artist, album, volume, speed, or pause transitions without polling.
  - Keeping destruction strictly ordered in `main.cpp` (`MprisController` declared after `MpvController` and `PlaylistModel`) guarantees D-Bus objects unregister cleanly before playback controllers tear down.

- **Relevant Files & Concepts**:
  - [`src/app/MprisController.hpp`](../src/app/MprisController.hpp), [`src/app/MprisController.cpp`](../src/app/MprisController.cpp), [`src/main.cpp`](../src/main.cpp)
  - Concepts: MPRIS2 D-Bus specification, `QDBusAbstractAdaptor`, cross-platform platform abstraction.

---

### 24. How are user preferences persisted without startup feedback loops, and how is Linux/cross-platform packaging structured?

- **Concise Answer (20–30s)**:
  > `SettingsStore` loads and clamps `settings.ini` values first, applies them to `MpvController` and `PlaylistModel` via `applyTo()`, and only then connects write-back observers via `bindTo()`, preventing initial startup restoration from triggering redundant disk syncs. For distribution, `CMakeLists.txt` uses `GNUInstallDirs` + `CPack` to install the binary, `.desktop` MIME associations, scalable brand SVG icon, and AppStream metadata cleanly into FHS paths or native installers (`DEB`, `TGZ`, `NSIS`, `DragNDrop`).

- **Deep-Dive & Trade-offs**:
  - **Custom INI bounds clamping**: Protecting against malformed or out-of-range user edits (`volume` clamped `[0, 200]`, `speed` `[0.25, 4.0]`, `windowWidth` `>= 640`) guarantees safe restoration on any monitor DPI or setup.
  - Separating custom 10-band EQ gains (`eqBands` CSV) alongside `eqPreset` ensures both built-in presets and user-sculpted EQ curves survive restarts.

- **Relevant Files & Concepts**:
  - [`src/app/SettingsStore.hpp`](../src/app/SettingsStore.hpp), [`src/app/SettingsStore.cpp`](../src/app/SettingsStore.cpp), [`resources/desktop/org.aisdevlab.SourceMediaPlayer.desktop`](../resources/desktop/org.aisdevlab.SourceMediaPlayer.desktop), [`CMakeLists.txt`](../CMakeLists.txt)
  - Concepts: Apply-before-bind persistence, `GNUInstallDirs`, Freedesktop `.desktop` + AppStream MetaInfo, `CPack`.

---

## Milestone 3C — Custom Hotkeys, User Scripts/Shaders, Online Subtitles & Daily-Driver UX

### 25. How does `HotkeyStore` prevent modal dialog input interference and ensure portable keybinding persistence?

- **Concise Answer (20–30s)**:
  > `HotkeyStore` stores action-to-shortcut mappings in `settings.ini` normalized with `QKeySequence::PortableText`, enforces single-stroke sequences, and rejects collisions across all 21 actions before saving. During live key capture in `PreferencesDialog`, C++ `formatKeyEvent()` ignores standalone modifier keys via Qt's own `QKeySequence` encoder, while QML disables global `Shortcut`s via `enabled: !root.modalOpen` whenever a dialog is open so typing never triggers playback actions underneath.

- **Deep-Dive & Trade-offs**:
  - **Custom JS key-string tables vs. C++ `QKeySequence` encoder (chosen)**: JS tables routinely break on punctuation (`Ctrl+,`), navigation keys (`PgUp`, `Tab`), and non-US keyboard layouts; delegating encoding and validation to `QKeySequence` ensures QML `Shortcut.sequence` always parses identically.

- **Relevant Files & Concepts**:
  - [`src/app/HotkeyStore.hpp`](../src/app/HotkeyStore.hpp), [`src/app/HotkeyStore.cpp`](../src/app/HotkeyStore.cpp), [`qml/overlays/PreferencesDialog.qml`](../qml/overlays/PreferencesDialog.qml), [`qml/Main.qml`](../qml/Main.qml)
  - Concepts: `QKeySequence::PortableText`, conflict detection, modal shortcut gating (`enabled: !root.modalOpen`).

---

### 26. How does SourceMediaPlayer load custom `mpv` Lua scripts safely without breaking embedded `libmpv` video rendering?

- **Concise Answer (20–30s)**:
  > A common pitfall when exposing user `mpv` extensibility is setting `config=yes`, which lets a user's standalone `~/.config/mpv/mpv.conf` override `vo=gpu` or `wid` and break Qt's `vo=libmpv` FBO pipeline. Instead, we keep `config=no`, isolate user plugins inside `<AppConfigLocation>/scripts/`, and pass discovered `.lua`/`.js` paths explicitly through `mpv`'s `scripts` option—giving clean script extensibility with zero renderer conflicts.

- **Deep-Dive & Trade-offs**:
  - Alongside Lua/JS scripting, `MpvController::setCustomShaderPath()` accepts any external `.glsl` / `.hook` shader (such as Anime4K or FSRCNNX) and persists it in `SettingsStore` across restarts.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/app/SettingsStore.cpp`](../src/app/SettingsStore.cpp), [`qml/panels/StudioDrawer.qml`](../qml/panels/StudioDrawer.qml)
  - Concepts: `mpv` `config=no` isolation, `scripts` path list, external GLSL shader persistence.

---

### 27. How is Online Subtitle Lookup designed so network I/O stays off the UI thread and cleanly testable?

- **Concise Answer (20–30s)**:
  > `SubtitleSearchService` separates pure static normalization/JSON parsing (`cleanMediaQuery()`, `parseSearchResponse()`, `parseDownloadLink()`) from async `QNetworkAccessManager` REST v1 calls against OpenSubtitles. Searching and downloading run asynchronously on Qt's network event loop, save downloaded `.srt`/`.ass` files to `<CacheLocation>/subtitles/`, and auto-load them directly via `MpvController::addSubtitleFile()`—while keeping parsing 100% unit-testable offline in `test_subtitle_search`.

- **Deep-Dive & Trade-offs**:
  - Tracking `QPointer<QNetworkReply> m_activeReply` ensures any rapid re-search or dialog close cleanly aborts inflight requests without dangling signal callbacks or memory leaks.

- **Relevant Files & Concepts**:
  - [`src/media/SubtitleSearchService.hpp`](../src/media/SubtitleSearchService.hpp), [`src/media/SubtitleSearchService.cpp`](../src/media/SubtitleSearchService.cpp), [`qml/overlays/SubtitleSearchDialog.qml`](../qml/overlays/SubtitleSearchDialog.qml), [`tests/test_subtitle_search.cpp`](../tests/test_subtitle_search.cpp)
  - Concepts: Async `QNetworkAccessManager`, `QPointer` inflight cancellation, pure-parser unit testability.

---

## Phase 4 — Local Cinema Library Hub

### 28. How does `LibraryStore` stay decoupled from FFmpeg while still enriching the SQLite library with durations and audio tags?

- **Concise Answer (20–30s)**:
  > `LibraryStore` lives inside `smp_library` and takes a `LibraryProbeFn` callback via dependency injection in its constructor. `main.cpp` injects `MediaInspector::inspect()`, while `test_library_store` injects a fast deterministic mock counter. That preserves strict layer isolation (`smp_library` never links `libavformat`), keeps scanning 100% non-blocking via `QtConcurrent::run`, and lets unit tests verify incremental scan behavior cleanly.

- **Deep-Dive & Trade-offs**:
  - **Incremental `(file_size, modified_at)` skip**: Before walking `QDirIterator::Subdirectories`, the worker snapshots existing timestamps from SQLite, skips untouched files with zero FFmpeg probes, and wraps all upserts and deleted-file prunes in a single `BEGIN TRANSACTION ... COMMIT`.
  - **Queued rescans**: If the user adds a second folder while a scan is active, `m_rescanQueued` triggers an immediate follow-up pass once the current `QFutureWatcher` finishes.

- **Relevant Files & Concepts**:
  - [`src/library/LibraryStore.hpp`](../src/library/LibraryStore.hpp), [`src/library/LibraryStore.cpp`](../src/library/LibraryStore.cpp), [`tests/test_library_store.cpp`](../tests/test_library_store.cpp)
  - Concepts: Dependency injection, SQLite WAL batch transactions, incremental mtime/size pruning.

---

### 29. Why did `ThumbnailProvider` need a separate FIFO card queue alongside seekbar hover request coalescing?

- **Concise Answer (20–30s)**:
  > Seekbar scrubbing needs *last-wins coalescing* so moving the mouse rapidly across a timeline cancels stale intermediate frames and decodes only the latest timestamp. By contrast, `LibraryView`'s responsive `GridView` requests 10–16 visible poster thumbnails at once—single-slot coalescing would drop every card except the last one. Adding a bounded FIFO `m_cardQueue` triggered by `image://thumbnails/card/...` while keeping `m_pending` higher priority serves both use cases cleanly from one worker thread.

- **Deep-Dive & Trade-offs**:
  - Prioritizing `m_pending` before `m_cardQueue` inside `workerLoop()` ensures seekbar hover responsiveness never degrades even while library cards warm in the background, and bumping LRU cache capacity to 160 keeps grid scrolling smooth.

- **Relevant Files & Concepts**:
  - [`src/media/ThumbnailProvider.hpp`](../src/media/ThumbnailProvider.hpp), [`src/media/ThumbnailProvider.cpp`](../src/media/ThumbnailProvider.cpp), [`qml/views/LibraryView.qml`](../qml/views/LibraryView.qml)
  - Concepts: Dual-priority worker scheduling (LIFO/coalesced scrub vs. FIFO grid cards), LRU caching.

---

### 30. How does `LibraryParser` group real-world TV episode filenames across inconsistent naming schemes?

- **Concise Answer (20–30s)**:
  > `LibraryParser::parseFilePath()` applies a three-tier heuristic: explicit `SxxExx` and `NxNN` patterns first (like `Friends S04E14` or `Breaking.Bad.2x03`), followed by folder-assisted matching when a parent directory says `Season 2` or `s4` and the filename holds `E05`, and finally falling back to cleaned movie or audio classification. Stripping release metadata (`1080p`, `x265`, `[Tags]`) produces clean series names, season drill-downs, and technical format badges.

- **Deep-Dive & Trade-offs**:
  - Combining filename tokens with parent/grandparent folder inspection handles messy downloads alongside cleanly organized `Show/Season X/Episode Y` trees without requiring external TMDB API keys or network scraping.

- **Relevant Files & Concepts**:
  - [`src/library/LibraryParser.hpp`](../src/library/LibraryParser.hpp), [`src/library/LibraryParser.cpp`](../src/library/LibraryParser.cpp), [`tests/test_library_store.cpp`](../tests/test_library_store.cpp)
  - Concepts: Regex token extraction, folder-assisted TV classification, format badge normalization.

---

## Phase 6 — Everyday Power & Creator Studio Upgrades

### 31. How does `MpvController` expose cross-platform audio output device switching without breaking resets or platform abstractions?

- **Concise Answer (20–30s)**:
  > Instead of writing OS-specific PipeWire, PulseAudio, WASAPI, and CoreAudio enumerators, `MpvController` observes libmpv's unified `audio-device-list` and `audio-device` properties directly. When switching devices in Audio Studio or restoring settings on startup via `SettingsStore`, the chosen sink ID is applied asynchronously with `mpv_set_property_async`, while `resetAudioStudio()` resets only DSP effects (EQ/loudness/delay) so the user isn't unexpectedly kicked off their headphones.

- **Deep-Dive & Trade-offs**:
  - Observing `audio-device-list` ensures newly plugged Bluetooth or USB DAC devices appear automatically while keeping QML's `ComboBox` synchronized via `onActivated` to prevent feedback loops.

- **Relevant Files & Concepts**:
  - [`src/engine/MpvController.hpp`](../src/engine/MpvController.hpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`src/app/SettingsStore.cpp`](../src/app/SettingsStore.cpp), [`qml/panels/StudioDrawer.qml`](../qml/panels/StudioDrawer.qml)
  - Concepts: Unified backend abstraction, async `libmpv` property observation, loop-safe QML `ComboBox` synchronization.

---

### 32. Why is `yt-dlp` format inspection in `StreamInspector` strictly opt-in rather than intercepting every opened URL?

- **Concise Answer (20–30s)**:
  > Inspecting full JSON metadata with `yt-dlp -J` takes ~1–3 seconds over the network before playback starts. Making `Fetch Qualities` explicitly opt-in inside `OpenUrlDialog` lets direct **Play Stream** start immediately at `bestvideo+bestaudio/best`, while users who want 4K vs. 720p or Audio-Only can inspect on demand over an async `QProcess` with a 20s timeout guard and pure `parseYtDlpJson()` height deduplication.

- **Deep-Dive & Trade-offs**:
  - `StreamInspector::parseYtDlpJson()` is completely pure and deterministic (separating JSON parsing/height bucketing/codec normalization from `QProcess`), allowing thorough offline unit testing without network calls.

- **Relevant Files & Concepts**:
  - [`src/media/StreamInspector.hpp`](../src/media/StreamInspector.hpp), [`src/media/StreamInspector.cpp`](../src/media/StreamInspector.cpp), [`qml/overlays/OpenUrlDialog.qml`](../qml/overlays/OpenUrlDialog.qml), [`tests/test_stream_inspector.cpp`](../tests/test_stream_inspector.cpp)
  - Concepts: Opt-in async preflight, timeout-guarded `QProcess`, pure parser unit testing.

---

### 33. How does `ClipExporter` combine instant lossless video trimming with high-quality GIF, WebP, and audio exports?

- **Concise Answer (20–30s)**:
  > Lossless video cuts use our native C++20 `libavformat` remuxer for instant packet-level slicing without re-encoding. Animated GIF/WebP and MP3/FLAC creator exports require filtergraphs and encoders—especially FFmpeg's 2-stage `[s0]palettegen[p];[s1][p]paletteuse` filter for artifact-free GIF color quantization—so `exportCreatorClip()` shares the same input/range validation helper and dispatches those modes cleanly over `QtConcurrent` + `QProcess`.

- **Deep-Dive & Trade-offs**:
  - Running a custom `libavfilter` graph for Lanczos scaling + palettegen in C++ would add hundreds of lines of fragile graph plumbing compared to invoking FFmpeg's battle-tested filter pipeline for non-lossless creator formats while keeping `libavformat` for zero-copy video clips.

- **Relevant Files & Concepts**:
  - [`src/media/ClipExporter.hpp`](../src/media/ClipExporter.hpp), [`src/media/ClipExporter.cpp`](../src/media/ClipExporter.cpp), [`qml/overlays/ClipExportDialog.qml`](../qml/overlays/ClipExportDialog.qml), [`tests/test_clip_exporter.cpp`](../tests/test_clip_exporter.cpp)
  - Concepts: Hybrid `libavformat` packet remux vs. FFmpeg `palettegen`/`paletteuse` filtergraphs, shared request validation.

---

## Phase 7 — Release Engineering, Cross-Platform Packaging & `v1.0.0`

### 34. How does SourceMediaPlayer ship lightweight `v1.0.0` packages across Linux, macOS, and Windows without bundling stale `yt-dlp` binaries?

- **Concise Answer (20–30s)**:
  > Bundling `yt-dlp` inside `.deb` or desktop installers bloats offline packages and breaks within months when streaming extractors change. Instead, `CPack` packages our lean C++20 binary and desktop integration assets across Linux (`.deb`/`.tar.gz`), macOS, and Windows cleanly in GitHub Actions, while `StreamInspector::ensureYtDlpAndPlay()` lazily downloads the latest platform-specific `yt-dlp` binary into `AppDataLocation/bin/` only on first HTTP/HTTPS playback and points `libmpv` at it via `script-opts=ytdl_hook-ytdl_path`.

- **Deep-Dive & Trade-offs**:
  - Atomic `.part` staging, `NoLessSafeRedirectPolicy`, executable permission bits on Unix, and fallback detection of `deno`/`node` (including `~/.nvm/versions/node`) ensure zero-config YouTube streaming without requiring `sudo` or breaking offline installations.

- **Relevant Files & Concepts**:
  - [`src/media/StreamInspector.cpp`](../src/media/StreamInspector.cpp), [`src/engine/MpvController.cpp`](../src/engine/MpvController.cpp), [`.github/workflows/ci.yml`](../.github/workflows/ci.yml), [`.github/workflows/release.yml`](../.github/workflows/release.yml), [`CMakeLists.txt`](../CMakeLists.txt)
  - Concepts: Lazy dependency provisioning, `script-opts=ytdl_hook-ytdl_path`, multi-OS CI/CD matrix & `CPack` packaging.
