#include "app/SettingsStore.hpp"

#include "engine/MpvController.hpp"
#include "library/PlaylistModel.hpp"

#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

#include <algorithm>
#include <cmath>

namespace smp {

namespace {

QString defaultSettingsPath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.config/SourceMediaPlayer");
    }
    return QDir(base).filePath(QStringLiteral("settings.ini"));
}

QString normalizeEqPreset(const QString &preset)
{
    const QString cleaned = preset.trimmed().toLower();
    if (cleaned == QLatin1String("cinema")
        || cleaned == QLatin1String("vocal")
        || cleaned == QLatin1String("night")
        || cleaned == QLatin1String("bass")
        || cleaned == QLatin1String("custom")) {
        return cleaned;
    }
    return QStringLiteral("flat");
}

QString normalizeReplayGain(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    if (cleaned == QLatin1String("track") || cleaned == QLatin1String("album")) {
        return cleaned;
    }
    return QStringLiteral("no");
}

QString normalizeShaderPreset(const QString &preset)
{
    const QString cleaned = preset.trimmed().toLower();
    if (cleaned == QLatin1String("cinema_sharpen")
        || cleaned == QLatin1String("vivid_detail")
        || cleaned == QLatin1String("custom")) {
        return cleaned;
    }
    return QStringLiteral("none");
}

QString normalizeToneMapping(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    if (cleaned == QLatin1String("bt.2446a")
        || cleaned == QLatin1String("hable")
        || cleaned == QLatin1String("clip")) {
        return cleaned;
    }
    return QStringLiteral("auto");
}

QString normalizeHwdecMode(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    if (cleaned == QLatin1String("auto-copy") || cleaned == QLatin1String("no")) {
        return cleaned;
    }
    return QStringLiteral("auto-safe");
}

QString normalizeAudioChannels(const QString &channels)
{
    const QString cleaned = channels.trimmed().toLower();
    if (cleaned == QLatin1String("stereo")
        || cleaned == QLatin1String("5.1")
        || cleaned == QLatin1String("7.1")) {
        return cleaned;
    }
    return QStringLiteral("auto");
}

QString normalizeThemeAccent(const QString &accent)
{
    const QString cleaned = accent.trimmed().toLower();
    if (cleaned == QLatin1String("amber")
        || cleaned == QLatin1String("emerald")
        || cleaned == QLatin1String("crimson")
        || cleaned == QLatin1String("violet")) {
        return cleaned;
    }
    return QStringLiteral("blue");
}

QString normalizeWheelAction(const QString &action)
{
    const QString cleaned = action.trimmed().toLower();
    if (cleaned == QLatin1String("seek") || cleaned == QLatin1String("none")) {
        return cleaned;
    }
    return QStringLiteral("volume");
}

QString normalizeHexColor(const QString &color)
{
    const QColor parsed(color.trimmed());
    return parsed.isValid() ? parsed.name(QColor::HexRgb).toUpper() : QStringLiteral("#FFFFFF");
}

double clampFinite(double val, double lo, double hi, double fallback)
{
    return std::isfinite(val) ? std::clamp(val, lo, hi) : fallback;
}

} // namespace

SettingsStore::SettingsStore(const QString &iniPath, QObject *parent)
    : QObject(parent)
    , m_filePath(iniPath.trimmed().isEmpty() ? defaultSettingsPath() : iniPath.trimmed())
{
    load();
}

