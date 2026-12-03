#include "app/MprisController.hpp"

#include "engine/MpvController.hpp"
#include "library/PlaylistModel.hpp"

#include <QCoreApplication>

#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QUrl>

#include <algorithm>
#include <cmath>
#endif

namespace smp {

#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)

namespace {

constexpr const char *kMprisObjectPath = "/org/mpris/MediaPlayer2";
constexpr const char *kMprisPropsIface = "org.freedesktop.DBus.Properties";
constexpr const char *kMprisPlayerIface = "org.mpris.MediaPlayer2.Player";

} // namespace

MprisController::MprisController(MpvController *mpv, PlaylistModel *playlist, QObject *parent)
    : QObject(parent)
    , m_mpv(mpv)
    , m_playlist(playlist)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || m_mpv == nullptr || m_playlist == nullptr) {
        return;
    }

    new MprisRootAdaptor(this);
    auto *playerAdaptor = new MprisPlayerAdaptor(this);

    if (!bus.registerObject(QString::fromLatin1(kMprisObjectPath), this)) {
        return;
    }

    QString candidate = QStringLiteral("org.mpris.MediaPlayer2.SourceMediaPlayer");
    if (!bus.registerService(candidate)) {
        candidate = QStringLiteral("org.mpris.MediaPlayer2.SourceMediaPlayer.instance%1")
                        .arg(QCoreApplication::applicationPid());
        if (!bus.registerService(candidate)) {
            bus.unregisterObject(QString::fromLatin1(kMprisObjectPath));
            return;
        }
    }

    m_serviceName = candidate;
    m_active = true;

    connect(m_mpv, &MpvController::pausedChanged, this, [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("PlaybackStatus"), currentPlaybackStatus()},
            {QStringLiteral("CanPlay"), m_mpv->hasMedia()},
            {QStringLiteral("CanPause"), m_mpv->hasMedia()}
        });
    });

    connect(m_mpv, &MpvController::hasMediaChanged, this, [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("PlaybackStatus"), currentPlaybackStatus()},
            {QStringLiteral("Metadata"), buildMetadata()},
            {QStringLiteral("CanPlay"), m_mpv->hasMedia()},
            {QStringLiteral("CanPause"), m_mpv->hasMedia()},
            {QStringLiteral("CanSeek"), m_mpv->hasMedia() && m_mpv->duration() > 0.0}
        });
    });

    auto emitMetadata = [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("Metadata"), buildMetadata()},
            {QStringLiteral("CanSeek"), m_mpv->hasMedia() && m_mpv->duration() > 0.0}
        });
    };

    connect(m_mpv, &MpvController::mediaTitleChanged, this, emitMetadata);
    connect(m_mpv, &MpvController::currentPathChanged, this, emitMetadata);
    connect(m_mpv, &MpvController::durationChanged, this, emitMetadata);
    connect(m_mpv, &MpvController::metadataChanged, this, emitMetadata);

    connect(m_mpv, &MpvController::volumeChanged, this, [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("Volume"), m_mpv->volume() / 100.0}
        });
    });

    connect(m_mpv, &MpvController::speedChanged, this, [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("Rate"), m_mpv->speed()}
        });
    });

    connect(m_playlist, &PlaylistModel::countChanged, this, [this]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("CanGoNext"), m_playlist->count() > 1},
            {QStringLiteral("CanGoPrevious"), m_playlist->count() > 1}
        });
    });

    connect(m_mpv, &MpvController::fileLoaded, this, [this, playerAdaptor]() {
        emitPlayerPropertiesChanged({
            {QStringLiteral("Metadata"), buildMetadata()},
            {QStringLiteral("PlaybackStatus"), currentPlaybackStatus()},
            {QStringLiteral("CanSeek"), m_mpv->duration() > 0.0}
        });
        emit playerAdaptor->Seeked(0);
    });
}

MprisController::~MprisController()
{
    if (!m_active) {
        return;
    }
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.unregisterObject(QString::fromLatin1(kMprisObjectPath));
        if (!m_serviceName.isEmpty()) {
            bus.unregisterService(m_serviceName);
        }
    }
}

