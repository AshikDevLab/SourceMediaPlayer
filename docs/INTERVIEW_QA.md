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