void SettingsStore::load()
{
    QSettings settings(m_filePath, QSettings::IniFormat);

    bool ok = false;
    const double rawVol = settings.value(QStringLiteral("playback/volume"), 100.0).toDouble(&ok);
    m_volume = ok ? clampFinite(rawVol, 0.0, 200.0, 100.0) : 100.0;
    m_muted = settings.value(QStringLiteral("playback/muted"), false).toBool();

    const double rawSpeed = settings.value(QStringLiteral("playback/speed"), 1.0).toDouble(&ok);
    m_speed = ok ? clampFinite(rawSpeed, 0.25, 4.0, 1.0) : 1.0;

    m_repeatMode = std::clamp(settings.value(QStringLiteral("playback/repeatMode"), 0).toInt(), 0, 2);
    m_shuffle = settings.value(QStringLiteral("playback/shuffle"), false).toBool();

    m_eqPreset = normalizeEqPreset(
        settings.value(QStringLiteral("studio/eqPreset"), QStringLiteral("flat")).toString());
    m_eqBands.fill(0.0);
    const QStringList bandParts = settings.value(QStringLiteral("studio/eqBands")).toString()
                                      .split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (bandParts.size() == FilterBuilder::kEqBandCount) {
        for (int i = 0; i < FilterBuilder::kEqBandCount; ++i) {
            bool bandOk = false;
            const double gain = bandParts.at(i).trimmed().toDouble(&bandOk);
            m_eqBands[static_cast<std::size_t>(i)] =
                bandOk ? clampFinite(gain, -12.0, 12.0, 0.0) : 0.0;
        }
    }

    m_loudnessNorm = settings.value(QStringLiteral("studio/loudnessNorm"), false).toBool();
    m_replayGainMode = normalizeReplayGain(
        settings.value(QStringLiteral("studio/replayGainMode"), QStringLiteral("no")).toString());
    m_audioChannels = normalizeAudioChannels(
        settings.value(QStringLiteral("studio/audioChannels"), QStringLiteral("auto")).toString());
    m_audioPassthrough = settings.value(QStringLiteral("studio/audioPassthrough"), false).toBool();
    m_audioDevice = settings.value(QStringLiteral("studio/audioDevice"), QStringLiteral("auto")).toString().trimmed();
    if (m_audioDevice.isEmpty()) {
        m_audioDevice = QStringLiteral("auto");
    }
    m_shaderPreset = normalizeShaderPreset(
        settings.value(QStringLiteral("studio/shaderPreset"), QStringLiteral("none")).toString());
    m_customShaderPath = settings.value(QStringLiteral("studio/customShaderPath")).toString().trimmed();
    m_deband = settings.value(QStringLiteral("studio/deband"), false).toBool();
    m_deinterlace = settings.value(QStringLiteral("studio/deinterlace"), false).toBool();
    m_toneMapping = normalizeToneMapping(
        settings.value(QStringLiteral("studio/toneMapping"), QStringLiteral("auto")).toString());
    m_hwdecMode = normalizeHwdecMode(
        settings.value(QStringLiteral("studio/hwdecMode"), QStringLiteral("auto-safe")).toString());

    const double rawSubScale = settings.value(QStringLiteral("studio/subScale"), 1.0).toDouble(&ok);
    m_subScale = ok ? clampFinite(rawSubScale, 0.4, 2.5, 1.0) : 1.0;
    m_subPos = std::clamp(settings.value(QStringLiteral("studio/subPos"), 100).toInt(), 0, 100);
    m_subFont = settings.value(QStringLiteral("studio/subFont")).toString().trimmed();
    m_subColor = normalizeHexColor(
        settings.value(QStringLiteral("studio/subColor"), QStringLiteral("#FFFFFF")).toString());
    const double rawBorder = settings.value(QStringLiteral("studio/subBorderSize"), 2.5).toDouble(&ok);
    m_subBorderSize = ok ? clampFinite(rawBorder, 0.0, 6.0, 2.5) : 2.5;
    const double rawBackOpacity = settings.value(QStringLiteral("studio/subBackOpacity"), 0.0).toDouble(&ok);
    m_subBackOpacity = ok ? clampFinite(rawBackOpacity, 0.0, 1.0, 0.0) : 0.0;

    m_windowWidth = std::clamp(settings.value(QStringLiteral("window/width"), 1280).toInt(), 640, 7680);
    m_windowHeight = std::clamp(settings.value(QStringLiteral("window/height"), 720).toInt(), 360, 4320);
    m_openSubtitlesApiKey = settings.value(QStringLiteral("subtitles/openSubtitlesApiKey")).toString().trimmed();
    m_themeAccent = normalizeThemeAccent(
        settings.value(QStringLiteral("ui/themeAccent"), QStringLiteral("blue")).toString());
    m_wheelAction = normalizeWheelAction(
        settings.value(QStringLiteral("ui/wheelAction"), QStringLiteral("volume")).toString());
}