void MprisController::emitPlayerPropertiesChanged(const QVariantMap &changed) const
{
    if (!m_active || changed.isEmpty()) {
        return;
    }

    QDBusMessage sig = QDBusMessage::createSignal(
        QString::fromLatin1(kMprisObjectPath),
        QString::fromLatin1(kMprisPropsIface),
        QStringLiteral("PropertiesChanged"));
    sig << QString::fromLatin1(kMprisPlayerIface)
        << changed
        << QStringList();
    QDBusConnection::sessionBus().send(sig);
}

QString MprisController::currentPlaybackStatus() const
{
    if (m_mpv == nullptr || !m_mpv->hasMedia()) {
        return QStringLiteral("Stopped");
    }
    return m_mpv->paused() ? QStringLiteral("Paused") : QStringLiteral("Playing");
}

QVariantMap MprisController::buildMetadata() const
{
    QVariantMap meta;
    if (m_mpv == nullptr || !m_mpv->hasMedia()) {
        meta.insert(
            QStringLiteral("mpris:trackid"),
            QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"))));
        return meta;
    }

    meta.insert(
        QStringLiteral("mpris:trackid"),
        QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/aisdevlab/SourceMediaPlayer/track/1"))));

    if (m_mpv->duration() > 0.0) {
        meta.insert(
            QStringLiteral("mpris:length"),
            static_cast<qlonglong>(std::llround(m_mpv->duration() * 1000000.0)));
    }

    if (!m_mpv->mediaTitle().isEmpty()) {
        meta.insert(QStringLiteral("xesam:title"), m_mpv->mediaTitle());
    }
    if (!m_mpv->artist().isEmpty()) {
        meta.insert(QStringLiteral("xesam:artist"), QStringList{m_mpv->artist()});
    }
    if (!m_mpv->album().isEmpty()) {
        meta.insert(QStringLiteral("xesam:album"), m_mpv->album());
    }

    const QString path = m_mpv->currentPath();
    if (!path.isEmpty()) {
        const QUrl url = path.contains(QStringLiteral("://"))
            ? QUrl(path)
            : QUrl::fromLocalFile(path);
        meta.insert(QStringLiteral("xesam:url"), url.toString());
    }

    return meta;
}

MprisRootAdaptor::MprisRootAdaptor(MprisController *controller)
    : QDBusAbstractAdaptor(controller)
    , m_controller(controller)
{
}

QString MprisRootAdaptor::identity() const
{
    return QStringLiteral("SourceMediaPlayer");
}

QString MprisRootAdaptor::desktopEntry() const
{
    return QStringLiteral("org.aisdevlab.SourceMediaPlayer");
}

QStringList MprisRootAdaptor::supportedUriSchemes() const
{
    return {QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("rtsp")};
}

QStringList MprisRootAdaptor::supportedMimeTypes() const
{
    return {
        QStringLiteral("video/mp4"),
        QStringLiteral("video/x-matroska"),
        QStringLiteral("video/webm"),
        QStringLiteral("video/x-msvideo"),
        QStringLiteral("video/quicktime"),
        QStringLiteral("audio/flac"),
        QStringLiteral("audio/mpeg"),
        QStringLiteral("audio/ogg"),
        QStringLiteral("audio/opus"),
        QStringLiteral("audio/wav"),
        QStringLiteral("audio/mp4")
    };
}

void MprisRootAdaptor::Raise()
{
    if (m_controller != nullptr) {
        emit m_controller->raiseRequested();
    }
}

void MprisRootAdaptor::Quit()
{
    QCoreApplication::quit();
}

MprisPlayerAdaptor::MprisPlayerAdaptor(MprisController *controller)
    : QDBusAbstractAdaptor(controller)
    , m_controller(controller)
{
}

QString MprisPlayerAdaptor::playbackStatus() const
{
    return m_controller != nullptr
        ? m_controller->currentPlaybackStatus()
        : QStringLiteral("Stopped");
}

double MprisPlayerAdaptor::rate() const
{
    return (m_controller != nullptr && m_controller->m_mpv != nullptr)
        ? m_controller->m_mpv->speed()
        : 1.0;
}

void MprisPlayerAdaptor::setRate(double rate)
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr) {
        m_controller->m_mpv->setSpeed(rate);
    }
}

