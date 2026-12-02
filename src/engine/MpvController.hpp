#pragma once

#include "engine/MpvTypes.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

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
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int activeAudioId READ activeAudioId NOTIFY activeTracksChanged)
    Q_PROPERTY(int activeSubtitleId READ activeSubtitleId NOTIFY activeTracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentChapter READ currentChapter NOTIFY currentChapterChanged)
    Q_PROPERTY(double abLoopA READ abLoopA NOTIFY abLoopChanged)
    Q_PROPERTY(double abLoopB READ abLoopB NOTIFY abLoopChanged)
    Q_PROPERTY(bool abLoopActive READ abLoopActive NOTIFY abLoopChanged)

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
    [[nodiscard]] QVariantList audioTracks() const { return m_audioTracks; }
    [[nodiscard]] QVariantList subtitleTracks() const { return m_subtitleTracks; }
    [[nodiscard]] int activeAudioId() const noexcept { return m_activeAudioId; }
    [[nodiscard]] int activeSubtitleId() const noexcept { return m_activeSubtitleId; }
    [[nodiscard]] QVariantList chapters() const { return m_chapters; }
    [[nodiscard]] int currentChapter() const noexcept { return m_currentChapter; }
    [[nodiscard]] double abLoopA() const noexcept { return m_abLoopA; }
    [[nodiscard]] double abLoopB() const noexcept { return m_abLoopB; }
    [[nodiscard]] bool abLoopActive() const noexcept
    {
        return m_abLoopA >= 0.0 && m_abLoopB > m_abLoopA;
    }

    [[nodiscard]] mpv_handle *rawHandle() const noexcept { return m_mpv.get(); }
    [[nodiscard]] void *nativeDisplay() const noexcept { return m_nativeDisplay; }
    [[nodiscard]] mpv_render_param_type nativeDisplayParamType() const noexcept
    {
        return m_nativeDisplayType;
    }

    Q_INVOKABLE void notifyRenderContextReady();
    Q_INVOKABLE void notifyRenderContextReleased();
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
    Q_INVOKABLE void setAudioTrack(int trackId);
    Q_INVOKABLE void setSubtitleTrack(int trackId);
    Q_INVOKABLE void cycleAudioTrack();
    Q_INVOKABLE void cycleSubtitleTrack();
    Q_INVOKABLE void addSubtitleFile(const QString &source);
    Q_INVOKABLE void jumpToChapter(int chapterIndex);
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    Q_INVOKABLE void frameStep();
    Q_INVOKABLE void frameBackStep();
    Q_INVOKABLE void setAbLoopA();
    Q_INVOKABLE void setAbLoopB();
    Q_INVOKABLE void clearAbLoop();
    Q_INVOKABLE QString cycleAbLoop();
    [[nodiscard]] Q_INVOKABLE QVariantMap queryPlaybackStats() const;
    [[nodiscard]] Q_INVOKABLE QString chapterTitleAt(double seconds) const;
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
    void tracksChanged();
    void activeTracksChanged();
    void chaptersChanged();
    void currentChapterChanged();
    void abLoopChanged();
    void fileLoaded();
    void mediaFinished();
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
        IdleActive,
        TrackList,
        Aid,
        Sid,
        ChapterList,
        Chapter,
        AbLoopA,
        AbLoopB
    };

    static void onMpvWakeup(void *ctx);
    void processEvents();
    void handlePropertyChange(const mpv_event_property *prop, std::uint64_t id);
    void captureNativeDisplay();
    void updateHasMedia();
    void startPlayback(const QString &resolvedSource);
    void refreshTrackList();
    void refreshChapterList();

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
    bool m_needsVideoReinit = false;
    QString m_pendingMedia;
    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    int m_activeAudioId = 0;
    int m_activeSubtitleId = 0;
    QVariantList m_chapters;
    int m_currentChapter = -1;
    double m_abLoopA = -1.0;
    double m_abLoopB = -1.0;
};

} // namespace smp
