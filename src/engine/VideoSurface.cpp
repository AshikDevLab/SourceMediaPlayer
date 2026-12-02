#include "engine/VideoSurface.hpp"

#include <mpv/render_gl.h>

#include <QByteArray>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>

#include <array>

namespace smp {

namespace {

class VideoRenderer final : public QQuickFramebufferObject::Renderer {
public:
    explicit VideoRenderer(VideoSurface *surface)
        : m_surface(surface)
    {
    }

    ~VideoRenderer() override
    {
        releaseRenderContext();
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        auto *surface = static_cast<VideoSurface *>(item);
        m_surface = surface;

        MpvController *ctrl = surface->controller();
        m_controller = ctrl;
        mpv_handle *handle = ctrl != nullptr ? ctrl->rawHandle() : nullptr;

        if (handle != m_boundHandle) {
            releaseRenderContext();
            m_boundHandle = handle;
        }

        if (ctrl != nullptr) {
            m_nativeDisplay = ctrl->nativeDisplay();
            m_nativeDisplayType = ctrl->nativeDisplayParamType();
        } else {
            m_nativeDisplay = nullptr;
            m_nativeDisplayType = MPV_RENDER_PARAM_INVALID;
        }
    }

    [[nodiscard]] QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        ensureRenderContext();
        return new QOpenGLFramebufferObject(size, QOpenGLFramebufferObject::CombinedDepthStencil);
    }

    void render() override
    {
        ensureRenderContext();

        QOpenGLFramebufferObject *fbo = framebufferObject();
        if (m_renderCtx && fbo != nullptr) {
            mpv_opengl_fbo glFbo{
                static_cast<int>(fbo->handle()),
                fbo->width(),
                fbo->height(),
                0
            };
            int flipY = 0;

            std::array<mpv_render_param, 3> params{{
                {MPV_RENDER_PARAM_OPENGL_FBO, &glFbo},
                {MPV_RENDER_PARAM_FLIP_Y, &flipY},
                {MPV_RENDER_PARAM_INVALID, nullptr}
            }};

            mpv_render_context_render(m_renderCtx.get(), params.data());
        }

        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    static void *getProcAddress(void * /*ctx*/, const char *name)
    {
        QOpenGLContext *glCtx = QOpenGLContext::currentContext();
        if (glCtx == nullptr || name == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<void *>(glCtx->getProcAddress(QByteArray(name)));
    }

    static void onMpvRenderUpdate(void *ctx)
    {
        auto *surface = static_cast<VideoSurface *>(ctx);
        if (surface != nullptr) {
            QMetaObject::invokeMethod(surface, &VideoSurface::requestUpdate, Qt::QueuedConnection);
        }
    }

    void releaseRenderContext()
    {
        if (m_renderCtx) {
            mpv_render_context_set_update_callback(m_renderCtx.get(), nullptr, nullptr);
            m_renderCtx.reset();
            if (m_controller != nullptr) {
                QMetaObject::invokeMethod(
                    m_controller.data(), &MpvController::notifyRenderContextReleased, Qt::QueuedConnection);
            }
        }
    }

    void ensureRenderContext()
    {
        if (m_renderCtx || m_boundHandle == nullptr || QOpenGLContext::currentContext() == nullptr) {
            return;
        }

        mpv_opengl_init_params glInit{&VideoRenderer::getProcAddress, nullptr};

        std::array<mpv_render_param, 4> params{};
        std::size_t idx = 0;
        params[idx++] = {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)};
        params[idx++] = {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit};
        if (m_nativeDisplay != nullptr && m_nativeDisplayType != MPV_RENDER_PARAM_INVALID) {
            params[idx++] = {m_nativeDisplayType, m_nativeDisplay};
        }
        params[idx] = {MPV_RENDER_PARAM_INVALID, nullptr};

        mpv_render_context *rawCtx = nullptr;
        if (mpv_render_context_create(&rawCtx, m_boundHandle, params.data()) < 0 || rawCtx == nullptr) {
            qWarning("SourceMediaPlayer: failed to create mpv_render_context");
            return;
        }

        m_renderCtx.reset(rawCtx);
        mpv_render_context_set_update_callback(
            m_renderCtx.get(), &VideoRenderer::onMpvRenderUpdate, m_surface.data());

        if (m_controller != nullptr) {
            QMetaObject::invokeMethod(
                m_controller.data(), &MpvController::notifyRenderContextReady, Qt::QueuedConnection);
        }
    }

    QPointer<VideoSurface> m_surface;
    QPointer<MpvController> m_controller;
    mpv_handle *m_boundHandle = nullptr;
    void *m_nativeDisplay = nullptr;
    mpv_render_param_type m_nativeDisplayType = MPV_RENDER_PARAM_INVALID;
    MpvRenderContextPtr m_renderCtx;
};

} // namespace

VideoSurface::VideoSurface(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
}

void VideoSurface::setController(MpvController *controller)
{
    if (m_controller == controller) {
        return;
    }

    m_controller = controller;
    emit controllerChanged();
    update();
}

QQuickFramebufferObject::Renderer *VideoSurface::createRenderer() const
{
    if (window() != nullptr) {
        window()->setPersistentSceneGraph(true);
    }
    return new VideoRenderer(const_cast<VideoSurface *>(this));
}

void VideoSurface::requestUpdate()
{
    update();
}

} // namespace smp
