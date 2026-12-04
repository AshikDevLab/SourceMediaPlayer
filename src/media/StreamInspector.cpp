#include "media/StreamInspector.hpp"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

namespace smp {

namespace {

constexpr int kInspectTimeoutMs = 20000;

QString normalizeCodecLabel(const QString &raw)
{
    const QString lower = raw.trimmed().toLower();
    if (lower.isEmpty() || lower == QLatin1String("none")) {
        return {};
    }
    if (lower.startsWith(QLatin1String("av01"))) {
        return QStringLiteral("AV1");
    }
    if (lower.startsWith(QLatin1String("vp9")) || lower.startsWith(QLatin1String("vp09"))) {
        return QStringLiteral("VP9");
    }
    if (lower.startsWith(QLatin1String("hev")) || lower.contains(QLatin1String("265"))) {
        return QStringLiteral("HEVC");
    }
    if (lower.startsWith(QLatin1String("avc")) || lower.contains(QLatin1String("264"))) {
        return QStringLiteral("H.264");
    }
    return lower.section(QLatin1Char('.'), 0, 0).toUpper();
}

QString heightLabel(int height)
{
    if (height >= 4320) {
        return QStringLiteral("%1p (8K)").arg(height);
    }
    if (height >= 2160) {
        return QStringLiteral("%1p (4K)").arg(height);
    }
    if (height >= 1440) {
        return QStringLiteral("%1p (2K)").arg(height);
    }
    if (height >= 1080) {
        return QStringLiteral("%1p HD").arg(height);
    }
    return QStringLiteral("%1p").arg(height);
}

QString formatApproxSize(double bytes)
{
    if (!std::isfinite(bytes) || bytes <= 0.0) {
        return {};
    }
    const double mb = bytes / (1024.0 * 1024.0);
    if (mb >= 1024.0) {
        return QStringLiteral("~%1 GB").arg(QString::number(mb / 1024.0, 'f', 1));
    }
    return QStringLiteral("~%1 MB").arg(qRound(mb));
}

QString detectYtDlpJsRuntime()
{
    if (!QStandardPaths::findExecutable(QStringLiteral("deno")).isEmpty()) {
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

} // namespace

StreamInspector::StreamInspector(QObject *parent)
    : QObject(parent)
{
    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this]() {
        if (m_process != nullptr && m_process->state() != QProcess::NotRunning) {
            m_canceled = true;
            m_process->kill();
            setBusy(false);
            setStatusMessage(QStringLiteral("Timed out while fetching stream qualities."));
        }
    });
}

StreamInspector::~StreamInspector()
{
    cleanupProcess();
    cleanupDownload();
}

QString StreamInspector::managedYtDlpPath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.local/share/AisDevLab/SourceMediaPlayer");
    }
    const QDir binDir(base + QStringLiteral("/bin"));
#if defined(Q_OS_WIN)
    return binDir.filePath(QStringLiteral("yt-dlp.exe"));
#else
    return binDir.filePath(QStringLiteral("yt-dlp"));
#endif
}

QString StreamInspector::ytDlpDownloadUrl()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_macos");
#else
    return QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp");
#endif
}

QString StreamInspector::resolveYtDlpBinary()
{
    const QString managed = managedYtDlpPath();
    const QFileInfo info(managed);
    if (info.exists() && info.isFile() && info.isExecutable() && info.size() > 0) {
        return info.absoluteFilePath();
    }
    return QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
}

bool StreamInspector::hasManagedYtDlp() const
{
    const QFileInfo info(managedYtDlpPath());
    return info.exists() && info.isFile() && info.isExecutable() && info.size() > 0;
}

bool StreamInspector::ytDlpAvailable() const
{
    return !resolveYtDlpBinary().isEmpty();
}

