#include "engine/MpvController.hpp"

#include <QByteArray>
#include <QClipboard>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace smp {

namespace {

constexpr double kMinVolume = 0.0;
constexpr double kMaxVolume = 200.0;
constexpr double kMinSpeed = 0.25;
constexpr double kMaxSpeed = 4.0;
constexpr std::uint64_t kScreenshotReplyId = 0x534D5001ULL;

QString formatByteSize(qint64 bytes)
{
    if (bytes <= 0) {
        return {};
    }
    const double d = static_cast<double>(bytes);
    if (bytes >= 1024LL * 1024LL * 1024LL) {
        return QStringLiteral("%1 GB").arg(QString::number(d / (1024.0 * 1024.0 * 1024.0), 'f', 2));
    }
    if (bytes >= 1024LL * 1024LL) {
        return QStringLiteral("%1 MB").arg(QString::number(d / (1024.0 * 1024.0), 'f', 1));
    }
    if (bytes >= 1024LL) {
        return QStringLiteral("%1 KB").arg(qRound(d / 1024.0));
    }
    return QStringLiteral("%1 B").arg(bytes);
}

QString getMpvString(mpv_handle *handle, const char *name)
{
    if (handle == nullptr || name == nullptr) {
        return {};
    }
    char *raw = nullptr;
    if (mpv_get_property(handle, name, MPV_FORMAT_STRING, &raw) < 0 || raw == nullptr) {
        return {};
    }
    const std::unique_ptr<char, decltype(&mpv_free)> guard(raw, &mpv_free);
    return QString::fromUtf8(guard.get());
}

double getMpvDouble(mpv_handle *handle, const char *name, double fallback = 0.0)
{
    if (handle == nullptr || name == nullptr) {
        return fallback;
    }
    double val = fallback;
    if (mpv_get_property(handle, name, MPV_FORMAT_DOUBLE, &val) < 0 || !std::isfinite(val)) {
        return fallback;
    }
    return val;
}

qint64 getMpvInt(mpv_handle *handle, const char *name, qint64 fallback = 0)
{
    if (handle == nullptr || name == nullptr) {
        return fallback;
    }
    std::int64_t val = fallback;
    if (mpv_get_property(handle, name, MPV_FORMAT_INT64, &val) < 0) {
        return fallback;
    }
    return static_cast<qint64>(val);
}

QString nodeToString(const mpv_node *node)
{
    if (node != nullptr && node->format == MPV_FORMAT_STRING && node->u.string != nullptr) {
        return QString::fromUtf8(node->u.string);
    }
    return {};
}

const mpv_node *findMapValueCaseInsensitive(const mpv_node_list *map, const char *key)
{
    if (map == nullptr || key == nullptr) {
        return nullptr;
    }
    const QLatin1String target(key);
    for (int i = 0; i < map->num; ++i) {
        if (map->keys != nullptr && map->keys[i] != nullptr
            && QString::fromUtf8(map->keys[i]).compare(target, Qt::CaseInsensitive) == 0) {
            return &map->values[i];
        }
    }
    return nullptr;
}

QString formatBitDepthLabel(const QString &sampleFmt)
{
    const QString fmt = sampleFmt.trimmed().toLower();
    if (fmt.startsWith(QLatin1String("s16")) || fmt.startsWith(QLatin1String("u8"))) {
        return fmt.startsWith(QLatin1String("u8")) ? QStringLiteral("8-bit") : QStringLiteral("16-bit");
    }
    if (fmt.startsWith(QLatin1String("s24"))) {
        return QStringLiteral("24-bit");
    }
    if (fmt.startsWith(QLatin1String("s32"))) {
        return QStringLiteral("32-bit");
    }
    if (fmt.startsWith(QLatin1String("float")) || fmt.startsWith(QLatin1String("flt"))) {
        return QStringLiteral("32-bit float");
    }
    if (fmt.startsWith(QLatin1String("dbl"))) {
        return QStringLiteral("64-bit float");
    }
    return {};
}

const mpv_node *findMapValue(const mpv_node_list *map, const char *key)
{
    if (map == nullptr || key == nullptr) {
        return nullptr;
    }
    for (int i = 0; i < map->num; ++i) {
        if (map->keys != nullptr && map->keys[i] != nullptr && std::strcmp(map->keys[i], key) == 0) {
            return &map->values[i];
        }
    }
    return nullptr;
}

int parseTrackId(const char *str)
{
    if (str == nullptr) {
        return 0;
    }
    bool ok = false;
    const int id = QByteArray(str).toInt(&ok);
    return ok && id > 0 ? id : 0;
}

QString buildTrackLabel(const QString &type,
                        int id,
                        const QString &title,
                        const QString &lang,
                        const QString &codec,
                        bool external)
{
    QString base = title.trimmed();
    if (base.isEmpty() && !lang.isEmpty()) {
        base = lang.toUpper();
    }
    if (base.isEmpty()) {
        base = type == QLatin1String("audio")
            ? QStringLiteral("Audio %1").arg(id)
            : QStringLiteral("Subtitle %1").arg(id);
    } else if (!lang.isEmpty() && !base.contains(lang, Qt::CaseInsensitive)) {
        base += QStringLiteral(" (%1)").arg(lang.toUpper());
    }

    QStringList extras;
    if (!codec.isEmpty()) {
        extras.append(codec.toUpper());
    }
    if (external) {
        extras.append(QStringLiteral("External"));
    }

    if (!extras.isEmpty()) {
        return QStringLiteral("%1 — %2").arg(base, extras.join(QStringLiteral(", ")));
    }
    return base;
}

void setMpvOption(mpv_handle *handle, const char *name, const char *value)
{
    if (handle != nullptr) {
        mpv_set_option_string(handle, name, value);
    }
}

bool looksLikeSpamOrRawPath(const QString &title)
{
    const QString t = title.trimmed();
    if (t.isEmpty()) {
        return true;
    }
    return t.contains(QStringLiteral("\\\\"))
        || t.contains(QRegularExpression(QStringLiteral("^[A-Za-z]:\\\\")))
        || t.contains(QStringLiteral("**"))
        || t.contains(QLatin1Char('|'))
        || t.contains(QRegularExpression(
               QStringLiteral("(visit\\s*&\\s*support|encoder\\s*output|\\.[a-z0-9]{2,4}\\b|\\b(1080p|720p|2160p|480p|4k|uhd|x264|x265|h264|h265|hevc|avc|10bit|dual-audio|bluray|remux|web-dl|webrip)\\b)"),
               QRegularExpression::CaseInsensitiveOption));
}

QString cleanTitleFragment(QString text)
{
    text.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]")));
    text.remove(QRegularExpression(QStringLiteral("\\([^\\)]*\\)")));
    text.replace(QLatin1Char('.'), QLatin1Char(' '));
    text.replace(QLatin1Char('_'), QLatin1Char(' '));
    text.remove(QRegularExpression(
        QStringLiteral("\\b(2160p|1080p|720p|480p|4k|uhd|hdr10|hdr|dv|x264|x265|h264|h265|hevc|avc|av1|vp9|10bit|8bit|bd|bluray|bdrip|brrip|webrip|web-dl|webdl|hdrip|dvdrip|remux|dual-audio|aac|dts|ac3|eac3|dd\\s*5\\s*1|ddp5\\s*1|truehd|atmos|flac|proper|repack|ger-eng)\\b"),
        QRegularExpression::CaseInsensitiveOption));
    // Strip trailing release group suffix like "-KST" or "-YIFY"
    text.remove(QRegularExpression(QStringLiteral("-[A-Za-z0-9]{2,12}$")));
    text.replace(QRegularExpression(QStringLiteral("^[-\\s•|]+|[-\\s•|]+$")), QString{});
    text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return text.trimmed();
}

QString collectUserMpvScripts()
{
    const QString configBase = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configBase.isEmpty()) {
        return {};
    }
    const QDir scriptsDir(configBase + QStringLiteral("/scripts"));
    if (!scriptsDir.exists()) {
        return {};
    }

    const QFileInfoList entries = scriptsDir.entryInfoList(
        {QStringLiteral("*.lua"), QStringLiteral("*.js")},
        QDir::Files | QDir::Readable,
        QDir::Name);
    QStringList paths;
    paths.reserve(entries.size());
    for (const QFileInfo &info : entries) {
        paths.append(info.absoluteFilePath());
    }
    return paths.join(QDir::listSeparator());
}

