#pragma once

#include "engine/MpvTypes.hpp"

#include <QObject>
#include <QString>

namespace smp {

/**
 * Thread-safe Qt bridge around libmpv lifecycle, playback commands,
 * and property observation. All signals are emitted on the Qt GUI thread.
 */
class MpvController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY mediaTitleChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentPathChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY hasMediaChanged)
    Q_PROPERTY(bool eofReached READ eofReached NOTIFY eofReachedChanged)
    Q_PROPERTY(QString formattedPosition READ formattedPosition NOTIFY positionChanged)
    Q_PROPERTY(QString formattedDuration READ formattedDuration NOTIFY durationChanged)

public:
    explicit MpvController(QObject *parent = nullptr);
    ~MpvController() override;

    MpvController(const MpvController &) = delete;
    MpvController &operator=(const MpvController &) = delete;

    [[nodiscard]] bool paused() const noexcept { return m_paused; }
    [[nodiscard]] double position() const noexcept { return m_position; }
    [[nodiscard]] double duration() const noexcept { return m_duration; }
    [[nodiscard]] double volume() const noexcept { return m_volume; }
    [[nodiscard]] bool muted() const noexcept { return m_muted; }
    [[nodiscard]] double speed() const noexcept { return m_speed; }
    [[nodiscard]] QString mediaTitle() const { return m_mediaTitle; }
    [[nodiscard]] QString currentPath() const { return m_currentPath; }
    [[nodiscard]] bool hasMedia() const noexcept { return m_hasMedia; }
    [[nodiscard]] bool eofReached() const noexcept { return m_eofReached; }
    [[nodiscard]] bool renderReady() const noexcept { return m_renderReady; }
    [[nodiscard]] QString pendingMedia() const { return m_pendingMedia; }
    [[nodiscard]] QString formattedPosition() const { return formatTime(m_position); }
    [[nodiscard]] QString formattedDuration() const { return formatTime(m_duration); }

    [[nodiscard]] mpv_handle *rawHandle() const noexcept { return m_mpv.get(); }
    [[nodiscard]] void *nativeDisplay() const noexcept { return m_nativeDisplay; }
    [[nodiscard]] mpv_render_param_type nativeDisplayParamType() const noexcept
    {
        return m_nativeDisplayType;
    }

    Q_INVOKABLE void notifyRenderContextReady();
    Q_INVOKABLE void openMedia(const QString &source);
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void seekRelative(double deltaSeconds);
    Q_INVOKABLE void setVolume(double volume);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE void stop();
    [[nodiscard]] Q_INVOKABLE QString formatSeconds(double seconds) const;

signals:
    void pausedChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void mediaTitleChanged();
    void currentPathChanged();
    void hasMediaChanged();
    void eofReachedChanged();
    void fileLoaded();
    void playbackError(const QString &message);

private:
    enum class ObservedProp : std::uint64_t {
        Pause = 1,
        TimePos,
        Duration,
        Volume,
        Mute,
        Speed,
        MediaTitle,
        Path,
        EofReached,
        IdleActive
    };

    static void onMpvWakeup(void *ctx);
    void processEvents();
    void handlePropertyChange(const mpv_event_property *prop, std::uint64_t id);
    void captureNativeDisplay();
    void updateHasMedia();
    void startPlayback(const QString &resolvedSource);

    MpvHandlePtr m_mpv;
    void *m_nativeDisplay = nullptr;
    mpv_render_param_type m_nativeDisplayType = MPV_RENDER_PARAM_INVALID;

    bool m_paused = true;
    double m_position = 0.0;
    double m_duration = 0.0;
    double m_volume = 100.0;
    bool m_muted = false;
    double m_speed = 1.0;
    QString m_mediaTitle;
    QString m_currentPath;
    bool m_idleActive = true;
    bool m_hasMedia = false;
    bool m_eofReached = false;
    bool m_renderReady = false;
    QString m_pendingMedia;
};

} // namespace smp
