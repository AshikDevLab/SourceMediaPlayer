#pragma once

#include <mpv/client.h>
#include <mpv/render.h>

#include <QString>

#include <algorithm>
#include <cmath>
#include <memory>

namespace smp {

/// RAII deleter for an mpv client instance.
struct MpvHandleDeleter {
    void operator()(mpv_handle *handle) const noexcept
    {
        if (handle != nullptr) {
            mpv_terminate_destroy(handle);
        }
    }
};

using MpvHandlePtr = std::unique_ptr<mpv_handle, MpvHandleDeleter>;

/// RAII deleter for an mpv render context.
struct MpvRenderContextDeleter {
    void operator()(mpv_render_context *ctx) const noexcept
    {
        if (ctx != nullptr) {
            mpv_render_context_free(ctx);
        }
    }
};

using MpvRenderContextPtr = std::unique_ptr<mpv_render_context, MpvRenderContextDeleter>;

/// RAII stack guard for an mpv_node populated by mpv_get_property.
struct MpvNodeGuard {
    mpv_node node{};

    MpvNodeGuard() = default;
    ~MpvNodeGuard() { mpv_free_node_contents(&node); }

    MpvNodeGuard(const MpvNodeGuard &) = delete;
    MpvNodeGuard &operator=(const MpvNodeGuard &) = delete;
};

/// Formats a non-negative duration in seconds as MM:SS or HH:MM:SS.
[[nodiscard]] inline QString formatTime(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return QStringLiteral("00:00");
    }

    const auto totalSeconds = static_cast<qint64>(std::floor(seconds));
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 secs = totalSeconds % 60;

    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }

    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

} // namespace smp
