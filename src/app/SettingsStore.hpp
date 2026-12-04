#pragma once

#include "engine/FilterBuilder.hpp"

#include <QObject>
#include <QString>

#include <array>

namespace smp {

class MpvController;
class PlaylistModel;

/**
 * INI-backed application settings store persisted under AppConfigLocation
 * (or an explicit path in unit tests). All persisted values are bounds-clamped
 * on read and write.
 */
class SettingsStore : public QObject {
    Q_OBJECT

    Q_PROPERTY(int windowWidth READ windowWidth NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowHeight READ windowHeight NOTIFY windowGeometryChanged)
    Q_PROPERTY(QString openSubtitlesApiKey READ openSubtitlesApiKey WRITE setOpenSubtitlesApiKey NOTIFY openSubtitlesApiKeyChanged)
    Q_PROPERTY(QString themeAccent READ themeAccent WRITE setThemeAccent NOTIFY appearanceChanged)
    Q_PROPERTY(QString wheelAction READ wheelAction WRITE setWheelAction NOTIFY appearanceChanged)
    Q_PROPERTY(QString scriptsDir READ scriptsDir CONSTANT)

public:
    explicit SettingsStore(const QString &iniPath = {}, QObject *parent = nullptr);
    ~SettingsStore() override = default;

    SettingsStore(const SettingsStore &) = delete;
    SettingsStore &operator=(const SettingsStore &) = delete;

    [[nodiscard]] QString filePath() const { return m_filePath; }
    [[nodiscard]] double volume() const noexcept { return m_volume; }
    [[nodiscard]] bool muted() const noexcept { return m_muted; }
    [[nodiscard]] double speed() const noexcept { return m_speed; }
    [[nodiscard]] int repeatMode() const noexcept { return m_repeatMode; }
    [[nodiscard]] bool shuffle() const noexcept { return m_shuffle; }
    [[nodiscard]] QString eqPreset() const { return m_eqPreset; }
    [[nodiscard]] std::array<double, FilterBuilder::kEqBandCount> eqBands() const noexcept { return m_eqBands; }
    [[nodiscard]] bool loudnessNorm() const noexcept { return m_loudnessNorm; }
    [[nodiscard]] QString replayGainMode() const { return m_replayGainMode; }
    [[nodiscard]] QString audioChannels() const { return m_audioChannels; }
    [[nodiscard]] bool audioPassthrough() const noexcept { return m_audioPassthrough; }
    [[nodiscard]] QString audioDevice() const { return m_audioDevice; }
    [[nodiscard]] QString shaderPreset() const { return m_shaderPreset; }
    [[nodiscard]] QString customShaderPath() const { return m_customShaderPath; }
    [[nodiscard]] bool deband() const noexcept { return m_deband; }
    [[nodiscard]] bool deinterlace() const noexcept { return m_deinterlace; }
    [[nodiscard]] QString toneMapping() const { return m_toneMapping; }
    [[nodiscard]] QString hwdecMode() const { return m_hwdecMode; }
    [[nodiscard]] double subScale() const noexcept { return m_subScale; }
    [[nodiscard]] int subPos() const noexcept { return m_subPos; }
    [[nodiscard]] QString subFont() const { return m_subFont; }
    [[nodiscard]] QString subColor() const { return m_subColor; }
    [[nodiscard]] double subBorderSize() const noexcept { return m_subBorderSize; }
    [[nodiscard]] double subBackOpacity() const noexcept { return m_subBackOpacity; }
    [[nodiscard]] int windowWidth() const noexcept { return m_windowWidth; }
    [[nodiscard]] int windowHeight() const noexcept { return m_windowHeight; }
    [[nodiscard]] QString openSubtitlesApiKey() const { return m_openSubtitlesApiKey; }
    [[nodiscard]] QString themeAccent() const { return m_themeAccent; }
    [[nodiscard]] QString wheelAction() const { return m_wheelAction; }
    [[nodiscard]] QString scriptsDir() const;

    void applyTo(MpvController &mpv, PlaylistModel &playlist) const;
    void bindTo(MpvController &mpv, PlaylistModel &playlist);

    Q_INVOKABLE void saveWindowSize(int width, int height);
    Q_INVOKABLE void setOpenSubtitlesApiKey(const QString &apiKey);
    Q_INVOKABLE void setThemeAccent(const QString &accent);
    Q_INVOKABLE void setWheelAction(const QString &action);
    Q_INVOKABLE void openScriptsFolder() const;

signals:
    void windowGeometryChanged();
    void openSubtitlesApiKeyChanged();
    void appearanceChanged();

private:
    void load();
    void save();

    QString m_filePath;

    double m_volume = 100.0;
    bool m_muted = false;
    double m_speed = 1.0;
    int m_repeatMode = 0;
    bool m_shuffle = false;

    QString m_eqPreset = QStringLiteral("flat");
    std::array<double, FilterBuilder::kEqBandCount> m_eqBands{};
    bool m_loudnessNorm = false;
    QString m_replayGainMode = QStringLiteral("no");
    QString m_audioChannels = QStringLiteral("auto");
    bool m_audioPassthrough = false;
    QString m_audioDevice = QStringLiteral("auto");
    QString m_shaderPreset = QStringLiteral("none");
    QString m_customShaderPath;
    bool m_deband = false;
    bool m_deinterlace = false;
    QString m_toneMapping = QStringLiteral("auto");
    QString m_hwdecMode = QStringLiteral("auto-safe");
    double m_subScale = 1.0;
    int m_subPos = 100;
    QString m_subFont;
    QString m_subColor = QStringLiteral("#FFFFFF");
    double m_subBorderSize = 2.5;
    double m_subBackOpacity = 0.0;

    int m_windowWidth = 1280;
    int m_windowHeight = 720;
    QString m_openSubtitlesApiKey;
    QString m_themeAccent = QStringLiteral("blue");
    QString m_wheelAction = QStringLiteral("volume");
};

} // namespace smp