bool StreamInspector::isInspectableUrl(const QString &url)
{
    const QUrl parsed = QUrl::fromUserInput(url.trimmed());
    if (!parsed.isValid()) {
        return false;
    }
    const QString scheme = parsed.scheme().toLower();
    return (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
        && !parsed.host().isEmpty();
}

QVariantList StreamInspector::parseYtDlpJson(const QByteArray &jsonBytes, QString *titleOut)
{
    if (titleOut != nullptr) {
        titleOut->clear();
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }

    const QJsonObject root = doc.object();
    if (titleOut != nullptr) {
        *titleOut = root.value(QStringLiteral("title")).toString().trimmed();
    }

    struct HeightInfo {
        int fps = 0;
        QString codec;
        double approxBytes = 0.0;
    };
    std::map<int, HeightInfo, std::greater<int>> heightMap;
    bool hasAudio = false;
    double bestAudioAbr = 0.0;
    QString bestAudioCodec;

    const QJsonArray formats = root.value(QStringLiteral("formats")).toArray();
    for (const QJsonValue &val : formats) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject fmt = val.toObject();
        const QString protocol = fmt.value(QStringLiteral("protocol")).toString().toLower();
        const QString ext = fmt.value(QStringLiteral("ext")).toString().toLower();
        const QString vcodec = fmt.value(QStringLiteral("vcodec")).toString().trimmed();
        const QString acodec = fmt.value(QStringLiteral("acodec")).toString().trimmed();

        if (protocol == QLatin1String("mhtml") || ext == QLatin1String("mhtml")) {
            continue;
        }
        const bool hasVideoStream = !vcodec.isEmpty() && vcodec != QLatin1String("none");
        const bool hasAudioStream = !acodec.isEmpty() && acodec != QLatin1String("none");

        const int height = fmt.value(QStringLiteral("height")).toInt(0);
        const int fps = static_cast<int>(std::lround(fmt.value(QStringLiteral("fps")).toDouble(0.0)));
        double bytes = fmt.value(QStringLiteral("filesize")).toDouble(0.0);
        if (bytes <= 0.0) {
            bytes = fmt.value(QStringLiteral("filesize_approx")).toDouble(0.0);
        }

        if (hasVideoStream && height >= 144) {
            auto &entry = heightMap[height];
            if (fps > entry.fps) {
                entry.fps = fps;
                entry.codec = normalizeCodecLabel(vcodec);
                entry.approxBytes = bytes;
            } else if (fps == entry.fps && bytes > entry.approxBytes) {
                entry.codec = normalizeCodecLabel(vcodec);
                entry.approxBytes = bytes;
            }
        } else if (!hasVideoStream && hasAudioStream) {
            hasAudio = true;
            const double abr = fmt.value(QStringLiteral("abr")).toDouble(0.0);
            if (abr >= bestAudioAbr) {
                bestAudioAbr = abr;
                bestAudioCodec = acodec.section(QLatin1Char('.'), 0, 0).toUpper();
            }
        }
    }

    QVariantList result;
    result.append(QVariantMap{
        {QStringLiteral("label"), QStringLiteral("Best Available (Auto)")},
        {QStringLiteral("detail"), QStringLiteral("Highest video + audio quality")},
        {QStringLiteral("format"), QStringLiteral("bestvideo+bestaudio/best")}
    });

    for (const auto &[height, info] : heightMap) {
        QStringList detailParts;
        if (info.fps > 30) {
            detailParts.append(QStringLiteral("%1 fps").arg(info.fps));
        }
        if (!info.codec.isEmpty()) {
            detailParts.append(info.codec);
        }
        const QString sizeStr = formatApproxSize(info.approxBytes);
        if (!sizeStr.isEmpty()) {
            detailParts.append(sizeStr);
        }
        if (detailParts.isEmpty()) {
            detailParts.append(QStringLiteral("Video + Audio"));
        }

        result.append(QVariantMap{
            {QStringLiteral("label"), heightLabel(height)},
            {QStringLiteral("detail"), detailParts.join(QStringLiteral(" • "))},
            {QStringLiteral("format"),
             QStringLiteral("bestvideo[height<=%1]+bestaudio/best[height<=%1]").arg(height)}
        });
    }

    if (hasAudio || !heightMap.empty()) {
        QString audioDetail = QStringLiteral("Stream audio without video");
        if (bestAudioAbr > 0.0 && !bestAudioCodec.isEmpty()) {
            audioDetail = QStringLiteral("%1 • %2 kbps").arg(bestAudioCodec).arg(qRound(bestAudioAbr));
        } else if (!bestAudioCodec.isEmpty()) {
            audioDetail = bestAudioCodec;
        }
        result.append(QVariantMap{
            {QStringLiteral("label"), QStringLiteral("Audio Only (Best)")},
            {QStringLiteral("detail"), audioDetail},
            {QStringLiteral("format"), QStringLiteral("bestaudio/best")}
        });
    }

    return result;
}