void SettingsStore::save()
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSettings settings(m_filePath, QSettings::IniFormat);

    settings.setValue(QStringLiteral("playback/volume"), m_volume);
    settings.setValue(QStringLiteral("playback/muted"), m_muted);
    settings.setValue(QStringLiteral("playback/speed"), m_speed);
    settings.setValue(QStringLiteral("playback/repeatMode"), m_repeatMode);
    settings.setValue(QStringLiteral("playback/shuffle"), m_shuffle);

    settings.setValue(QStringLiteral("studio/eqPreset"), m_eqPreset);
    QStringList bandStrings;
    bandStrings.reserve(FilterBuilder::kEqBandCount);
    for (double val : m_eqBands) {
        bandStrings.append(QString::number(val, 'f', 1));
    }
    settings.setValue(QStringLiteral("studio/eqBands"), bandStrings.join(QLatin1Char(',')));
    settings.setValue(QStringLiteral("studio/loudnessNorm"), m_loudnessNorm);
    settings.setValue(QStringLiteral("studio/replayGainMode"), m_replayGainMode);
    settings.setValue(QStringLiteral("studio/audioChannels"), m_audioChannels);
    settings.setValue(QStringLiteral("studio/audioPassthrough"), m_audioPassthrough);
    settings.setValue(QStringLiteral("studio/audioDevice"), m_audioDevice);
    settings.setValue(QStringLiteral("studio/shaderPreset"), m_shaderPreset);
    settings.setValue(QStringLiteral("studio/customShaderPath"), m_customShaderPath);
    settings.setValue(QStringLiteral("studio/deband"), m_deband);
    settings.setValue(QStringLiteral("studio/deinterlace"), m_deinterlace);
    settings.setValue(QStringLiteral("studio/toneMapping"), m_toneMapping);
    settings.setValue(QStringLiteral("studio/hwdecMode"), m_hwdecMode);
    settings.setValue(QStringLiteral("studio/subScale"), m_subScale);
    settings.setValue(QStringLiteral("studio/subPos"), m_subPos);
    settings.setValue(QStringLiteral("studio/subFont"), m_subFont);
    settings.setValue(QStringLiteral("studio/subColor"), m_subColor);
    settings.setValue(QStringLiteral("studio/subBorderSize"), m_subBorderSize);
    settings.setValue(QStringLiteral("studio/subBackOpacity"), m_subBackOpacity);

    settings.setValue(QStringLiteral("window/width"), m_windowWidth);
    settings.setValue(QStringLiteral("window/height"), m_windowHeight);
    settings.setValue(QStringLiteral("subtitles/openSubtitlesApiKey"), m_openSubtitlesApiKey);
    settings.setValue(QStringLiteral("ui/themeAccent"), m_themeAccent);
    settings.setValue(QStringLiteral("ui/wheelAction"), m_wheelAction);
    settings.sync();
}

void SettingsStore::applyTo(MpvController &mpv, PlaylistModel &playlist) const
{
    mpv.setVolume(m_volume);
    mpv.setMuted(m_muted);
    mpv.setSpeed(m_speed);

    if (m_eqPreset == QLatin1String("custom")) {
        for (int i = 0; i < FilterBuilder::kEqBandCount; ++i) {
            mpv.setEqBand(i, m_eqBands[static_cast<std::size_t>(i)]);
        }
    } else if (m_eqPreset != QLatin1String("flat")) {
        mpv.applyEqPreset(m_eqPreset);
    }

    mpv.setLoudnessNorm(m_loudnessNorm);
    mpv.setReplayGainMode(m_replayGainMode);
    mpv.setAudioChannels(m_audioChannels);
    mpv.setAudioPassthrough(m_audioPassthrough);
    mpv.setAudioDevice(m_audioDevice);
    if (m_shaderPreset == QLatin1String("custom") && QFileInfo::exists(m_customShaderPath)) {
        mpv.setCustomShaderPath(m_customShaderPath);
    } else if (m_shaderPreset != QLatin1String("custom")) {
        mpv.setShaderPreset(m_shaderPreset);
    }
    mpv.setDeband(m_deband);
    mpv.setDeinterlace(m_deinterlace);
    mpv.setToneMapping(m_toneMapping);
    mpv.setHwdecMode(m_hwdecMode);
    mpv.setSubScale(m_subScale);
    mpv.setSubPos(m_subPos);
    mpv.setSubFont(m_subFont);
    mpv.setSubColor(m_subColor);
    mpv.setSubBorderSize(m_subBorderSize);
    mpv.setSubBackOpacity(m_subBackOpacity);

    playlist.setRepeatMode(static_cast<PlaylistModel::RepeatMode>(m_repeatMode));
    playlist.setShuffle(m_shuffle);
}

