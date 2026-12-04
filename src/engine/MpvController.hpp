#pragma once

#include "engine/FilterBuilder.hpp"
#include "engine/MpvTypes.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <array>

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
    Q_PROPERTY(bool isAudioOnly READ isAudioOnly NOTIFY audioOnlyChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY metadataChanged)
    Q_PROPERTY(QString album READ album NOTIFY metadataChanged)
    Q_PROPERTY(QString audioSpecSummary READ audioSpecSummary NOTIFY metadataChanged)
    Q_PROPERTY(bool eofReached READ eofReached NOTIFY eofReachedChanged)
    Q_PROPERTY(QString formattedPosition READ formattedPosition NOTIFY positionChanged)
    Q_PROPERTY(QString formattedDuration READ formattedDuration NOTIFY durationChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int activeAudioId READ activeAudioId NOTIFY activeTracksChanged)
    Q_PROPERTY(int activeSubtitleId READ activeSubtitleId NOTIFY activeTracksChanged)
    Q_PROPERTY(int activeSecondarySubtitleId READ activeSecondarySubtitleId NOTIFY activeTracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentChapter READ currentChapter NOTIFY currentChapterChanged)
    Q_PROPERTY(double abLoopA READ abLoopA NOTIFY abLoopChanged)
    Q_PROPERTY(double abLoopB READ abLoopB NOTIFY abLoopChanged)
    Q_PROPERTY(bool abLoopActive READ abLoopActive NOTIFY abLoopChanged)

    // Video Studio
    Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY videoStudioChanged)
    Q_PROPERTY(int contrast READ contrast WRITE setContrast NOTIFY videoStudioChanged)
    Q_PROPERTY(int saturation READ saturation WRITE setSaturation NOTIFY videoStudioChanged)
    Q_PROPERTY(int gamma READ gamma WRITE setGamma NOTIFY videoStudioChanged)
    Q_PROPERTY(int hue READ hue WRITE setHue NOTIFY videoStudioChanged)
    Q_PROPERTY(QString aspectRatio READ aspectRatio WRITE setAspectRatio NOTIFY videoStudioChanged)
    Q_PROPERTY(double videoZoom READ videoZoom WRITE setVideoZoom NOTIFY videoStudioChanged)
    Q_PROPERTY(double videoPanX READ videoPanX WRITE setVideoPanX NOTIFY videoStudioChanged)
    Q_PROPERTY(double videoPanY READ videoPanY WRITE setVideoPanY NOTIFY videoStudioChanged)
    Q_PROPERTY(int videoRotate READ videoRotate WRITE setVideoRotate NOTIFY videoStudioChanged)
    Q_PROPERTY(bool flipHorizontal READ flipHorizontal WRITE setFlipHorizontal NOTIFY videoStudioChanged)
    Q_PROPERTY(bool flipVertical READ flipVertical WRITE setFlipVertical NOTIFY videoStudioChanged)
    Q_PROPERTY(bool deband READ deband WRITE setDeband NOTIFY videoStudioChanged)
    Q_PROPERTY(bool deinterlace READ deinterlace WRITE setDeinterlace NOTIFY videoStudioChanged)
    Q_PROPERTY(QString toneMapping READ toneMapping WRITE setToneMapping NOTIFY videoStudioChanged)
    Q_PROPERTY(QString hwdecMode READ hwdecMode WRITE setHwdecMode NOTIFY videoStudioChanged)
    Q_PROPERTY(QString shaderPreset READ shaderPreset WRITE setShaderPreset NOTIFY videoStudioChanged)
    Q_PROPERTY(QString customShaderPath READ customShaderPath NOTIFY videoStudioChanged)

    // Audio Studio
    Q_PROPERTY(QVariantList eqBands READ eqBands NOTIFY audioStudioChanged)
    Q_PROPERTY(QString eqPreset READ eqPreset NOTIFY audioStudioChanged)
    Q_PROPERTY(bool loudnessNorm READ loudnessNorm WRITE setLoudnessNorm NOTIFY audioStudioChanged)
    Q_PROPERTY(double audioDelay READ audioDelay WRITE setAudioDelay NOTIFY audioStudioChanged)
    Q_PROPERTY(QString replayGainMode READ replayGainMode WRITE setReplayGainMode NOTIFY audioStudioChanged)
    Q_PROPERTY(QString audioChannels READ audioChannels WRITE setAudioChannels NOTIFY audioStudioChanged)
    Q_PROPERTY(bool audioPassthrough READ audioPassthrough WRITE setAudioPassthrough NOTIFY audioStudioChanged)
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioDevicesChanged)
    Q_PROPERTY(QString activeAudioDevice READ activeAudioDevice WRITE setAudioDevice NOTIFY audioStudioChanged)

    // Subtitle Studio
    Q_PROPERTY(double subDelay READ subDelay WRITE setSubDelay NOTIFY subtitleStudioChanged)
    Q_PROPERTY(double subScale READ subScale WRITE setSubScale NOTIFY subtitleStudioChanged)
    Q_PROPERTY(int subPos READ subPos WRITE setSubPos NOTIFY subtitleStudioChanged)
    Q_PROPERTY(QString subFont READ subFont WRITE setSubFont NOTIFY subtitleStudioChanged)
    Q_PROPERTY(QString subColor READ subColor WRITE setSubColor NOTIFY subtitleStudioChanged)
    Q_PROPERTY(double subBorderSize READ subBorderSize WRITE setSubBorderSize NOTIFY subtitleStudioChanged)
    Q_PROPERTY(double subBackOpacity READ subBackOpacity WRITE setSubBackOpacity NOTIFY subtitleStudioChanged)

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
    [[nodiscard]] bool isAudioOnly() const noexcept { return m_isAudioOnly; }
    [[nodiscard]] QString artist() const { return m_artist; }
    [[nodiscard]] QString album() const { return m_album; }
    [[nodiscard]] QString audioSpecSummary() const { return m_audioSpecSummary; }
    [[nodiscard]] bool eofReached() const noexcept { return m_eofReached; }
    [[nodiscard]] bool renderReady() const noexcept { return m_renderReady; }
    [[nodiscard]] QString pendingMedia() const { return m_pendingMedia; }
    [[nodiscard]] QString formattedPosition() const { return formatTime(m_position); }
    [[nodiscard]] QString formattedDuration() const { return formatTime(m_duration); }
    [[nodiscard]] QVariantList audioTracks() const { return m_audioTracks; }
    [[nodiscard]] QVariantList subtitleTracks() const { return m_subtitleTracks; }
    [[nodiscard]] int activeAudioId() const noexcept { return m_activeAudioId; }
    [[nodiscard]] int activeSubtitleId() const noexcept { return m_activeSubtitleId; }
    [[nodiscard]] int activeSecondarySubtitleId() const noexcept { return m_activeSecondarySubtitleId; }
    [[nodiscard]] QVariantList chapters() const { return m_chapters; }
    [[nodiscard]] int currentChapter() const noexcept { return m_currentChapter; }
    [[nodiscard]] double abLoopA() const noexcept { return m_abLoopA; }
    [[nodiscard]] double abLoopB() const noexcept { return m_abLoopB; }
    [[nodiscard]] bool abLoopActive() const noexcept
    {
        return m_abLoopA >= 0.0 && m_abLoopB > m_abLoopA;
    }

    // Video Studio getters
    [[nodiscard]] int brightness() const noexcept { return m_brightness; }
    [[nodiscard]] int contrast() const noexcept { return m_contrast; }
    [[nodiscard]] int saturation() const noexcept { return m_saturation; }
    [[nodiscard]] int gamma() const noexcept { return m_gamma; }
    [[nodiscard]] int hue() const noexcept { return m_hue; }
    [[nodiscard]] QString aspectRatio() const { return m_aspectRatio; }
    [[nodiscard]] double videoZoom() const noexcept { return m_videoZoom; }
    [[nodiscard]] double videoPanX() const noexcept { return m_videoPanX; }
    [[nodiscard]] double videoPanY() const noexcept { return m_videoPanY; }
    [[nodiscard]] int videoRotate() const noexcept { return m_videoRotate; }
    [[nodiscard]] bool flipHorizontal() const noexcept { return m_flipHorizontal; }
    [[nodiscard]] bool flipVertical() const noexcept { return m_flipVertical; }
    [[nodiscard]] bool deband() const noexcept { return m_deband; }
    [[nodiscard]] bool deinterlace() const noexcept { return m_deinterlace; }
    [[nodiscard]] QString toneMapping() const { return m_toneMapping; }
    [[nodiscard]] QString hwdecMode() const { return m_hwdecMode; }
    [[nodiscard]] QString shaderPreset() const { return m_shaderPreset; }
    [[nodiscard]] QString customShaderPath() const { return m_customShaderPath; }

    // Audio Studio getters
    [[nodiscard]] QVariantList eqBands() const;
    [[nodiscard]] QString eqPreset() const { return m_eqPreset; }
    [[nodiscard]] bool loudnessNorm() const noexcept { return m_loudnessNorm; }
    [[nodiscard]] double audioDelay() const noexcept { return m_audioDelay; }
    [[nodiscard]] QString replayGainMode() const { return m_replayGainMode; }
    [[nodiscard]] QString audioChannels() const { return m_audioChannels; }
    [[nodiscard]] bool audioPassthrough() const noexcept { return m_audioPassthrough; }
    [[nodiscard]] QVariantList audioDevices() const { return m_audioDevices; }
    [[nodiscard]] QString activeAudioDevice() const { return m_activeAudioDevice; }

    // Subtitle Studio getters
    [[nodiscard]] double subDelay() const noexcept { return m_subDelay; }
    [[nodiscard]] double subScale() const noexcept { return m_subScale; }
    [[nodiscard]] int subPos() const noexcept { return m_subPos; }
    [[nodiscard]] QString subFont() const { return m_subFont; }
    [[nodiscard]] QString subColor() const { return m_subColor; }
    [[nodiscard]] double subBorderSize() const noexcept { return m_subBorderSize; }
    [[nodiscard]] double subBackOpacity() const noexcept { return m_subBackOpacity; }

    [[nodiscard]] mpv_handle *rawHandle() const noexcept { return m_mpv.get(); }
    [[nodiscard]] void *nativeDisplay() const noexcept { return m_nativeDisplay; }
    [[nodiscard]] mpv_render_param_type nativeDisplayParamType() const noexcept
    {
        return m_nativeDisplayType;
    }

    Q_INVOKABLE void notifyRenderContextReady();
    Q_INVOKABLE void notifyRenderContextReleased();
    Q_INVOKABLE void setYtdlFormat(const QString &formatExpr);
    Q_INVOKABLE void setYtDlpPath(const QString &binaryPath);
    Q_INVOKABLE void openMedia(const QString &source);
    Q_INVOKABLE void openDiscFolder(const QString &folderPath);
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
    Q_INVOKABLE void setSecondarySubtitleTrack(int trackId);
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

    // Video Studio controls
    Q_INVOKABLE void setBrightness(int value);
    Q_INVOKABLE void setContrast(int value);
    Q_INVOKABLE void setSaturation(int value);
    Q_INVOKABLE void setGamma(int value);
    Q_INVOKABLE void setHue(int value);
    Q_INVOKABLE void setAspectRatio(const QString &ratio);
    Q_INVOKABLE void setVideoZoom(double zoom);
    Q_INVOKABLE void setVideoPanX(double panX);
    Q_INVOKABLE void setVideoPanY(double panY);
    Q_INVOKABLE void setVideoRotate(int degrees);
    Q_INVOKABLE void rotateClockwise();
    Q_INVOKABLE void setFlipHorizontal(bool flip);
    Q_INVOKABLE void setFlipVertical(bool flip);
    Q_INVOKABLE void setDeband(bool enabled);
    Q_INVOKABLE void setDeinterlace(bool enabled);
    Q_INVOKABLE void setToneMapping(const QString &mode);
    Q_INVOKABLE void setHwdecMode(const QString &mode);
    Q_INVOKABLE void setShaderPreset(const QString &preset);
    Q_INVOKABLE void setCustomShaderPath(const QString &path);
    Q_INVOKABLE void resetVideoStudio();

    // Audio Studio controls
    Q_INVOKABLE void setEqBand(int index, double gainDb);
    Q_INVOKABLE void applyEqPreset(const QString &preset);
    Q_INVOKABLE void setLoudnessNorm(bool enabled);
    Q_INVOKABLE void setAudioDelay(double seconds);
    Q_INVOKABLE void adjustAudioDelay(double deltaSeconds);
    Q_INVOKABLE void setReplayGainMode(const QString &mode);
    Q_INVOKABLE void setAudioChannels(const QString &channels);
    Q_INVOKABLE void setAudioPassthrough(bool enabled);
    Q_INVOKABLE void setAudioDevice(const QString &deviceName);
    Q_INVOKABLE void resetAudioStudio();

    // Subtitle Studio controls
    Q_INVOKABLE void setSubDelay(double seconds);
    Q_INVOKABLE void adjustSubDelay(double deltaSeconds);
    Q_INVOKABLE void setSubScale(double scale);
    Q_INVOKABLE void setSubPos(int pos);
    Q_INVOKABLE void setSubFont(const QString &fontFamily);
    Q_INVOKABLE void setSubColor(const QString &hexColor);
    Q_INVOKABLE void setSubBorderSize(double size);
    Q_INVOKABLE void setSubBackOpacity(double opacity);
    Q_INVOKABLE void resetSubtitleStudio();

    Q_INVOKABLE QString takeScreenshot();
    Q_INVOKABLE void copyToClipboard(const QString &text) const;
    [[nodiscard]] static QString sanitizeDisplayTitle(const QString &rawTitle, const QString &mediaPath);
    [[nodiscard]] Q_INVOKABLE QVariantMap queryPlaybackStats() const;
    [[nodiscard]] Q_INVOKABLE QVariantMap queryMediaInfo() const;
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
    void audioOnlyChanged();
    void metadataChanged();
    void screenshotSaved(const QString &path);
    void eofReachedChanged();
    void tracksChanged();
    void activeTracksChanged();
    void chaptersChanged();
    void currentChapterChanged();
    void abLoopChanged();
    void videoStudioChanged();
    void audioStudioChanged();
    void audioDevicesChanged();
    void subtitleStudioChanged();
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
        SecondarySid,
        ChapterList,
        Chapter,
        AbLoopA,
        AbLoopB,
        Metadata,
        AudioDeviceList,
        AudioDevice
    };

    static void onMpvWakeup(void *ctx);
    void processEvents();
    void handlePropertyChange(const mpv_event_property *prop, std::uint64_t id);
    void captureNativeDisplay();
    void updateHasMedia();
    void startPlayback(const QString &resolvedSource);
    void refreshTrackList();
    void refreshChapterList();
    void refreshMetadata();
    void refreshAudioDevices();
    void refreshDisplayTitle();
    void applyAudioFilters();
    void applyVideoFilters();
    void setIntProp(const char *name, int value);
    void setDoubleProp(const char *name, double value);
    void setFlagProp(const char *name, bool enabled);
    void setStringProp(const char *name, const QString &value);
    [[nodiscard]] QString materializeShader(const QString &presetName) const;

    MpvHandlePtr m_mpv;
    void *m_nativeDisplay = nullptr;
    mpv_render_param_type m_nativeDisplayType = MPV_RENDER_PARAM_INVALID;

    bool m_paused = true;
    double m_position = 0.0;
    double m_duration = 0.0;
    double m_volume = 100.0;
    bool m_muted = false;
    double m_speed = 1.0;
    QString m_rawMediaTitle;
    QString m_mediaTitle;
    QString m_currentPath;
    bool m_idleActive = true;
    bool m_hasMedia = false;
    bool m_isAudioOnly = false;
    QString m_artist;
    QString m_album;
    QString m_audioSpecSummary;
    QString m_pendingScreenshotPath;
    bool m_eofReached = false;
    bool m_sawHttp403 = false;
    bool m_renderReady = false;
    bool m_needsVideoReinit = false;
    QString m_pendingMedia;
    QString m_ytdlFormat = QStringLiteral("bestvideo+bestaudio/best");
    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    int m_activeAudioId = 0;
    int m_activeSubtitleId = 0;
    int m_activeSecondarySubtitleId = 0;
    QVariantList m_chapters;
    int m_currentChapter = -1;
    double m_abLoopA = -1.0;
    double m_abLoopB = -1.0;

    // Video Studio state
    int m_brightness = 0;
    int m_contrast = 0;
    int m_saturation = 0;
    int m_gamma = 0;
    int m_hue = 0;
    QString m_aspectRatio = QStringLiteral("auto");
    double m_videoZoom = 0.0;
    double m_videoPanX = 0.0;
    double m_videoPanY = 0.0;
    int m_videoRotate = 0;
    bool m_flipHorizontal = false;
    bool m_flipVertical = false;
    bool m_deband = false;
    bool m_deinterlace = false;
    QString m_toneMapping = QStringLiteral("auto");
    QString m_hwdecMode = QStringLiteral("auto-safe");
    QString m_shaderPreset = QStringLiteral("none");
    QString m_customShaderPath;

    // Audio Studio state
    std::array<double, FilterBuilder::kEqBandCount> m_eqBands{};
    QString m_eqPreset = QStringLiteral("flat");
    bool m_loudnessNorm = false;
    double m_audioDelay = 0.0;
    QString m_replayGainMode = QStringLiteral("no");
    QString m_audioChannels = QStringLiteral("auto");
    bool m_audioPassthrough = false;
    QVariantList m_audioDevices;
    QString m_activeAudioDevice = QStringLiteral("auto");

    // Subtitle Studio state
    double m_subDelay = 0.0;
    double m_subScale = 1.0;
    int m_subPos = 100;
    QString m_subFont;
    QString m_subColor = QStringLiteral("#FFFFFF");
    double m_subBorderSize = 2.5;
    double m_subBackOpacity = 0.0;
};

} // namespace smp
