#include "engine/MpvController.hpp"

#include <QByteArray>
#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QUrl>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <utility>

namespace smp {

namespace {

constexpr double kMinVolume = 0.0;
constexpr double kMaxVolume = 200.0;
constexpr double kMinSpeed = 0.25;
constexpr double kMaxSpeed = 4.0;

void setMpvOption(mpv_handle *handle, const char *name, const char *value)
{
    if (handle != nullptr) {
        mpv_set_option_string(handle, name, value);
    }
}

void observeMpvProp(mpv_handle *handle, const char *name, mpv_format format, std::uint64_t id)
{
    if (handle != nullptr) {
        mpv_observe_property(handle, id, name, format);
    }
}

} // namespace

MpvController::MpvController(QObject *parent)
    : QObject(parent)
{
    captureNativeDisplay();

    m_mpv.reset(mpv_create());
    if (!m_mpv) {
        qWarning("SourceMediaPlayer: failed to allocate mpv_handle");
        return;
    }

    setMpvOption(m_mpv.get(), "vo", "libmpv");
    setMpvOption(m_mpv.get(), "hwdec", "auto-safe");
    setMpvOption(m_mpv.get(), "keep-open", "yes");
    setMpvOption(m_mpv.get(), "audio-pitch-correction", "yes");
    setMpvOption(m_mpv.get(), "volume-max", "200");
    setMpvOption(m_mpv.get(), "ytdl", "yes");
    setMpvOption(m_mpv.get(), "terminal", "no");
    setMpvOption(m_mpv.get(), "msg-level", "all=warn");

    if (mpv_initialize(m_mpv.get()) < 0) {
        qWarning("SourceMediaPlayer: failed to initialize mpv_handle");
        m_mpv.reset();
        return;
    }

    mpv_request_log_messages(m_mpv.get(), "warn");

    observeMpvProp(m_mpv.get(), "pause", MPV_FORMAT_FLAG, static_cast<std::uint64_t>(ObservedProp::Pause));
    observeMpvProp(m_mpv.get(), "time-pos", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::TimePos));
    observeMpvProp(m_mpv.get(), "duration", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::Duration));
    observeMpvProp(m_mpv.get(), "volume", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::Volume));
    observeMpvProp(m_mpv.get(), "mute", MPV_FORMAT_FLAG, static_cast<std::uint64_t>(ObservedProp::Mute));
    observeMpvProp(m_mpv.get(), "speed", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::Speed));
    observeMpvProp(m_mpv.get(), "media-title", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::MediaTitle));
    observeMpvProp(m_mpv.get(), "path", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::Path));
    observeMpvProp(m_mpv.get(), "eof-reached", MPV_FORMAT_FLAG, static_cast<std::uint64_t>(ObservedProp::EofReached));
    observeMpvProp(m_mpv.get(), "idle-active", MPV_FORMAT_FLAG, static_cast<std::uint64_t>(ObservedProp::IdleActive));

    mpv_set_wakeup_callback(m_mpv.get(), &MpvController::onMpvWakeup, this);
}

MpvController::~MpvController()
{
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv.get(), nullptr, nullptr);
    }
}

void MpvController::captureNativeDisplay()
{
#if defined(Q_OS_LINUX)
    auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (guiApp == nullptr) {
        return;
    }

#if QT_CONFIG(wayland)
    if (auto *waylandApp = guiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        if (void *display = waylandApp->display()) {
            m_nativeDisplay = display;
            m_nativeDisplayType = MPV_RENDER_PARAM_WL_DISPLAY;
            return;
        }
    }
#endif

#if QT_CONFIG(xcb)
    if (auto *x11App = guiApp->nativeInterface<QNativeInterface::QX11Application>()) {
        if (void *display = x11App->display()) {
            m_nativeDisplay = display;
            m_nativeDisplayType = MPV_RENDER_PARAM_X11_DISPLAY;
            return;
        }
    }
#endif
#endif
}

void MpvController::notifyRenderContextReady()
{
    m_renderReady = true;
    if (!m_pendingMedia.isEmpty()) {
        startPlayback(std::exchange(m_pendingMedia, {}));
    }
}

void MpvController::openMedia(const QString &source)
{
    if (!m_mpv) {
        return;
    }

    const QString trimmed = source.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }

    QString resolved = trimmed;
    const QUrl url(trimmed);
    if (url.isLocalFile()) {
        resolved = url.toLocalFile();
    }

    if (!m_renderReady) {
        m_pendingMedia = resolved;
        return;
    }

    startPlayback(resolved);
}