void SettingsStore::bindTo(MpvController &mpv, PlaylistModel &playlist)
{
    connect(&mpv, &MpvController::volumeChanged, this, [this, &mpv]() {
        m_volume = mpv.volume();
        save();
    });
    connect(&mpv, &MpvController::mutedChanged, this, [this, &mpv]() {
        m_muted = mpv.muted();
        save();
    });
    connect(&mpv, &MpvController::speedChanged, this, [this, &mpv]() {
        m_speed = mpv.speed();
        save();
    });
    connect(&mpv, &MpvController::videoStudioChanged, this, [this, &mpv]() {
        m_shaderPreset = mpv.shaderPreset();
        m_customShaderPath = mpv.customShaderPath();
        m_deband = mpv.deband();
        m_deinterlace = mpv.deinterlace();
        m_toneMapping = mpv.toneMapping();
        m_hwdecMode = mpv.hwdecMode();
        save();
    });
    connect(&mpv, &MpvController::audioStudioChanged, this, [this, &mpv]() {
        m_eqPreset = mpv.eqPreset();
        const QVariantList bands = mpv.eqBands();
        if (bands.size() == FilterBuilder::kEqBandCount) {
            for (int i = 0; i < FilterBuilder::kEqBandCount; ++i) {
                m_eqBands[static_cast<std::size_t>(i)] = bands.at(i).toDouble();
            }
        }
        m_loudnessNorm = mpv.loudnessNorm();
        m_replayGainMode = mpv.replayGainMode();
        m_audioChannels = mpv.audioChannels();
        m_audioPassthrough = mpv.audioPassthrough();
        m_audioDevice = mpv.activeAudioDevice();
        save();
    });
    connect(&mpv, &MpvController::subtitleStudioChanged, this, [this, &mpv]() {
        m_subScale = mpv.subScale();
        m_subPos = mpv.subPos();
        m_subFont = mpv.subFont();
        m_subColor = mpv.subColor();
        m_subBorderSize = mpv.subBorderSize();
        m_subBackOpacity = mpv.subBackOpacity();
        save();
    });
    connect(&playlist, &PlaylistModel::repeatModeChanged, this, [this, &playlist]() {
        m_repeatMode = static_cast<int>(playlist.repeatMode());
        save();
    });
    connect(&playlist, &PlaylistModel::shuffleChanged, this, [this, &playlist]() {
        m_shuffle = playlist.shuffle();
        save();
    });
}

void SettingsStore::saveWindowSize(int width, int height)
{
    const int clampedW = std::clamp(width, 640, 7680);
    const int clampedH = std::clamp(height, 360, 4320);
    if (m_windowWidth == clampedW && m_windowHeight == clampedH) {
        return;
    }

    m_windowWidth = clampedW;
    m_windowHeight = clampedH;
    save();
    emit windowGeometryChanged();
}

QString SettingsStore::scriptsDir() const
{
    return QFileInfo(m_filePath).absoluteDir().filePath(QStringLiteral("scripts"));
}

void SettingsStore::setOpenSubtitlesApiKey(const QString &apiKey)
{
    const QString cleaned = apiKey.trimmed();
    if (m_openSubtitlesApiKey == cleaned) {
        return;
    }
    m_openSubtitlesApiKey = cleaned;
    save();
    emit openSubtitlesApiKeyChanged();
}

void SettingsStore::setThemeAccent(const QString &accent)
{
    const QString normalized = normalizeThemeAccent(accent);
    if (m_themeAccent == normalized) {
        return;
    }
    m_themeAccent = normalized;
    save();
    emit appearanceChanged();
}

void SettingsStore::setWheelAction(const QString &action)
{
    const QString normalized = normalizeWheelAction(action);
    if (m_wheelAction == normalized) {
        return;
    }
    m_wheelAction = normalized;
    save();
    emit appearanceChanged();
}

void SettingsStore::openScriptsFolder() const
{
    const QString dirPath = scriptsDir();
    QDir().mkpath(dirPath);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dirPath));
}

} // namespace smp