QString detectYtDlpJsRuntime()
{
    if (!QStandardPaths::findExecutable(QStringLiteral("deno")).isEmpty()) {
        // yt-dlp enables deno by default when present on PATH.
        return {};
    }

    const QString nodeInPath = QStandardPaths::findExecutable(QStringLiteral("node"));
    if (!nodeInPath.isEmpty()) {
        return QStringLiteral("node:%1").arg(nodeInPath);
    }

    const QDir nvmVersions(QDir::homePath() + QStringLiteral("/.nvm/versions/node"));
    if (nvmVersions.exists()) {
        const QFileInfoList dirs = nvmVersions.entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot,
            QDir::Name | QDir::Reversed);
        for (const QFileInfo &dir : dirs) {
            const QString candidate = dir.absoluteFilePath() + QStringLiteral("/bin/node");
            const QFileInfo binInfo(candidate);
            if (binInfo.exists() && binInfo.isFile() && binInfo.isExecutable()) {
                return QStringLiteral("node:%1").arg(candidate);
            }
        }
    }

    return {};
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
    setMpvOption(m_mpv.get(), "config", "no");
    setMpvOption(m_mpv.get(), "hwdec", "auto-safe");
    setMpvOption(m_mpv.get(), "keep-open", "yes");
    setMpvOption(m_mpv.get(), "gapless-audio", "yes");
    setMpvOption(m_mpv.get(), "replaygain", "no");
    setMpvOption(m_mpv.get(), "screenshot-format", "png");
    setMpvOption(m_mpv.get(), "screenshot-png-compression", "4");
    setMpvOption(m_mpv.get(), "audio-pitch-correction", "yes");
    setMpvOption(m_mpv.get(), "volume-max", "200");
    setMpvOption(m_mpv.get(), "ytdl", "yes");
    const QString jsRuntime = detectYtDlpJsRuntime();
    if (!jsRuntime.isEmpty()) {
        const QByteArray rawOptUtf8 = QStringLiteral("js-runtimes=%1").arg(jsRuntime).toUtf8();
        setMpvOption(m_mpv.get(), "ytdl-raw-options", rawOptUtf8.constData());
    }
    setMpvOption(m_mpv.get(), "terminal", "no");
    setMpvOption(m_mpv.get(), "msg-level", "all=warn");

    const QString userScripts = collectUserMpvScripts();
    if (!userScripts.isEmpty()) {
        const QByteArray scriptsUtf8 = userScripts.toUtf8();
        setMpvOption(m_mpv.get(), "scripts", scriptsUtf8.constData());
    }

    if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
        setMpvOption(m_mpv.get(), "ao", "null");
    }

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
    observeMpvProp(m_mpv.get(), "track-list", MPV_FORMAT_NONE, static_cast<std::uint64_t>(ObservedProp::TrackList));
    observeMpvProp(m_mpv.get(), "aid", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::Aid));
    observeMpvProp(m_mpv.get(), "sid", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::Sid));
    observeMpvProp(m_mpv.get(), "secondary-sid", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::SecondarySid));
    observeMpvProp(m_mpv.get(), "chapter-list", MPV_FORMAT_NONE, static_cast<std::uint64_t>(ObservedProp::ChapterList));
    observeMpvProp(m_mpv.get(), "chapter", MPV_FORMAT_INT64, static_cast<std::uint64_t>(ObservedProp::Chapter));
    observeMpvProp(m_mpv.get(), "ab-loop-a", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::AbLoopA));
    observeMpvProp(m_mpv.get(), "ab-loop-b", MPV_FORMAT_DOUBLE, static_cast<std::uint64_t>(ObservedProp::AbLoopB));
    observeMpvProp(m_mpv.get(), "metadata", MPV_FORMAT_NONE, static_cast<std::uint64_t>(ObservedProp::Metadata));
    if (QGuiApplication::platformName() != QLatin1String("offscreen")) {
        observeMpvProp(m_mpv.get(), "audio-device-list", MPV_FORMAT_NONE, static_cast<std::uint64_t>(ObservedProp::AudioDeviceList));
    }
    observeMpvProp(m_mpv.get(), "audio-device", MPV_FORMAT_STRING, static_cast<std::uint64_t>(ObservedProp::AudioDevice));

    refreshAudioDevices();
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
        m_needsVideoReinit = false;
        startPlayback(std::exchange(m_pendingMedia, {}));
        return;
    }

    if (m_needsVideoReinit && m_hasMedia && m_mpv) {
        m_needsVideoReinit = false;
        const QString savedVid = getMpvString(m_mpv.get(), "vid");
        const QByteArray targetVid = savedVid.isEmpty() ? QByteArrayLiteral("auto") : savedVid.toUtf8();
        mpv_set_property_string(m_mpv.get(), "vid", "no");
        mpv_set_property_string(m_mpv.get(), "vid", targetVid.constData());
    }
}

void MpvController::notifyRenderContextReleased()
{
    m_renderReady = false;
    if (m_hasMedia) {
        m_needsVideoReinit = true;
    }
}

void MpvController::setYtdlFormat(const QString &formatExpr)
{
    const QString cleaned = formatExpr.trimmed().isEmpty()
        ? QStringLiteral("bestvideo+bestaudio/best")
        : formatExpr.trimmed();
    if (m_ytdlFormat == cleaned) {
        return;
    }
    m_ytdlFormat = cleaned;
    if (m_mpv) {
        const QByteArray utf8 = cleaned.toUtf8();
        mpv_set_property_string(m_mpv.get(), "ytdl-format", utf8.constData());
    }
}