void MpvController::startPlayback(const QString &resolvedSource)
{
    if (!m_mpv || resolvedSource.isEmpty()) {
        return;
    }

    const QByteArray utf8 = resolvedSource.toUtf8();
    const char *cmd[] = {"loadfile", utf8.constData(), "replace", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
    setPaused(false);
}

void MpvController::togglePlayPause()
{
    if (!m_mpv || !m_hasMedia) {
        return;
    }

    if (m_eofReached && m_paused) {
        seekAbsolute(0.0);
        setPaused(false);
        return;
    }

    setPaused(!m_paused);
}

void MpvController::setPaused(bool paused)
{
    if (!m_mpv) {
        return;
    }

    if (m_paused != paused) {
        m_paused = paused;
        emit pausedChanged();
    }

    int flag = paused ? 1 : 0;
    mpv_set_property_async(m_mpv.get(), 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvController::seekAbsolute(double seconds)
{
    if (!m_mpv || !std::isfinite(seconds)) {
        return;
    }

    double clamped = std::max(0.0, seconds);
    if (m_duration > 0.0) {
        clamped = std::min(clamped, m_duration);
    }

    const QByteArray posStr = QByteArray::number(clamped, 'f', 3);
    const char *cmd[] = {"seek", posStr.constData(), "absolute", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

void MpvController::seekRelative(double deltaSeconds)
{
    if (!m_mpv || !std::isfinite(deltaSeconds)) {
        return;
    }

    const QByteArray deltaStr = QByteArray::number(deltaSeconds, 'f', 3);
    const char *cmd[] = {"seek", deltaStr.constData(), "relative", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

void MpvController::setVolume(double volume)
{
    if (!m_mpv || !std::isfinite(volume)) {
        return;
    }

    double clamped = std::clamp(volume, kMinVolume, kMaxVolume);
    if (!qFuzzyCompare(1.0 + m_volume, 1.0 + clamped)) {
        m_volume = clamped;
        emit volumeChanged();
    }

    mpv_set_property_async(m_mpv.get(), 0, "volume", MPV_FORMAT_DOUBLE, &clamped);
}

void MpvController::adjustVolume(double delta)
{
    setVolume(m_volume + delta);
}

void MpvController::setMuted(bool muted)
{
    if (!m_mpv) {
        return;
    }

    if (m_muted != muted) {
        m_muted = muted;
        emit mutedChanged();
    }

    int flag = muted ? 1 : 0;
    mpv_set_property_async(m_mpv.get(), 0, "mute", MPV_FORMAT_FLAG, &flag);
}

void MpvController::toggleMute()
{
    setMuted(!m_muted);
}

void MpvController::setSpeed(double speed)
{
    if (!m_mpv || !std::isfinite(speed)) {
        return;
    }

    double clamped = std::clamp(speed, kMinSpeed, kMaxSpeed);
    if (!qFuzzyCompare(1.0 + m_speed, 1.0 + clamped)) {
        m_speed = clamped;
        emit speedChanged();
    }

    mpv_set_property_async(m_mpv.get(), 0, "speed", MPV_FORMAT_DOUBLE, &clamped);
}

void MpvController::stop()
{
    if (!m_mpv) {
        return;
    }

    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

QString MpvController::formatSeconds(double seconds) const
{
    return formatTime(seconds);
}

void MpvController::onMpvWakeup(void *ctx)
{
    auto *self = static_cast<MpvController *>(ctx);
    if (self != nullptr) {
        QMetaObject::invokeMethod(self, &MpvController::processEvents, Qt::QueuedConnection);
    }
}

void MpvController::processEvents()
{
    if (!m_mpv) {
        return;
    }

    while (true) {
        const mpv_event *event = mpv_wait_event(m_mpv.get(), 0.0);
        if (event == nullptr || event->event_id == MPV_EVENT_NONE) {
            break;
        }

        switch (event->event_id) {
        case MPV_EVENT_PROPERTY_CHANGE: {
            const auto *prop = static_cast<const mpv_event_property *>(event->data);
            handlePropertyChange(prop, event->reply_userdata);
            break;
        }
        case MPV_EVENT_FILE_LOADED:
            emit fileLoaded();
            break;
        case MPV_EVENT_END_FILE: {
            const auto *endFile = static_cast<const mpv_event_end_file *>(event->data);
            if (endFile != nullptr && endFile->reason == MPV_END_FILE_REASON_ERROR) {
                const char *errStr = mpv_error_string(endFile->error);
                emit playbackError(QStringLiteral("Playback error: %1").arg(QString::fromUtf8(errStr)));
            }
            break;
        }
        case MPV_EVENT_LOG_MESSAGE: {
            const auto *msg = static_cast<const mpv_event_log_message *>(event->data);
            if (msg != nullptr && msg->text != nullptr) {
                const QByteArray text = QByteArray(msg->text).trimmed();
                if (!text.isEmpty()) {
                    qWarning("[mpv/%s] %s",
                             msg->prefix != nullptr ? msg->prefix : "core",
                             text.constData());
                }
            }
            break;
        }
        case MPV_EVENT_SHUTDOWN:
            return;
        default:
            break;
        }
    }
}

void MpvController::handlePropertyChange(const mpv_event_property *prop, std::uint64_t id)
{
    if (prop == nullptr) {
        return;
    }

    const auto propId = static_cast<ObservedProp>(id);

    if (prop->format == MPV_FORMAT_NONE || prop->data == nullptr) {
        if (propId == ObservedProp::TimePos && m_position != 0.0) {
            m_position = 0.0;
            emit positionChanged();
        } else if (propId == ObservedProp::Duration && m_duration != 0.0) {
            m_duration = 0.0;
            emit durationChanged();
        } else if (propId == ObservedProp::MediaTitle && !m_mediaTitle.isEmpty()) {
            m_mediaTitle.clear();
            emit mediaTitleChanged();
        } else if (propId == ObservedProp::Path && !m_currentPath.isEmpty()) {
            m_currentPath.clear();
            emit currentPathChanged();
            updateHasMedia();
        }
        return;
    }

    switch (propId) {
    case ObservedProp::Pause: {
        const bool val = *static_cast<const int *>(prop->data) != 0;
        if (m_paused != val) {
            m_paused = val;
            emit pausedChanged();
        }
        break;
    }
    case ObservedProp::TimePos: {
        const double val = *static_cast<const double *>(prop->data);
        if (std::isfinite(val) && !qFuzzyCompare(1.0 + m_position, 1.0 + val)) {
            m_position = val;
            emit positionChanged();
        }
        break;
    }
    case ObservedProp::Duration: {
        const double val = *static_cast<const double *>(prop->data);
        if (std::isfinite(val) && !qFuzzyCompare(1.0 + m_duration, 1.0 + val)) {
            m_duration = val;
            emit durationChanged();
        }
        break;
    }
    case ObservedProp::Volume: {
        const double val = *static_cast<const double *>(prop->data);
        if (std::isfinite(val) && !qFuzzyCompare(1.0 + m_volume, 1.0 + val)) {
            m_volume = val;
            emit volumeChanged();
        }
        break;
    }
    case ObservedProp::Mute: {
        const bool val = *static_cast<const int *>(prop->data) != 0;
        if (m_muted != val) {
            m_muted = val;
            emit mutedChanged();
        }
        break;
    }
    case ObservedProp::Speed: {
        const double val = *static_cast<const double *>(prop->data);
        if (std::isfinite(val) && !qFuzzyCompare(1.0 + m_speed, 1.0 + val)) {
            m_speed = val;
            emit speedChanged();
        }
        break;
    }
    case ObservedProp::MediaTitle: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const QString title = str != nullptr ? QString::fromUtf8(str) : QString{};
        if (m_mediaTitle != title) {
            m_mediaTitle = title;
            emit mediaTitleChanged();
        }
        break;
    }
    case ObservedProp::Path: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const QString path = str != nullptr ? QString::fromUtf8(str) : QString{};
        if (m_currentPath != path) {
            m_currentPath = path;
            emit currentPathChanged();
            updateHasMedia();
        }
        break;
    }
    case ObservedProp::EofReached: {
        const bool val = *static_cast<const int *>(prop->data) != 0;
        if (m_eofReached != val) {
            m_eofReached = val;
            emit eofReachedChanged();
        }
        break;
    }
    case ObservedProp::IdleActive: {
        const bool val = *static_cast<const int *>(prop->data) != 0;
        if (m_idleActive != val) {
            m_idleActive = val;
            updateHasMedia();
        }
        break;
    }
    }
}

void MpvController::updateHasMedia()
{
    const bool active = !m_idleActive && !m_currentPath.isEmpty();
    if (m_hasMedia != active) {
        m_hasMedia = active;
        if (!m_hasMedia) {
            m_position = 0.0;
            m_duration = 0.0;
            m_eofReached = false;
            emit positionChanged();
            emit durationChanged();
            emit eofReachedChanged();
        }
        emit hasMediaChanged();
    }
}

} // namespace smp
