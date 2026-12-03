#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#endif

namespace smp {

class MpvController;
class PlaylistModel;

/**
 * OS Now-Playing & hardware media-key controller.
 * Implements MPRIS2 over D-Bus on Linux and acts as a clean no-op elsewhere.
 */
class MprisController : public QObject {
    Q_OBJECT

public:
    MprisController(MpvController *mpv, PlaylistModel *playlist, QObject *parent = nullptr);
    ~MprisController() override;

    MprisController(const MprisController &) = delete;
    MprisController &operator=(const MprisController &) = delete;

    [[nodiscard]] bool isActive() const noexcept { return m_active; }
    [[nodiscard]] QString serviceName() const { return m_serviceName; }

signals:
    void raiseRequested();

private:
#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)
    void emitPlayerPropertiesChanged(const QVariantMap &changed) const;
    [[nodiscard]] QVariantMap buildMetadata() const;
    [[nodiscard]] QString currentPlaybackStatus() const;

    friend class MprisRootAdaptor;
    friend class MprisPlayerAdaptor;
#endif

    MpvController *m_mpv = nullptr;
    PlaylistModel *m_playlist = nullptr;
    bool m_active = false;
    QString m_serviceName;
};

#if defined(Q_OS_LINUX) && defined(SMP_HAS_DBUS)

class MprisRootAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")

    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    explicit MprisRootAdaptor(MprisController *controller);

    [[nodiscard]] bool canQuit() const noexcept { return true; }
    [[nodiscard]] bool canRaise() const noexcept { return true; }
    [[nodiscard]] bool hasTrackList() const noexcept { return false; }
    [[nodiscard]] QString identity() const;
    [[nodiscard]] QString desktopEntry() const;
    [[nodiscard]] QStringList supportedUriSchemes() const;
    [[nodiscard]] QStringList supportedMimeTypes() const;

public slots:
    void Raise();
    void Quit();

private:
    MprisController *m_controller = nullptr;
};

class MprisPlayerAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")

    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(double MinimumRate READ minimumRate CONSTANT)
    Q_PROPERTY(double MaximumRate READ maximumRate CONSTANT)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl CONSTANT)

public:
    explicit MprisPlayerAdaptor(MprisController *controller);

    [[nodiscard]] QString playbackStatus() const;
    [[nodiscard]] double rate() const;
    void setRate(double rate);
    [[nodiscard]] double minimumRate() const noexcept { return 0.25; }
    [[nodiscard]] double maximumRate() const noexcept { return 4.0; }
    [[nodiscard]] double volume() const;
    void setVolume(double volume);
    [[nodiscard]] qlonglong position() const;
    [[nodiscard]] QVariantMap metadata() const;
    [[nodiscard]] bool canGoNext() const;
    [[nodiscard]] bool canGoPrevious() const;
    [[nodiscard]] bool canPlay() const;
    [[nodiscard]] bool canPause() const;
    [[nodiscard]] bool canSeek() const;
    [[nodiscard]] bool canControl() const noexcept { return true; }

public slots:
    void Play();
    void Pause();
    void PlayPause();
    void Stop();
    void Next();
    void Previous();
    void Seek(qlonglong offsetUs);
    void SetPosition(const QDBusObjectPath &trackId, qlonglong posUs);

signals:
    void Seeked(qlonglong Position);

private:
    MprisController *m_controller = nullptr;
};

#endif

} // namespace smp