void MpvController::setYtDlpPath(const QString &binaryPath)
{
    if (!m_mpv) {
        return;
    }
    const QString cleaned = binaryPath.trimmed();
    if (cleaned.isEmpty()) {
        return;
    }
    const QFileInfo info(cleaned);
    if (!info.exists() || !info.isFile()) {
        return;
    }
    const QByteArray optUtf8 =
        QStringLiteral("ytdl_hook-ytdl_path=%1").arg(info.absoluteFilePath()).toUtf8();
    mpv_set_property_string(m_mpv.get(), "script-opts", optUtf8.constData());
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

void MpvController::openDiscFolder(const QString &folderPath)
{
    if (!m_mpv) {
        return;
    }

    QString resolved = folderPath.trimmed();
    if (resolved.isEmpty()) {
        return;
    }
    const QUrl url(resolved);
    if (url.isLocalFile()) {
        resolved = url.toLocalFile();
    }

    const QFileInfo info(resolved);
    if (!info.exists() || !info.isDir()) {
        emit playbackError(QStringLiteral("Selected disc folder does not exist."));
        return;
    }

    const QString absDir = QDir::cleanPath(info.absoluteFilePath());
    const bool hasBdmvChild = QDir(absDir).exists(QStringLiteral("BDMV"));
    const bool isBdmvDir = info.fileName().compare(QStringLiteral("BDMV"), Qt::CaseInsensitive) == 0;
    const bool isBluray = hasBdmvChild || isBdmvDir;
    const QString devicePath = isBdmvDir ? QDir::cleanPath(info.absolutePath()) : absDir;

    setStringProp(isBluray ? "bluray-device" : "dvd-device", devicePath);
    const QString discUri = isBluray ? QStringLiteral("bd://") : QStringLiteral("dvd://");

    if (!m_renderReady) {
        m_pendingMedia = discUri;
        return;
    }
    startPlayback(discUri);
}

void MpvController::startPlayback(const QString &resolvedSource)
{
    if (!m_mpv || resolvedSource.isEmpty()) {
        return;
    }

    m_sawHttp403 = false;
    clearAbLoop();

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

void MpvController::setAudioTrack(int trackId)
{
    if (!m_mpv) {
        return;
    }

    const QByteArray val = trackId > 0 ? QByteArray::number(trackId) : QByteArrayLiteral("no");
    const char *raw = val.constData();
    mpv_set_property_async(m_mpv.get(), 0, "aid", MPV_FORMAT_STRING, &raw);
}

void MpvController::setSubtitleTrack(int trackId)
{
    if (!m_mpv) {
        return;
    }

    const QByteArray val = trackId > 0 ? QByteArray::number(trackId) : QByteArrayLiteral("no");
    const char *raw = val.constData();
    mpv_set_property_async(m_mpv.get(), 0, "sid", MPV_FORMAT_STRING, &raw);
}

void MpvController::setSecondarySubtitleTrack(int trackId)
{
    if (!m_mpv) {
        return;
    }

    const QByteArray val = trackId > 0 ? QByteArray::number(trackId) : QByteArrayLiteral("no");
    const char *raw = val.constData();
    mpv_set_property_async(m_mpv.get(), 0, "secondary-sid", MPV_FORMAT_STRING, &raw);
}

void MpvController::cycleAudioTrack()
{
    if (m_audioTracks.isEmpty()) {
        return;
    }

    int nextIndex = 0;
    for (int i = 0; i < m_audioTracks.size(); ++i) {
        if (m_audioTracks.at(i).toMap().value(QStringLiteral("id")).toInt() == m_activeAudioId) {
            nextIndex = (i + 1) % m_audioTracks.size();
            break;
        }
    }

    const int nextId = m_audioTracks.at(nextIndex).toMap().value(QStringLiteral("id")).toInt();
    setAudioTrack(nextId);
}

void MpvController::cycleSubtitleTrack()
{
    if (m_subtitleTracks.isEmpty()) {
        return;
    }

    if (m_activeSubtitleId <= 0) {
        setSubtitleTrack(m_subtitleTracks.first().toMap().value(QStringLiteral("id")).toInt());
        return;
    }

    for (int i = 0; i < m_subtitleTracks.size(); ++i) {
        if (m_subtitleTracks.at(i).toMap().value(QStringLiteral("id")).toInt() == m_activeSubtitleId) {
            if (i + 1 < m_subtitleTracks.size()) {
                setSubtitleTrack(m_subtitleTracks.at(i + 1).toMap().value(QStringLiteral("id")).toInt());
            } else {
                setSubtitleTrack(0);
            }
            return;
        }
    }

    setSubtitleTrack(0);
}

void MpvController::addSubtitleFile(const QString &source)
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

    const QByteArray utf8 = resolved.toUtf8();
    const char *cmd[] = {"sub-add", utf8.constData(), "select", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

void MpvController::jumpToChapter(int chapterIndex)
{
    if (chapterIndex < 0 || chapterIndex >= m_chapters.size()) {
        return;
    }

    const double startTime = m_chapters.at(chapterIndex).toMap().value(QStringLiteral("time")).toDouble();
    seekAbsolute(startTime);
}

void MpvController::nextChapter()
{
    if (m_chapters.isEmpty()) {
        return;
    }
    const int nextIdx = std::min(static_cast<int>(m_chapters.size()) - 1, std::max(0, m_currentChapter + 1));
    jumpToChapter(nextIdx);
}

void MpvController::previousChapter()
{
    if (m_chapters.isEmpty()) {
        return;
    }
    const int prevIdx = std::max(0, m_currentChapter - 1);
    jumpToChapter(prevIdx);
}

void MpvController::frameStep()
{
    if (!m_mpv || !m_hasMedia) {
        return;
    }
    const char *cmd[] = {"frame-step", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

void MpvController::frameBackStep()
{
    if (!m_mpv || !m_hasMedia) {
        return;
    }
    const char *cmd[] = {"frame-back-step", nullptr};
    mpv_command_async(m_mpv.get(), 0, cmd);
}

void MpvController::setAbLoopA()
{
    if (!m_mpv || !m_hasMedia) {
        return;
    }

    double pos = std::max(0.0, m_position);
    m_abLoopA = pos;
    mpv_set_property_async(m_mpv.get(), 0, "ab-loop-a", MPV_FORMAT_DOUBLE, &pos);

    if (m_abLoopB >= 0.0 && m_abLoopB <= m_abLoopA) {
        m_abLoopB = -1.0;
        const char *noStr = "no";
        mpv_set_property_async(m_mpv.get(), 0, "ab-loop-b", MPV_FORMAT_STRING, &noStr);
    }

    emit abLoopChanged();
}

void MpvController::setAbLoopB()
{
    if (!m_mpv || !m_hasMedia || m_abLoopA < 0.0 || m_position <= m_abLoopA + 0.05) {
        return;
    }

    double pos = m_position;
    m_abLoopB = pos;
    mpv_set_property_async(m_mpv.get(), 0, "ab-loop-b", MPV_FORMAT_DOUBLE, &pos);
    emit abLoopChanged();
}

void MpvController::clearAbLoop()
{
    if (!m_mpv) {
        return;
    }

    const bool changed = m_abLoopA >= 0.0 || m_abLoopB >= 0.0;
    m_abLoopA = -1.0;
    m_abLoopB = -1.0;

    const char *noStr = "no";
    mpv_set_property_async(m_mpv.get(), 0, "ab-loop-a", MPV_FORMAT_STRING, &noStr);
    mpv_set_property_async(m_mpv.get(), 0, "ab-loop-b", MPV_FORMAT_STRING, &noStr);

    if (changed) {
        emit abLoopChanged();
    }
}

QString MpvController::cycleAbLoop()
{
    if (!m_hasMedia) {
        return {};
    }

    if (m_abLoopA < 0.0) {
        setAbLoopA();
        return QStringLiteral("Loop A set at %1").arg(formatTime(m_abLoopA));
    }

    if (m_abLoopB < 0.0) {
        if (m_position <= m_abLoopA + 0.05) {
            return QStringLiteral("Move past point A (%1) to set B").arg(formatTime(m_abLoopA));
        }
        setAbLoopB();
        return QStringLiteral("A–B Loop: %1 → %2")
            .arg(formatTime(m_abLoopA), formatTime(m_abLoopB));
    }

    clearAbLoop();
    return QStringLiteral("A–B Loop cleared");
}

QVariantList MpvController::eqBands() const
{
    QVariantList list;
    list.reserve(FilterBuilder::kEqBandCount);
    for (double val : m_eqBands) {
        list.append(val);
    }
    return list;
}

void MpvController::setIntProp(const char *name, int value)
{
    if (!m_mpv) {
        return;
    }
    std::int64_t v = value;
    mpv_set_property_async(m_mpv.get(), 0, name, MPV_FORMAT_INT64, &v);
}

void MpvController::setDoubleProp(const char *name, double value)
{
    if (!m_mpv) {
        return;
    }
    double v = value;
    mpv_set_property_async(m_mpv.get(), 0, name, MPV_FORMAT_DOUBLE, &v);
}

void MpvController::setFlagProp(const char *name, bool enabled)
{
    if (!m_mpv) {
        return;
    }
    int flag = enabled ? 1 : 0;
    mpv_set_property_async(m_mpv.get(), 0, name, MPV_FORMAT_FLAG, &flag);
}

void MpvController::setStringProp(const char *name, const QString &value)
{
    if (!m_mpv) {
        return;
    }
    const QByteArray utf8 = value.toUtf8();
    const char *raw = utf8.constData();
    mpv_set_property_async(m_mpv.get(), 0, name, MPV_FORMAT_STRING, &raw);
}

void MpvController::setBrightness(int value)
{
    const int clamped = std::clamp(value, -100, 100);
    if (m_brightness == clamped) {
        return;
    }
    m_brightness = clamped;
    setIntProp("brightness", clamped);
    emit videoStudioChanged();
}

void MpvController::setContrast(int value)
{
    const int clamped = std::clamp(value, -100, 100);
    if (m_contrast == clamped) {
        return;
    }
    m_contrast = clamped;
    setIntProp("contrast", clamped);
    emit videoStudioChanged();
}

void MpvController::setSaturation(int value)
{
    const int clamped = std::clamp(value, -100, 100);
    if (m_saturation == clamped) {
        return;
    }
    m_saturation = clamped;
    setIntProp("saturation", clamped);
    emit videoStudioChanged();
}

void MpvController::setGamma(int value)
{
    const int clamped = std::clamp(value, -100, 100);
    if (m_gamma == clamped) {
        return;
    }
    m_gamma = clamped;
    setIntProp("gamma", clamped);
    emit videoStudioChanged();
}

void MpvController::setHue(int value)
{
    const int clamped = std::clamp(value, -100, 100);
    if (m_hue == clamped) {
        return;
    }
    m_hue = clamped;
    setIntProp("hue", clamped);
    emit videoStudioChanged();
}

void MpvController::setAspectRatio(const QString &ratio)
{
    const QString cleaned = ratio.trimmed().isEmpty() ? QStringLiteral("auto") : ratio.trimmed();
    if (m_aspectRatio == cleaned) {
        return;
    }
    m_aspectRatio = cleaned;
    if (m_mpv) {
        const QByteArray val = (cleaned == QLatin1String("auto"))
            ? QByteArrayLiteral("-1")
            : cleaned.toUtf8();
        const char *raw = val.constData();
        mpv_set_property_async(m_mpv.get(), 0, "video-aspect-override", MPV_FORMAT_STRING, &raw);
    }
    emit videoStudioChanged();
}

void MpvController::setVideoZoom(double zoom)
{
    if (!std::isfinite(zoom)) {
        return;
    }
    const double clamped = std::clamp(zoom, -0.5, 2.0);
    if (qFuzzyCompare(2.0 + m_videoZoom, 2.0 + clamped)) {
        return;
    }
    m_videoZoom = clamped;
    setDoubleProp("video-zoom", clamped);
    emit videoStudioChanged();
}

void MpvController::setVideoPanX(double panX)
{
    if (!std::isfinite(panX)) {
        return;
    }
    const double clamped = std::clamp(panX, -1.0, 1.0);
    if (qFuzzyCompare(2.0 + m_videoPanX, 2.0 + clamped)) {
        return;
    }
    m_videoPanX = clamped;
    setDoubleProp("video-pan-x", clamped);
    emit videoStudioChanged();
}

void MpvController::setVideoPanY(double panY)
{
    if (!std::isfinite(panY)) {
        return;
    }
    const double clamped = std::clamp(panY, -1.0, 1.0);
    if (qFuzzyCompare(2.0 + m_videoPanY, 2.0 + clamped)) {
        return;
    }
    m_videoPanY = clamped;
    setDoubleProp("video-pan-y", clamped);
    emit videoStudioChanged();
}

void MpvController::setVideoRotate(int degrees)
{
    const int normalized = ((degrees % 360) + 360) % 360;
    const int snapped = (normalized / 90) * 90;
    if (m_videoRotate == snapped) {
        return;
    }
    m_videoRotate = snapped;
    setIntProp("video-rotate", snapped);
    emit videoStudioChanged();
}

void MpvController::rotateClockwise()
{
    setVideoRotate((m_videoRotate + 90) % 360);
}

void MpvController::setFlipHorizontal(bool flip)
{
    if (m_flipHorizontal == flip) {
        return;
    }
    m_flipHorizontal = flip;
    applyVideoFilters();
    emit videoStudioChanged();
}

void MpvController::setFlipVertical(bool flip)
{
    if (m_flipVertical == flip) {
        return;
    }
    m_flipVertical = flip;
    applyVideoFilters();
    emit videoStudioChanged();
}

void MpvController::setDeband(bool enabled)
{
    if (m_deband == enabled) {
        return;
    }
    m_deband = enabled;
    setFlagProp("deband", enabled);
    emit videoStudioChanged();
}

void MpvController::setDeinterlace(bool enabled)
{
    if (m_deinterlace == enabled) {
        return;
    }
    m_deinterlace = enabled;
    setFlagProp("deinterlace", enabled);
    emit videoStudioChanged();
}

void MpvController::setToneMapping(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    const QString normalized = (cleaned == QLatin1String("bt.2446a")
                                || cleaned == QLatin1String("hable")
                                || cleaned == QLatin1String("clip"))
        ? cleaned
        : QStringLiteral("auto");
    if (m_toneMapping == normalized) {
        return;
    }
    m_toneMapping = normalized;
    setStringProp("tone-mapping", normalized);
    emit videoStudioChanged();
}

void MpvController::setHwdecMode(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    const QString normalized = (cleaned == QLatin1String("auto-copy") || cleaned == QLatin1String("no"))
        ? cleaned
        : QStringLiteral("auto-safe");
    if (m_hwdecMode == normalized) {
        return;
    }
    m_hwdecMode = normalized;
    setStringProp("hwdec", normalized);
    emit videoStudioChanged();
}

QString MpvController::materializeShader(const QString &presetName) const
{
    if (presetName != QLatin1String("cinema_sharpen") && presetName != QLatin1String("vivid_detail")) {
        return {};
    }

    QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (cacheRoot.isEmpty()) {
        cacheRoot = QDir::tempPath() + QStringLiteral("/sourcemediaplayer");
    }
    const QString shaderDir = cacheRoot + QStringLiteral("/shaders");
    QDir().mkpath(shaderDir);

    const QString resPath = QStringLiteral(":/qt/qml/SourceMediaPlayer/shaders/%1.glsl").arg(presetName);
    const QString destPath = QStringLiteral("%1/%2.glsl").arg(shaderDir, presetName);

    QFile src(resPath);
    if (!src.open(QIODevice::ReadOnly)) {
        return {};
    }

    QFile dst(destPath);
    if (dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        dst.write(src.readAll());
        dst.close();
        return destPath;
    }

    return {};
}

void MpvController::setShaderPreset(const QString &preset)
{
    const QString cleaned = (preset == QLatin1String("cinema_sharpen")
                             || preset == QLatin1String("vivid_detail"))
        ? preset
        : QStringLiteral("none");

    if (m_shaderPreset == cleaned && m_customShaderPath.isEmpty()) {
        return;
    }
    m_shaderPreset = cleaned;
    m_customShaderPath.clear();

    if (m_mpv) {
        const QString shaderPath = cleaned == QLatin1String("none")
            ? QString{}
            : materializeShader(cleaned);
        const QByteArray utf8 = shaderPath.toUtf8();
        const char *raw = utf8.constData();
        mpv_set_property_async(m_mpv.get(), 0, "glsl-shaders", MPV_FORMAT_STRING, &raw);
    }

    emit videoStudioChanged();
}

void MpvController::setCustomShaderPath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty()) {
        setShaderPreset(QStringLiteral("none"));
        return;
    }

    QString resolved = trimmed;
    const QUrl url(trimmed);
    if (url.isLocalFile()) {
        resolved = url.toLocalFile();
    }

    const QFileInfo info(resolved);
    if (!info.exists() || !info.isFile() || !info.isReadable()) {
        return;
    }

    const QString absPath = info.absoluteFilePath();
    if (m_shaderPreset == QLatin1String("custom") && m_customShaderPath == absPath) {
        return;
    }

    m_shaderPreset = QStringLiteral("custom");
    m_customShaderPath = absPath;

    if (m_mpv) {
        const QByteArray utf8 = absPath.toUtf8();
        const char *raw = utf8.constData();
        mpv_set_property_async(m_mpv.get(), 0, "glsl-shaders", MPV_FORMAT_STRING, &raw);
    }

    emit videoStudioChanged();
}

void MpvController::resetVideoStudio()
{
    m_brightness = 0;
    m_contrast = 0;
    m_saturation = 0;
    m_gamma = 0;
    m_hue = 0;
    m_aspectRatio = QStringLiteral("auto");
    m_videoZoom = 0.0;
    m_videoPanX = 0.0;
    m_videoPanY = 0.0;
    m_videoRotate = 0;
    m_flipHorizontal = false;
    m_flipVertical = false;
    m_deband = false;
    m_deinterlace = false;
    m_toneMapping = QStringLiteral("auto");
    m_hwdecMode = QStringLiteral("auto-safe");
    m_shaderPreset = QStringLiteral("none");
    m_customShaderPath.clear();

    if (m_mpv) {
        setIntProp("brightness", 0);
        setIntProp("contrast", 0);
        setIntProp("saturation", 0);
        setIntProp("gamma", 0);
        setIntProp("hue", 0);
        setStringProp("video-aspect-override", QStringLiteral("-1"));
        setDoubleProp("video-zoom", 0.0);
        setDoubleProp("video-pan-x", 0.0);
        setDoubleProp("video-pan-y", 0.0);
        setIntProp("video-rotate", 0);
        setFlagProp("deband", false);
        setFlagProp("deinterlace", false);
        setStringProp("tone-mapping", QStringLiteral("auto"));
        setStringProp("hwdec", QStringLiteral("auto-safe"));
        setStringProp("glsl-shaders", QString{});
        applyVideoFilters();
    }

    emit videoStudioChanged();
}

void MpvController::applyVideoFilters()
{
    if (!m_mpv) {
        return;
    }
    const QByteArray graph = FilterBuilder::buildVideoFilterGraph(m_flipHorizontal, m_flipVertical).toUtf8();
    const char *raw = graph.constData();
    mpv_set_property_async(m_mpv.get(), 0, "vf", MPV_FORMAT_STRING, &raw);
}

void MpvController::applyAudioFilters()
{
    if (!m_mpv) {
        return;
    }
    const QByteArray graph = FilterBuilder::buildAudioFilterGraph(m_eqBands, m_loudnessNorm).toUtf8();
    const char *raw = graph.constData();
    mpv_set_property_async(m_mpv.get(), 0, "af", MPV_FORMAT_STRING, &raw);
}

void MpvController::setEqBand(int index, double gainDb)
{
    if (index < 0 || index >= FilterBuilder::kEqBandCount || !std::isfinite(gainDb)) {
        return;
    }
    const double clamped = std::clamp(gainDb, -12.0, 12.0);
    if (qFuzzyCompare(20.0 + m_eqBands[static_cast<std::size_t>(index)], 20.0 + clamped)) {
        return;
    }
    m_eqBands[static_cast<std::size_t>(index)] = clamped;
    m_eqPreset = QStringLiteral("custom");
    applyAudioFilters();
    emit audioStudioChanged();
}

void MpvController::applyEqPreset(const QString &preset)
{
    const QString cleaned = preset.trimmed().toLower();
    m_eqBands = FilterBuilder::presetGains(cleaned);
    m_eqPreset = (cleaned == QLatin1String("cinema")
                  || cleaned == QLatin1String("vocal")
                  || cleaned == QLatin1String("night")
                  || cleaned == QLatin1String("bass"))
        ? cleaned
        : QStringLiteral("flat");
    applyAudioFilters();
    emit audioStudioChanged();
}

void MpvController::setLoudnessNorm(bool enabled)
{
    if (m_loudnessNorm == enabled) {
        return;
    }
    m_loudnessNorm = enabled;
    applyAudioFilters();
    emit audioStudioChanged();
}

void MpvController::setAudioDelay(double seconds)
{
    if (!std::isfinite(seconds)) {
        return;
    }
    const double clamped = std::clamp(seconds, -5.0, 5.0);
    if (qFuzzyCompare(10.0 + m_audioDelay, 10.0 + clamped)) {
        return;
    }
    m_audioDelay = clamped;
    setDoubleProp("audio-delay", clamped);
    emit audioStudioChanged();
}

void MpvController::adjustAudioDelay(double deltaSeconds)
{
    if (std::isfinite(deltaSeconds)) {
        setAudioDelay(m_audioDelay + deltaSeconds);
    }
}

void MpvController::setReplayGainMode(const QString &mode)
{
    const QString cleaned = mode.trimmed().toLower();
    const QString normalized = (cleaned == QLatin1String("track") || cleaned == QLatin1String("album"))
        ? cleaned
        : QStringLiteral("no");
    if (m_replayGainMode == normalized) {
        return;
    }

    m_replayGainMode = normalized;
    setStringProp("replaygain", normalized);
    emit audioStudioChanged();
}

void MpvController::setAudioChannels(const QString &channels)
{
    const QString cleaned = channels.trimmed().toLower();
    const QString normalized = (cleaned == QLatin1String("stereo")
                                || cleaned == QLatin1String("5.1")
                                || cleaned == QLatin1String("7.1"))
        ? cleaned
        : QStringLiteral("auto");
    if (m_audioChannels == normalized) {
        return;
    }
    m_audioChannels = normalized;
    setStringProp("audio-channels", normalized);
    emit audioStudioChanged();
}

void MpvController::setAudioPassthrough(bool enabled)
{
    if (m_audioPassthrough == enabled) {
        return;
    }
    m_audioPassthrough = enabled;
    setStringProp(
        "audio-spdif",
        enabled ? QStringLiteral("ac3,eac3,dts,dts-hd,truehd") : QString{});
    emit audioStudioChanged();
}

void MpvController::setAudioDevice(const QString &deviceName)
{
    const QString cleaned = deviceName.trimmed().isEmpty() ? QStringLiteral("auto") : deviceName.trimmed();
    if (m_activeAudioDevice == cleaned) {
        return;
    }
    m_activeAudioDevice = cleaned;
    setStringProp("audio-device", cleaned);
    emit audioStudioChanged();
}

void MpvController::resetAudioStudio()
{
    m_eqBands.fill(0.0);
    m_eqPreset = QStringLiteral("flat");
    m_loudnessNorm = false;
    m_audioDelay = 0.0;
    m_replayGainMode = QStringLiteral("no");
    m_audioChannels = QStringLiteral("auto");
    m_audioPassthrough = false;
    if (m_mpv) {
        applyAudioFilters();
        setDoubleProp("audio-delay", 0.0);
        setStringProp("replaygain", QStringLiteral("no"));
        setStringProp("audio-channels", QStringLiteral("auto"));
        setStringProp("audio-spdif", QString{});
    }
    emit audioStudioChanged();
}

void MpvController::setSubDelay(double seconds)
{
    if (!std::isfinite(seconds)) {
        return;
    }
    const double clamped = std::clamp(seconds, -10.0, 10.0);
    if (qFuzzyCompare(20.0 + m_subDelay, 20.0 + clamped)) {
        return;
    }
    m_subDelay = clamped;
    setDoubleProp("sub-delay", clamped);
    emit subtitleStudioChanged();
}

void MpvController::adjustSubDelay(double deltaSeconds)
{
    if (std::isfinite(deltaSeconds)) {
        setSubDelay(m_subDelay + deltaSeconds);
    }
}

void MpvController::setSubScale(double scale)
{
    if (!std::isfinite(scale)) {
        return;
    }
    const double clamped = std::clamp(scale, 0.4, 2.5);
    if (qFuzzyCompare(1.0 + m_subScale, 1.0 + clamped)) {
        return;
    }
    m_subScale = clamped;
    setDoubleProp("sub-scale", clamped);
    emit subtitleStudioChanged();
}

void MpvController::setSubPos(int pos)
{
    const int clamped = std::clamp(pos, 0, 100);
    if (m_subPos == clamped) {
        return;
    }
    m_subPos = clamped;
    setIntProp("sub-pos", clamped);
    emit subtitleStudioChanged();
}

void MpvController::setSubFont(const QString &fontFamily)
{
    const QString cleaned = fontFamily.trimmed();
    if (m_subFont == cleaned) {
        return;
    }
    m_subFont = cleaned;
    setStringProp("sub-font", cleaned);
    emit subtitleStudioChanged();
}

void MpvController::setSubColor(const QString &hexColor)
{
    const QString cleaned = hexColor.trimmed();
    const QColor parsed(cleaned);
    const QString normalized = parsed.isValid()
        ? parsed.name(QColor::HexRgb).toUpper()
        : QStringLiteral("#FFFFFF");
    if (m_subColor == normalized) {
        return;
    }
    m_subColor = normalized;
    setStringProp("sub-color", normalized);
    emit subtitleStudioChanged();
}

void MpvController::setSubBorderSize(double size)
{
    if (!std::isfinite(size)) {
        return;
    }
    const double clamped = std::clamp(size, 0.0, 6.0);
    if (qFuzzyCompare(1.0 + m_subBorderSize, 1.0 + clamped)) {
        return;
    }
    m_subBorderSize = clamped;
    setDoubleProp("sub-border-size", clamped);
    emit subtitleStudioChanged();
}

void MpvController::setSubBackOpacity(double opacity)
{
    if (!std::isfinite(opacity)) {
        return;
    }
    const double clamped = std::clamp(opacity, 0.0, 1.0);
    if (qFuzzyCompare(1.0 + m_subBackOpacity, 1.0 + clamped)) {
        return;
    }
    m_subBackOpacity = clamped;
    const int alpha = static_cast<int>(std::lround(clamped * 255.0));
    const QString argb = QStringLiteral("#%1000000")
                             .arg(alpha, 2, 16, QLatin1Char('0'))
                             .toUpper();
    setStringProp("sub-back-color", argb);
    emit subtitleStudioChanged();
}

void MpvController::resetSubtitleStudio()
{
    m_subDelay = 0.0;
    m_subScale = 1.0;
    m_subPos = 100;
    m_subFont.clear();
    m_subColor = QStringLiteral("#FFFFFF");
    m_subBorderSize = 2.5;
    m_subBackOpacity = 0.0;
    if (m_mpv) {
        setDoubleProp("sub-delay", 0.0);
        setDoubleProp("sub-scale", 1.0);
        setIntProp("sub-pos", 100);
        setStringProp("sub-font", QString{});
        setStringProp("sub-color", m_subColor);
        setDoubleProp("sub-border-size", 2.5);
        setStringProp("sub-back-color", QStringLiteral("#00000000"));
    }
    emit subtitleStudioChanged();
}

QString MpvController::takeScreenshot()
{
    if (!m_mpv || !m_hasMedia || m_isAudioOnly) {
        return {};
    }

    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (baseDir.isEmpty()) {
        baseDir = QDir::homePath() + QStringLiteral("/Pictures");
    }
    const QString shotDir = baseDir + QStringLiteral("/SourceMediaPlayer");
    if (!QDir().mkpath(shotDir)) {
        emit playbackError(QStringLiteral("Unable to create screenshot folder: %1").arg(shotDir));
        return {};
    }

    QString stem = m_mediaTitle.trimmed();
    if (stem.isEmpty() && !m_currentPath.isEmpty()) {
        stem = QFileInfo(m_currentPath).completeBaseName();
    }
    stem.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\s]+")), QStringLiteral("_"));
    stem.truncate(48);
    if (stem.isEmpty()) {
        stem = QStringLiteral("capture");
    }

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
    const QString destPath = QStringLiteral("%1/SMP_%2_%3.png").arg(shotDir, stem, stamp);
    m_pendingScreenshotPath = destPath;

    const QByteArray utf8 = destPath.toUtf8();
    const char *cmd[] = {"screenshot-to-file", utf8.constData(), "subtitles", nullptr};
    if (mpv_command_async(m_mpv.get(), kScreenshotReplyId, cmd) < 0) {
        m_pendingScreenshotPath.clear();
        emit playbackError(QStringLiteral("Failed to dispatch screenshot capture."));
        return {};
    }

    return destPath;
}

QString MpvController::sanitizeDisplayTitle(const QString &rawTitle, const QString &mediaPath)
{
    const QString trimmed = rawTitle.trimmed();
    if (!looksLikeSpamOrRawPath(trimmed)) {
        return trimmed;
    }

    QString source = (!mediaPath.trimmed().isEmpty() && !mediaPath.contains(QStringLiteral("://")))
        ? mediaPath.trimmed()
        : trimmed;
    if (source.isEmpty()) {
        return {};
    }

    // Handle both POSIX '/' and Windows UNC '\' separators cleanly.
    const qsizetype slashPos = std::max(source.lastIndexOf(QLatin1Char('/')), source.lastIndexOf(QLatin1Char('\\')));
    QString leaf = (slashPos >= 0) ? source.mid(slashPos + 1) : source;
    leaf.remove(QRegularExpression(
        QStringLiteral("\\.(mkv|mp4|avi|webm|mov|m4v|ts|flv|wmv|mp3|flac|wav|ogg|opus|m4a|aac)$"),
        QRegularExpression::CaseInsensitiveOption));

    // Drop website/release prefixes separated by '|'.
    if (leaf.contains(QLatin1Char('|'))) {
        const QString afterPipe = leaf.section(QLatin1Char('|'), -1).trimmed();
        if (!afterPipe.isEmpty()) {
            leaf = afterPipe;
        }
    }

    static const QRegularExpression kSxxExxRe(
        QStringLiteral("^(.*?)[\\s._-]*S(\\d{1,2})\\s*E(\\d{1,3})(.*)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kAltNxNNRe(
        QStringLiteral("^(.*?)[\\s._-]+(\\d{1,2})x(\\d{2,3})(.*)$"),
        QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatch epMatch = kSxxExxRe.match(leaf);
    if (!epMatch.hasMatch()) {
        epMatch = kAltNxNNRe.match(leaf);
    }

    if (epMatch.hasMatch()) {
        const int season = epMatch.captured(2).toInt();
        const int episode = epMatch.captured(3).toInt();
        const QString epCode = QStringLiteral("S%1E%2")
                                   .arg(season, 2, 10, QLatin1Char('0'))
                                   .arg(episode, 2, 10, QLatin1Char('0'));
        const QString series = cleanTitleFragment(epMatch.captured(1));
        const QString epTitle = cleanTitleFragment(epMatch.captured(4));

        if (!series.isEmpty()) {
            return epTitle.isEmpty()
                ? QStringLiteral("%1 • %2").arg(series, epCode)
                : QStringLiteral("%1 • %2 %3").arg(series, epCode, epTitle);
        }
        return epTitle.isEmpty() ? epCode : QStringLiteral("%1 %2").arg(epCode, epTitle);
    }

    const QString cleaned = cleanTitleFragment(leaf);
    return cleaned.isEmpty() ? trimmed : cleaned;
}

void MpvController::refreshDisplayTitle()
{
    const QString nextTitle = sanitizeDisplayTitle(m_rawMediaTitle, m_currentPath);
    if (m_mediaTitle != nextTitle) {
        m_mediaTitle = nextTitle;
        emit mediaTitleChanged();
    }
}

QVariantMap MpvController::queryPlaybackStats() const
{
    QVariantMap stats;
    if (!m_mpv || !m_hasMedia) {
        return stats;
    }

    stats.insert(QStringLiteral("fileFormat"), getMpvString(m_mpv.get(), "file-format"));
    stats.insert(QStringLiteral("videoCodec"), getMpvString(m_mpv.get(), "video-codec"));
    stats.insert(QStringLiteral("videoWidth"), getMpvInt(m_mpv.get(), "video-params/w"));
    stats.insert(QStringLiteral("videoHeight"), getMpvInt(m_mpv.get(), "video-params/h"));
    stats.insert(QStringLiteral("videoFps"), getMpvDouble(m_mpv.get(), "estimated-vf-fps"));
    stats.insert(QStringLiteral("containerFps"), getMpvDouble(m_mpv.get(), "container-fps"));
    stats.insert(QStringLiteral("videoBitrateKbps"), getMpvDouble(m_mpv.get(), "video-bitrate") / 1000.0);
    stats.insert(QStringLiteral("hwdecCurrent"), getMpvString(m_mpv.get(), "hwdec-current"));
    stats.insert(QStringLiteral("pixelFormat"), getMpvString(m_mpv.get(), "video-params/pixelformat"));
    stats.insert(QStringLiteral("colorPrimaries"), getMpvString(m_mpv.get(), "video-params/primaries"));
    stats.insert(QStringLiteral("colorTransfer"), getMpvString(m_mpv.get(), "video-params/gamma"));
    stats.insert(QStringLiteral("droppedFrames"), getMpvInt(m_mpv.get(), "frame-drop-count"));
    stats.insert(QStringLiteral("audioCodec"), getMpvString(m_mpv.get(), "audio-codec-name"));
    stats.insert(QStringLiteral("audioChannels"), getMpvString(m_mpv.get(), "audio-params/channels"));
    stats.insert(QStringLiteral("audioSampleRate"), getMpvInt(m_mpv.get(), "audio-params/samplerate"));
    stats.insert(QStringLiteral("audioBitrateKbps"), getMpvDouble(m_mpv.get(), "audio-bitrate") / 1000.0);
    stats.insert(QStringLiteral("cacheDuration"), getMpvDouble(m_mpv.get(), "demuxer-cache-duration"));
    stats.insert(QStringLiteral("avSyncMs"), getMpvDouble(m_mpv.get(), "avsync") * 1000.0);
    return stats;
}

void MpvController::copyToClipboard(const QString &text) const
{
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
    }
}

QVariantMap MpvController::queryMediaInfo() const
{
    QVariantMap info;
    if (!m_mpv || !m_hasMedia) {
        return info;
    }

    const QVariantMap stats = queryPlaybackStats();
    const qint64 w = stats.value(QStringLiteral("videoWidth")).toLongLong();
    const qint64 h = stats.value(QStringLiteral("videoHeight")).toLongLong();
    const double fps = stats.value(QStringLiteral("containerFps")).toDouble() > 0.0
        ? stats.value(QStringLiteral("containerFps")).toDouble()
        : stats.value(QStringLiteral("videoFps")).toDouble();
    const double vKbps = stats.value(QStringLiteral("videoBitrateKbps")).toDouble();
    const double aKbps = stats.value(QStringLiteral("audioBitrateKbps")).toDouble();
    const qint64 sampleRate = stats.value(QStringLiteral("audioSampleRate")).toLongLong();

    qint64 rawBytes = 0;
    const QFileInfo fi(m_currentPath);
    if (fi.exists() && fi.isFile()) {
        rawBytes = fi.size();
    } else {
        rawBytes = getMpvInt(m_mpv.get(), "file-size");
    }

    const QString fmt = stats.value(QStringLiteral("fileFormat")).toString().toUpper();
    const QString sizeStr = formatByteSize(rawBytes);
    const QString resStr = (w > 0 && h > 0) ? QStringLiteral("%1 × %2").arg(w).arg(h) : QString{};
    const QString fpsStr = fps > 0.0 ? QStringLiteral("%1 fps").arg(QString::number(fps, 'f', 2)) : QString{};
    const QString vBitStr = vKbps > 0.5 ? QStringLiteral("%1 kbps").arg(qRound(vKbps)) : QString{};
    const QString aSrStr = sampleRate > 0 ? QStringLiteral("%1 Hz").arg(sampleRate) : QString{};
    const QString aBitStr = aKbps > 0.5 ? QStringLiteral("%1 kbps").arg(qRound(aKbps)) : QString{};
    const QString colorPrim = stats.value(QStringLiteral("colorPrimaries")).toString();
    const QString colorTr = stats.value(QStringLiteral("colorTransfer")).toString();
    const QString colorSpace = (!colorPrim.isEmpty() || !colorTr.isEmpty())
        ? QStringLiteral("%1 / %2").arg(colorPrim.isEmpty() ? QStringLiteral("auto") : colorPrim,
                                        colorTr.isEmpty() ? QStringLiteral("auto") : colorTr)
        : QString{};

    QStringList subLangs;
    for (const QVariant &v : m_subtitleTracks) {
        const QString title = v.toMap().value(QStringLiteral("title")).toString();
        if (!title.isEmpty() && subLangs.size() < 4) {
            subLangs.append(title);
        }
    }
    QString subSummary = m_subtitleTracks.isEmpty()
        ? QStringLiteral("None")
        : QStringLiteral("%1 track(s): %2").arg(m_subtitleTracks.size()).arg(subLangs.join(QStringLiteral(", ")));
    if (m_subtitleTracks.size() > 4) {
        subSummary += QStringLiteral(" …");
    }

    const QString vCodec = stats.value(QStringLiteral("videoCodec")).toString();
    const QString pixFmt = stats.value(QStringLiteral("pixelFormat")).toString();
    const QString hwdec = stats.value(QStringLiteral("hwdecCurrent")).toString();
    const QString aCodec = stats.value(QStringLiteral("audioCodec")).toString().toUpper();
    const QString aCh = stats.value(QStringLiteral("audioChannels")).toString();

    info.insert(QStringLiteral("title"), m_mediaTitle);
    info.insert(QStringLiteral("path"), m_currentPath);
    info.insert(QStringLiteral("fileFormat"), fmt.isEmpty() ? QStringLiteral("—") : fmt);
    info.insert(QStringLiteral("fileSize"), sizeStr.isEmpty() ? QStringLiteral("Stream / Unknown") : sizeStr);
    info.insert(QStringLiteral("duration"), formattedDuration());
    info.insert(QStringLiteral("chaptersCount"), static_cast<int>(m_chapters.size()));
    info.insert(QStringLiteral("isAudioOnly"), m_isAudioOnly);

    info.insert(QStringLiteral("videoCodec"), vCodec.isEmpty() ? QStringLiteral("—") : vCodec);
    info.insert(QStringLiteral("resolution"), resStr.isEmpty() ? QStringLiteral("—") : resStr);
    info.insert(QStringLiteral("fps"), fpsStr.isEmpty() ? QStringLiteral("—") : fpsStr);
    info.insert(QStringLiteral("videoBitrate"), vBitStr.isEmpty() ? QStringLiteral("—") : vBitStr);
    info.insert(QStringLiteral("pixelFormat"), pixFmt.isEmpty() ? QStringLiteral("—") : pixFmt);
    info.insert(QStringLiteral("colorSpace"), colorSpace.isEmpty() ? QStringLiteral("—") : colorSpace);
    info.insert(QStringLiteral("hwdec"), hwdec.isEmpty() ? QStringLiteral("Software") : hwdec);

    info.insert(QStringLiteral("audioCodec"), aCodec.isEmpty() ? QStringLiteral("—") : aCodec);
    info.insert(QStringLiteral("audioChannels"), aCh.isEmpty() ? QStringLiteral("—") : aCh);
    info.insert(QStringLiteral("audioSampleRate"), aSrStr.isEmpty() ? QStringLiteral("—") : aSrStr);
    info.insert(QStringLiteral("audioBitrate"), aBitStr.isEmpty() ? QStringLiteral("—") : aBitStr);
    info.insert(QStringLiteral("audioTrackCount"), static_cast<int>(m_audioTracks.size()));
    info.insert(QStringLiteral("artist"), m_artist);
    info.insert(QStringLiteral("album"), m_album);

    info.insert(QStringLiteral("subtitleTrackCount"), static_cast<int>(m_subtitleTracks.size()));
    info.insert(QStringLiteral("subtitleSummary"), subSummary);

    QStringList lines;
    lines << QStringLiteral("Title: %1").arg(m_mediaTitle)
          << QStringLiteral("Location: %1").arg(m_currentPath)
          << QStringLiteral("Container: %1  |  Size: %2  |  Duration: %3")
                 .arg(info.value(QStringLiteral("fileFormat")).toString(),
                      info.value(QStringLiteral("fileSize")).toString(),
                      info.value(QStringLiteral("duration")).toString());
    if (!m_isAudioOnly) {
        lines << QStringLiteral("Video: %1  |  %2  |  %3  |  %4  |  %5 (%6)")
                     .arg(info.value(QStringLiteral("videoCodec")).toString(),
                          info.value(QStringLiteral("resolution")).toString(),
                          info.value(QStringLiteral("fps")).toString(),
                          info.value(QStringLiteral("pixelFormat")).toString(),
                          info.value(QStringLiteral("videoBitrate")).toString(),
                          info.value(QStringLiteral("hwdec")).toString());
    }
    lines << QStringLiteral("Audio (%1 track(s)): %2  |  %3  |  %4  |  %5")
                 .arg(m_audioTracks.size())
                 .arg(info.value(QStringLiteral("audioCodec")).toString(),
                      info.value(QStringLiteral("audioChannels")).toString(),
                      info.value(QStringLiteral("audioSampleRate")).toString(),
                      info.value(QStringLiteral("audioBitrate")).toString());
    lines << QStringLiteral("Subtitles: %1").arg(subSummary);
    info.insert(QStringLiteral("summaryText"), lines.join(QLatin1Char('\n')));

    return info;
}

QString MpvController::chapterTitleAt(double seconds) const
{
    if (m_chapters.isEmpty() || !std::isfinite(seconds)) {
        return {};
    }

    QString title;
    for (const QVariant &entry : m_chapters) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("time")).toDouble() <= seconds + 0.05) {
            title = map.value(QStringLiteral("title")).toString();
        } else {
            break;
        }
    }
    return title;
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
            refreshTrackList();
            refreshChapterList();
            refreshMetadata();
            refreshDisplayTitle();
            emit fileLoaded();
            break;
        case MPV_EVENT_COMMAND_REPLY:
            if (event->reply_userdata == kScreenshotReplyId) {
                const QString savedPath = std::exchange(m_pendingScreenshotPath, {});
                if (event->error >= 0 && !savedPath.isEmpty()) {
                    emit screenshotSaved(savedPath);
                } else {
                    const char *errStr = mpv_error_string(event->error);
                    emit playbackError(QStringLiteral("Screenshot failed: %1").arg(QString::fromUtf8(errStr)));
                }
            }
            break;
        case MPV_EVENT_END_FILE: {
            const auto *endFile = static_cast<const mpv_event_end_file *>(event->data);
            if (endFile != nullptr && endFile->reason == MPV_END_FILE_REASON_ERROR) {
                if (m_sawHttp403) {
                    m_sawHttp403 = false;
                    emit playbackError(QStringLiteral(
                        "Stream blocked (HTTP 403) — click Update yt-dlp in Open URL (Ctrl+U)."));
                } else {
                    const char *errStr = mpv_error_string(endFile->error);
                    emit playbackError(QStringLiteral("Playback error: %1").arg(QString::fromUtf8(errStr)));
                }
            }
            break;
        }
        case MPV_EVENT_LOG_MESSAGE: {
            const auto *msg = static_cast<const mpv_event_log_message *>(event->data);
            if (msg != nullptr && msg->text != nullptr) {
                const QByteArray text = QByteArray(msg->text).trimmed();
                if (!text.isEmpty()) {
                    if (text.contains("HTTP error 403") || text.contains("403 Forbidden")) {
                        m_sawHttp403 = true;
                    }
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
        if (propId == ObservedProp::TrackList) {
            refreshTrackList();
        } else if (propId == ObservedProp::ChapterList) {
            refreshChapterList();
        } else if (propId == ObservedProp::Chapter && m_currentChapter != -1) {
            m_currentChapter = -1;
            emit currentChapterChanged();
        } else if (propId == ObservedProp::AbLoopA && m_abLoopA >= 0.0) {
            m_abLoopA = -1.0;
            emit abLoopChanged();
        } else if (propId == ObservedProp::AbLoopB && m_abLoopB >= 0.0) {
            m_abLoopB = -1.0;
            emit abLoopChanged();
        } else if (propId == ObservedProp::Metadata) {
            refreshMetadata();
        } else if (propId == ObservedProp::AudioDeviceList) {
            refreshAudioDevices();
        } else if (propId == ObservedProp::Aid && m_activeAudioId != 0) {
            m_activeAudioId = 0;
            emit activeTracksChanged();
        } else if (propId == ObservedProp::Sid && m_activeSubtitleId != 0) {
            m_activeSubtitleId = 0;
            emit activeTracksChanged();
        } else if (propId == ObservedProp::SecondarySid && m_activeSecondarySubtitleId != 0) {
            m_activeSecondarySubtitleId = 0;
            emit activeTracksChanged();
        } else if (propId == ObservedProp::TimePos && m_position != 0.0) {
            m_position = 0.0;
            emit positionChanged();
        } else if (propId == ObservedProp::Duration && m_duration != 0.0) {
            m_duration = 0.0;
            emit durationChanged();
        } else if (propId == ObservedProp::MediaTitle && (!m_rawMediaTitle.isEmpty() || !m_mediaTitle.isEmpty())) {
            m_rawMediaTitle.clear();
            refreshDisplayTitle();
        } else if (propId == ObservedProp::Path && !m_currentPath.isEmpty()) {
            m_currentPath.clear();
            m_rawMediaTitle.clear();
            emit currentPathChanged();
            refreshDisplayTitle();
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
        m_rawMediaTitle = str != nullptr ? QString::fromUtf8(str) : QString{};
        refreshDisplayTitle();
        break;
    }
    case ObservedProp::Path: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const QString path = str != nullptr ? QString::fromUtf8(str) : QString{};
        if (m_currentPath != path) {
            m_currentPath = path;
            emit currentPathChanged();
            refreshDisplayTitle();
            updateHasMedia();
        }
        break;
    }
    case ObservedProp::EofReached: {
        const bool val = *static_cast<const int *>(prop->data) != 0;
        if (m_eofReached != val) {
            const bool wasEof = m_eofReached;
            m_eofReached = val;
            emit eofReachedChanged();
            if (!wasEof && m_eofReached && m_hasMedia) {
                emit mediaFinished();
            }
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
    case ObservedProp::TrackList:
        refreshTrackList();
        break;
    case ObservedProp::Aid: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const int idVal = parseTrackId(str);
        if (m_activeAudioId != idVal) {
            m_activeAudioId = idVal;
            emit activeTracksChanged();
        }
        break;
    }
    case ObservedProp::Sid: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const int idVal = parseTrackId(str);
        if (m_activeSubtitleId != idVal) {
            m_activeSubtitleId = idVal;
            emit activeTracksChanged();
        }
        break;
    }
    case ObservedProp::SecondarySid: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const int idVal = parseTrackId(str);
        if (m_activeSecondarySubtitleId != idVal) {
            m_activeSecondarySubtitleId = idVal;
            emit activeTracksChanged();
        }
        break;
    }
    case ObservedProp::ChapterList:
        refreshChapterList();
        break;
    case ObservedProp::Chapter: {
        const int idx = static_cast<int>(*static_cast<const std::int64_t *>(prop->data));
        if (m_currentChapter != idx) {
            m_currentChapter = idx;
            emit currentChapterChanged();
        }
        break;
    }
    case ObservedProp::AbLoopA: {
        const double val = *static_cast<const double *>(prop->data);
        const double normalized = (std::isfinite(val) && val >= 0.0) ? val : -1.0;
        if (!qFuzzyCompare(2.0 + m_abLoopA, 2.0 + normalized)) {
            m_abLoopA = normalized;
            emit abLoopChanged();
        }
        break;
    }
    case ObservedProp::AbLoopB: {
        const double val = *static_cast<const double *>(prop->data);
        const double normalized = (std::isfinite(val) && val >= 0.0) ? val : -1.0;
        if (!qFuzzyCompare(2.0 + m_abLoopB, 2.0 + normalized)) {
            m_abLoopB = normalized;
            emit abLoopChanged();
        }
        break;
    }
    case ObservedProp::Metadata:
        refreshMetadata();
        break;
    case ObservedProp::AudioDeviceList:
        refreshAudioDevices();
        break;
    case ObservedProp::AudioDevice: {
        const char *str = *static_cast<const char *const *>(prop->data);
        const QString dev = (str != nullptr && std::strlen(str) > 0)
            ? QString::fromUtf8(str)
            : QStringLiteral("auto");
        if (m_activeAudioDevice != dev) {
            m_activeAudioDevice = dev;
            emit audioStudioChanged();
        }
        break;
    }
    }
}