bool StreamInspector::updateYtDlp()
{
    if (m_updatingYtDlp) {
        return false;
    }

    cleanupProcess();
    cleanupDownload();

    const QString destPath = managedYtDlpPath();
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    const QString partPath = destPath + QStringLiteral(".part");

    auto outFile = std::make_shared<QFile>(partPath);
    if (!outFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatusMessage(QStringLiteral("Unable to write yt-dlp binary to %1").arg(destPath));
        m_pendingInspectUrl.clear();
        m_pendingPlayUrl.clear();
        m_pendingPlayFormat.clear();
        return false;
    }

    m_canceled = false;
    setUpdatingYtDlp(true);
    setDownloadProgress(0.0);
    setStatusMessage(QStringLiteral("Installing / updating yt-dlp engine…"));

    QNetworkRequest req{QUrl{ytDlpDownloadUrl()}};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("User-Agent", "SourceMediaPlayer/1.0");

    QNetworkReply *reply = m_nam.get(req);
    m_downloadReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, [this, reply, outFile]() {
        if (!m_canceled && outFile->isOpen()) {
            outFile->write(reply->readAll());
        }
    });

    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 recvd, qint64 total) {
        if (total > 0) {
            setDownloadProgress(std::clamp(static_cast<double>(recvd) / static_cast<double>(total), 0.0, 1.0));
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, outFile, destPath, partPath]() {
        if (!m_canceled && outFile->isOpen()) {
            outFile->write(reply->readAll());
            outFile->flush();
        }
        outFile->close();

        const auto err = reply->error();
        const QString errStr = reply->errorString();
        if (m_downloadReply == reply) {
            m_downloadReply = nullptr;
        }
        reply->deleteLater();
        setUpdatingYtDlp(false);

        if (m_canceled) {
            QFile::remove(partPath);
            m_pendingInspectUrl.clear();
            m_pendingPlayUrl.clear();
            m_pendingPlayFormat.clear();
            return;
        }

        if (err != QNetworkReply::NoError || QFileInfo(partPath).size() < 65536) {
            QFile::remove(partPath);
            const QString pendingPlay = std::exchange(m_pendingPlayUrl, {});
            const QString pendingFmt = std::exchange(m_pendingPlayFormat, {});
            m_pendingInspectUrl.clear();

            if (!pendingPlay.isEmpty() && !QStandardPaths::findExecutable(QStringLiteral("yt-dlp")).isEmpty()) {
                setStatusMessage(QStringLiteral("Using system yt-dlp fallback…"));
                emit readyToPlayUrl(pendingPlay, pendingFmt);
                return;
            }
            setStatusMessage(QStringLiteral("yt-dlp update failed: %1").arg(errStr));
            return;
        }

        QFile::remove(destPath);
        if (!QFile::rename(partPath, destPath)) {
            QFile::remove(partPath);
            m_pendingInspectUrl.clear();
            m_pendingPlayUrl.clear();
            m_pendingPlayFormat.clear();
            setStatusMessage(QStringLiteral("Failed to finalize yt-dlp binary."));
            return;
        }

#if !defined(Q_OS_WIN)
        QFile::setPermissions(
            destPath,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                | QFileDevice::ReadOther | QFileDevice::ExeOther);
#endif

        setDownloadProgress(1.0);
        emit ytDlpStatusChanged();
        emit ytDlpUpdated(destPath);
        setStatusMessage(QStringLiteral("yt-dlp updated and ready."));

        const QString inspectTarget = std::exchange(m_pendingInspectUrl, {});
        if (!inspectTarget.isEmpty()) {
            inspectUrl(inspectTarget);
            return;
        }

        const QString playTarget = std::exchange(m_pendingPlayUrl, {});
        const QString playFormat = std::exchange(m_pendingPlayFormat, {});
        if (!playTarget.isEmpty()) {
            emit readyToPlayUrl(playTarget, playFormat);
        }
    });

    return true;
}

bool StreamInspector::ensureYtDlpAndPlay(const QString &url, const QString &formatExpr)
{
    const QString cleaned = url.trimmed();
    if (cleaned.isEmpty()) {
        return false;
    }

    const QString effectiveFormat = formatExpr.trimmed().isEmpty()
        ? QStringLiteral("bestvideo+bestaudio/best")
        : formatExpr.trimmed();

    if (!isInspectableUrl(cleaned) || hasManagedYtDlp()) {
        emit readyToPlayUrl(cleaned, effectiveFormat);
        return true;
    }

    m_pendingPlayUrl = cleaned;
    m_pendingPlayFormat = effectiveFormat;
    if (updateYtDlp()) {
        return true;
    }

    m_pendingPlayUrl.clear();
    m_pendingPlayFormat.clear();
    emit readyToPlayUrl(cleaned, effectiveFormat);
    return true;
}