double MprisPlayerAdaptor::volume() const
{
    return (m_controller != nullptr && m_controller->m_mpv != nullptr)
        ? m_controller->m_mpv->volume() / 100.0
        : 1.0;
}

void MprisPlayerAdaptor::setVolume(double volume)
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr && std::isfinite(volume)) {
        m_controller->m_mpv->setVolume(std::clamp(volume, 0.0, 2.0) * 100.0);
    }
}

qlonglong MprisPlayerAdaptor::position() const
{
    if (m_controller == nullptr || m_controller->m_mpv == nullptr) {
        return 0;
    }
    return static_cast<qlonglong>(std::llround(std::max(0.0, m_controller->m_mpv->position()) * 1000000.0));
}

QVariantMap MprisPlayerAdaptor::metadata() const
{
    return m_controller != nullptr ? m_controller->buildMetadata() : QVariantMap{};
}

bool MprisPlayerAdaptor::canGoNext() const
{
    return m_controller != nullptr && m_controller->m_playlist != nullptr && m_controller->m_playlist->count() > 1;
}

bool MprisPlayerAdaptor::canGoPrevious() const
{
    return canGoNext();
}

bool MprisPlayerAdaptor::canPlay() const
{
    return m_controller != nullptr && m_controller->m_mpv != nullptr && m_controller->m_mpv->hasMedia();
}

bool MprisPlayerAdaptor::canPause() const
{
    return canPlay();
}

bool MprisPlayerAdaptor::canSeek() const
{
    return canPlay() && m_controller->m_mpv->duration() > 0.0;
}

void MprisPlayerAdaptor::Play()
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr && m_controller->m_mpv->hasMedia()) {
        m_controller->m_mpv->setPaused(false);
    }
}

void MprisPlayerAdaptor::Pause()
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr && m_controller->m_mpv->hasMedia()) {
        m_controller->m_mpv->setPaused(true);
    }
}

void MprisPlayerAdaptor::PlayPause()
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr) {
        m_controller->m_mpv->togglePlayPause();
    }
}

void MprisPlayerAdaptor::Stop()
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr) {
        m_controller->m_mpv->stop();
    }
}

void MprisPlayerAdaptor::Next()
{
    if (m_controller != nullptr && m_controller->m_playlist != nullptr) {
        m_controller->m_playlist->next(false);
    }
}

void MprisPlayerAdaptor::Previous()
{
    if (m_controller != nullptr && m_controller->m_playlist != nullptr) {
        m_controller->m_playlist->previous();
    }
}

void MprisPlayerAdaptor::Seek(qlonglong offsetUs)
{
    if (m_controller != nullptr && m_controller->m_mpv != nullptr && canSeek()) {
        const double target = std::clamp(
            m_controller->m_mpv->position() + static_cast<double>(offsetUs) / 1000000.0,
            0.0,
            m_controller->m_mpv->duration());
        m_controller->m_mpv->seekAbsolute(target);
        emit Seeked(static_cast<qlonglong>(std::llround(target * 1000000.0)));
    }
}

void MprisPlayerAdaptor::SetPosition(const QDBusObjectPath &trackId, qlonglong posUs)
{
    Q_UNUSED(trackId);
    if (m_controller != nullptr && m_controller->m_mpv != nullptr && canSeek()) {
        const double target = std::clamp(
            static_cast<double>(posUs) / 1000000.0,
            0.0,
            m_controller->m_mpv->duration());
        m_controller->m_mpv->seekAbsolute(target);
        emit Seeked(static_cast<qlonglong>(std::llround(target * 1000000.0)));
    }
}

#else

MprisController::MprisController(MpvController *mpv, PlaylistModel *playlist, QObject *parent)
    : QObject(parent)
    , m_mpv(mpv)
    , m_playlist(playlist)
{
}

MprisController::~MprisController() = default;

#endif

} // namespace smp