void MpvController::refreshAudioDevices()
{
    if (!m_mpv) {
        return;
    }

    if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
        const QVariantList fallback{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("auto")},
            {QStringLiteral("label"), QStringLiteral("System Default (Auto)")}
        }};
        if (m_audioDevices != fallback) {
            m_audioDevices = fallback;
            emit audioDevicesChanged();
        }
        return;
    }

    struct RawDevice {
        QString id;
        QString label;
    };
    QList<RawDevice> rawDevices;

    MpvNodeGuard guard;
    if (mpv_get_property(m_mpv.get(), "audio-device-list", MPV_FORMAT_NODE, &guard.node) >= 0
        && guard.node.format == MPV_FORMAT_NODE_ARRAY
        && guard.node.u.list != nullptr) {
        const mpv_node_list *arr = guard.node.u.list;
        for (int i = 0; i < arr->num; ++i) {
            const mpv_node &item = arr->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP || item.u.list == nullptr) {
                continue;
            }
            const mpv_node_list *map = item.u.list;
            const QString id = nodeToString(findMapValue(map, "name")).trimmed();
            if (id.isEmpty()) {
                continue;
            }
            QString desc = nodeToString(findMapValue(map, "description")).trimmed();
            if (id == QLatin1String("auto") && (desc.isEmpty() || desc == QLatin1String("Autoselect device"))) {
                desc = QStringLiteral("System Default (Auto)");
            } else if (desc.isEmpty()) {
                desc = id;
            }
            rawDevices.append({id, desc});
        }
    }

    auto hasPrefix = [&rawDevices](const QLatin1String prefix) {
        return std::any_of(rawDevices.cbegin(), rawDevices.cend(), [prefix](const RawDevice &dev) {
            return dev.id.startsWith(prefix);
        });
    };

    QString preferredPrefix;
    if (hasPrefix(QLatin1String("pipewire/"))) {
        preferredPrefix = QStringLiteral("pipewire/");
    } else if (hasPrefix(QLatin1String("pulse/"))) {
        preferredPrefix = QStringLiteral("pulse/");
    } else if (hasPrefix(QLatin1String("wasapi/"))) {
        preferredPrefix = QStringLiteral("wasapi/");
    } else if (hasPrefix(QLatin1String("coreaudio/"))) {
        preferredPrefix = QStringLiteral("coreaudio/");
    }

    // Upgrade legacy saved pulse/ device to matching pipewire/ sink when PipeWire is primary.
    if (preferredPrefix == QLatin1String("pipewire/")
        && m_activeAudioDevice.startsWith(QLatin1String("pulse/"))) {
        const QString upgraded = QStringLiteral("pipewire/") + m_activeAudioDevice.mid(6);
        const bool exists = std::any_of(rawDevices.cbegin(), rawDevices.cend(), [&upgraded](const RawDevice &d) {
            return d.id == upgraded;
        });
        if (exists) {
            setAudioDevice(upgraded);
        }
    }

    QVariantList devices;
    devices.append(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("auto")},
        {QStringLiteral("label"), QStringLiteral("System Default (Auto)")}
    });

    for (const RawDevice &dev : rawDevices) {
        if (dev.id == QLatin1String("auto")) {
            continue;
        }
        const bool matchesPreferred = preferredPrefix.isEmpty() || dev.id.startsWith(preferredPrefix);
        if (!matchesPreferred && dev.id != m_activeAudioDevice) {
            continue;
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), dev.id);
        entry.insert(QStringLiteral("label"), dev.label);
        devices.append(entry);
    }

    if (m_audioDevices != devices) {
        m_audioDevices = std::move(devices);
        emit audioDevicesChanged();
    }
}