bool StreamInspector::inspectUrl(const QString &url)
{
    const QString cleaned = url.trimmed();
    if (!isInspectableUrl(cleaned)) {
        setStatusMessage(QStringLiteral("Enter a valid http:// or https:// web URL to fetch qualities."));
        return false;
    }

    if (!hasManagedYtDlp()) {
        m_pendingInspectUrl = cleaned;
        if (updateYtDlp()) {
            return true;
        }
        m_pendingInspectUrl.clear();
    }

    const QString ytdlpExe = resolveYtDlpBinary();
    if (ytdlpExe.isEmpty()) {
        setStatusMessage(QStringLiteral("yt-dlp could not be found. Direct playback is still available."));
        return false;
    }

    cleanupProcess();
    m_canceled = false;
    m_streamTitle.clear();
    m_qualities.clear();
    emit resultsChanged();

    setBusy(true);
    setStatusMessage(QStringLiteral("Fetching available stream qualities…"));

    auto *proc = new QProcess(this);
    m_process = proc;
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int exitCode, QProcess::ExitStatus exitStatus) {
                m_timeoutTimer.stop();
                const QByteArray stdoutData = proc->readAllStandardOutput();
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError()).trimmed();
                if (m_process == proc) {
                    m_process = nullptr;
                }
                proc->deleteLater();
                setBusy(false);

                if (m_canceled) {
                    return;
                }

                if (exitStatus != QProcess::NormalExit || exitCode != 0) {
                    const QString lastLine = stderrText.section(QLatin1Char('\n'), -1).trimmed();
                    setStatusMessage(lastLine.isEmpty()
                                         ? QStringLiteral("Unable to inspect formats for this URL. Try Play Stream directly.")
                                         : lastLine);
                    return;
                }

                QString title;
                const QVariantList parsed = parseYtDlpJson(stdoutData, &title);
                if (parsed.isEmpty()) {
                    setStatusMessage(QStringLiteral("No selectable formats reported. Use Play Stream directly."));
                    return;
                }

                m_streamTitle = title;
                m_qualities = parsed;
                emit resultsChanged();
                setStatusMessage(QStringLiteral("Found %1 quality options.").arg(m_qualities.size()));
            });

    m_timeoutTimer.start(kInspectTimeoutMs);
    QStringList args;
    const QString jsRuntime = detectYtDlpJsRuntime();
    if (!jsRuntime.isEmpty()) {
        args << QStringLiteral("--js-runtimes") << jsRuntime;
    }
    args << QStringLiteral("-J")
         << QStringLiteral("--no-playlist")
         << QStringLiteral("--no-warnings")
         << cleaned;
    proc->start(ytdlpExe, args);
    return true;
}

void StreamInspector::cancel()
{
    m_canceled = true;
    m_pendingInspectUrl.clear();
    m_pendingPlayUrl.clear();
    m_pendingPlayFormat.clear();
    cleanupProcess();
    cleanupDownload();
    setBusy(false);
    setUpdatingYtDlp(false);
    setDownloadProgress(0.0);
    setStatusMessage(QString{});
}

void StreamInspector::clear()
{
    cancel();
    if (!m_streamTitle.isEmpty() || !m_qualities.isEmpty()) {
        m_streamTitle.clear();
        m_qualities.clear();
        emit resultsChanged();
    }
    setStatusMessage(QString{});
}

void StreamInspector::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}

void StreamInspector::setUpdatingYtDlp(bool updating)
{
    if (m_updatingYtDlp == updating) {
        return;
    }
    m_updatingYtDlp = updating;
    emit updatingYtDlpChanged();
}

void StreamInspector::setDownloadProgress(double progress)
{
    const double clamped = std::clamp(progress, 0.0, 1.0);
    if (qFuzzyCompare(1.0 + m_downloadProgress, 1.0 + clamped)) {
        return;
    }
    m_downloadProgress = clamped;
    emit downloadProgressChanged();
}

void StreamInspector::setStatusMessage(const QString &message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void StreamInspector::cleanupProcess()
{
    m_timeoutTimer.stop();
    if (m_process != nullptr) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished(1000);
        }
        m_process->deleteLater();
        m_process = nullptr;
    }
}

void StreamInspector::cleanupDownload()
{
    if (m_downloadReply != nullptr) {
        m_downloadReply->abort();
        m_downloadReply = nullptr;
    }
}

} // namespace smp