void MpvController::refreshTrackList()
{
    if (!m_mpv) {
        return;
    }

    MpvNodeGuard guard;
    if (mpv_get_property(m_mpv.get(), "track-list", MPV_FORMAT_NODE, &guard.node) < 0) {
        return;
    }

    QVariantList audio;
    QVariantList subtitles;
    bool hasRealVideo = false;

    if (guard.node.format == MPV_FORMAT_NODE_ARRAY && guard.node.u.list != nullptr) {
        const mpv_node_list *arr = guard.node.u.list;
        for (int i = 0; i < arr->num; ++i) {
            const mpv_node &item = arr->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP || item.u.list == nullptr) {
                continue;
            }
            const mpv_node_list *map = item.u.list;
            const QString type = nodeToString(findMapValue(map, "type"));
            if (type == QLatin1String("video")) {
                const mpv_node *artNode = findMapValue(map, "albumart");
                const bool isAlbumArt = artNode != nullptr
                    && artNode->format == MPV_FORMAT_FLAG
                    && artNode->u.flag != 0;
                if (!isAlbumArt) {
                    hasRealVideo = true;
                }
                continue;
            }
            if (type != QLatin1String("audio") && type != QLatin1String("sub")) {
                continue;
            }

            const mpv_node *idNode = findMapValue(map, "id");
            const int id = idNode != nullptr && idNode->format == MPV_FORMAT_INT64
                ? static_cast<int>(idNode->u.int64)
                : 0;
            if (id <= 0) {
                continue;
            }

            const QString title = nodeToString(findMapValue(map, "title"));
            const QString lang = nodeToString(findMapValue(map, "lang"));
            const QString codec = nodeToString(findMapValue(map, "codec"));
            const mpv_node *extNode = findMapValue(map, "external");
            const bool external = extNode != nullptr && extNode->format == MPV_FORMAT_FLAG && extNode->u.flag != 0;

            QVariantMap entry;
            entry.insert(QStringLiteral("id"), id);
            entry.insert(QStringLiteral("title"), buildTrackLabel(type, id, title, lang, codec, external));
            entry.insert(QStringLiteral("lang"), lang);
            entry.insert(QStringLiteral("codec"), codec);
            entry.insert(QStringLiteral("external"), external);

            if (type == QLatin1String("audio")) {
                audio.append(entry);
            } else {
                subtitles.append(entry);
            }
        }
    }

    if (m_audioTracks != audio || m_subtitleTracks != subtitles) {
        m_audioTracks = std::move(audio);
        m_subtitleTracks = std::move(subtitles);
        emit tracksChanged();
    }

    const bool audioOnly = m_hasMedia && !m_audioTracks.isEmpty() && !hasRealVideo;
    if (m_isAudioOnly != audioOnly) {
        m_isAudioOnly = audioOnly;
        emit audioOnlyChanged();
    }

    refreshMetadata();
}

void MpvController::refreshMetadata()
{
    if (!m_mpv || !m_hasMedia) {
        return;
    }

    QString artist;
    QString album;
    MpvNodeGuard metaGuard;
    if (mpv_get_property(m_mpv.get(), "metadata", MPV_FORMAT_NODE, &metaGuard.node) >= 0
        && metaGuard.node.format == MPV_FORMAT_NODE_MAP
        && metaGuard.node.u.list != nullptr) {
        const mpv_node_list *map = metaGuard.node.u.list;
        artist = nodeToString(findMapValueCaseInsensitive(map, "artist")).trimmed();
        if (artist.isEmpty()) {
            artist = nodeToString(findMapValueCaseInsensitive(map, "album_artist")).trimmed();
        }
        album = nodeToString(findMapValueCaseInsensitive(map, "album")).trimmed();
    }

    QStringList specParts;
    const QString codec = getMpvString(m_mpv.get(), "audio-codec-name").trimmed();
    if (!codec.isEmpty()) {
        specParts.append(codec.toUpper());
    }

    const qint64 sampleRate = getMpvInt(m_mpv.get(), "audio-params/samplerate");
    if (sampleRate > 0) {
        const double khz = static_cast<double>(sampleRate) / 1000.0;
        if (std::abs(khz - std::round(khz)) < 0.05) {
            specParts.append(QStringLiteral("%1 kHz").arg(qRound(khz)));
        } else {
            specParts.append(QStringLiteral("%1 kHz").arg(QString::number(khz, 'f', 1)));
        }
    }

    const QString bitDepth = formatBitDepthLabel(getMpvString(m_mpv.get(), "audio-params/format"));
    if (!bitDepth.isEmpty()) {
        specParts.append(bitDepth);
    }

    QString channels = getMpvString(m_mpv.get(), "audio-params/channels").trimmed();
    if (!channels.isEmpty()) {
        channels[0] = channels[0].toUpper();
        specParts.append(channels);
    }

    const double bitrateKbps = getMpvDouble(m_mpv.get(), "audio-bitrate") / 1000.0;
    if (bitrateKbps > 1.0) {
        specParts.append(QStringLiteral("%1 kbps").arg(qRound(bitrateKbps)));
    }

    const QString summary = specParts.join(QStringLiteral(" • "));
    if (m_artist != artist || m_album != album || m_audioSpecSummary != summary) {
        m_artist = artist;
        m_album = album;
        m_audioSpecSummary = summary;
        emit metadataChanged();
    }
}

void MpvController::refreshChapterList()
{
    if (!m_mpv) {
        return;
    }

    MpvNodeGuard guard;
    if (mpv_get_property(m_mpv.get(), "chapter-list", MPV_FORMAT_NODE, &guard.node) < 0) {
        return;
    }

    QVariantList chapters;
    if (guard.node.format == MPV_FORMAT_NODE_ARRAY && guard.node.u.list != nullptr) {
        const mpv_node_list *arr = guard.node.u.list;
        for (int i = 0; i < arr->num; ++i) {
            const mpv_node &item = arr->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP || item.u.list == nullptr) {
                continue;
            }
            const mpv_node_list *map = item.u.list;
            const mpv_node *timeNode = findMapValue(map, "time");
            double timeSec = 0.0;
            if (timeNode != nullptr && timeNode->format == MPV_FORMAT_DOUBLE) {
                timeSec = timeNode->u.double_;
            } else if (timeNode != nullptr && timeNode->format == MPV_FORMAT_INT64) {
                timeSec = static_cast<double>(timeNode->u.int64);
            }

            QString title = nodeToString(findMapValue(map, "title")).trimmed();
            if (title.isEmpty()) {
                title = QStringLiteral("Chapter %1").arg(i + 1);
            }

            QVariantMap entry;
            entry.insert(QStringLiteral("index"), i);
            entry.insert(QStringLiteral("title"), title);
            entry.insert(QStringLiteral("time"), timeSec);
            chapters.append(entry);
        }
    }

    if (m_chapters != chapters) {
        m_chapters = std::move(chapters);
        emit chaptersChanged();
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
            m_audioTracks.clear();
            m_subtitleTracks.clear();
            m_activeAudioId = 0;
            m_activeSubtitleId = 0;
            m_activeSecondarySubtitleId = 0;
            m_chapters.clear();
            m_currentChapter = -1;
            m_abLoopA = -1.0;
            m_abLoopB = -1.0;
            m_pendingScreenshotPath.clear();
            m_rawMediaTitle.clear();
            refreshDisplayTitle();

            const bool hadAudioOnly = m_isAudioOnly;
            const bool hadMeta = !m_artist.isEmpty() || !m_album.isEmpty() || !m_audioSpecSummary.isEmpty();
            m_isAudioOnly = false;
            m_artist.clear();
            m_album.clear();
            m_audioSpecSummary.clear();

            emit positionChanged();
            emit durationChanged();
            emit eofReachedChanged();
            emit tracksChanged();
            emit activeTracksChanged();
            emit chaptersChanged();
            emit currentChapterChanged();
            emit abLoopChanged();
            if (hadAudioOnly) {
                emit audioOnlyChanged();
            }
            if (hadMeta) {
                emit metadataChanged();
            }
        }
        emit hasMediaChanged();
    }
}

} // namespace smp
