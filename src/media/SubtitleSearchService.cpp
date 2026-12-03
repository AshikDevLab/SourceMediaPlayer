#include "media/SubtitleSearchService.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QVariantMap>

namespace smp {

namespace {

constexpr const char *kOpenSubtitlesApiBase = "https://api.opensubtitles.com/api/v1";
constexpr const char *kUserAgent = "SourceMediaPlayer v1.0";

QString extractApiError(const QByteArray &body, const QString &fallback)
{
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QString msg = doc.object().value(QStringLiteral("message")).toString().trimmed();
        if (!msg.isEmpty()) {
            return msg;
        }
    }
    return fallback;
}

} // namespace

SubtitleSearchService::SubtitleSearchService(QObject *parent)
    : QObject(parent)
{
}

SubtitleSearchService::~SubtitleSearchService()
{
    abortActiveReply();
}

QString SubtitleSearchService::cleanMediaQuery(const QString &titleOrPath)
{
    QString raw = titleOrPath.trimmed();
    if (raw.isEmpty()) {
        return {};
    }

    if (raw.contains(QLatin1Char('/')) || raw.contains(QLatin1Char('\\'))) {
        const QFileInfo info(raw);
        if (!info.completeBaseName().isEmpty()) {
            raw = info.completeBaseName();
        }
    }

    // Strip known media extensions even when called with a bare filename or fallback media-title.
    raw.remove(QRegularExpression(
        QStringLiteral("\\.(mkv|mp4|avi|webm|mov|m4v|ts|flv|wmv|mp3|flac|wav|ogg|opus|m4a|aac)$"),
        QRegularExpression::CaseInsensitiveOption));

    // Strip bracketed tags and release metadata before building search terms.
    raw.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]")));
    raw.remove(QRegularExpression(QStringLiteral("\\([^\\)]*\\)")));
    raw.replace(QLatin1Char('.'), QLatin1Char(' '));
    raw.replace(QLatin1Char('_'), QLatin1Char(' '));
    raw.remove(QRegularExpression(
        QStringLiteral("\\b(2160p|1080p|720p|480p|4k|uhd|hdr|x264|x265|h264|h265|hevc|av1|10bit|bluray|bdrip|webrip|web-dl|webdl|hdrip|remux|aac|dts|ac3|eac3)\\b"),
        QRegularExpression::CaseInsensitiveOption));
    raw.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return raw.trimmed();
}

QVariantList SubtitleSearchService::parseSearchResponse(const QByteArray &jsonData)
{
    QVariantList out;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) {
        return out;
    }

    const QJsonArray data = doc.object().value(QStringLiteral("data")).toArray();
    for (const QJsonValue &entry : data) {
        if (!entry.isObject()) {
            continue;
        }
        const QJsonObject attrs = entry.toObject().value(QStringLiteral("attributes")).toObject();
        const QJsonArray files = attrs.value(QStringLiteral("files")).toArray();
        if (files.isEmpty() || !files.first().isObject()) {
            continue;
        }

        const QJsonObject firstFile = files.first().toObject();
        const int fileId = firstFile.value(QStringLiteral("file_id")).toInt();
        if (fileId <= 0) {
            continue;
        }

        QString fileName = firstFile.value(QStringLiteral("file_name")).toString().trimmed();
        const QString release = attrs.value(QStringLiteral("release")).toString().trimmed();
        if (fileName.isEmpty()) {
            fileName = release.isEmpty()
                ? QStringLiteral("subtitle_%1.srt").arg(fileId)
                : release + QStringLiteral(".srt");
        }

        QVariantMap row;
        row.insert(QStringLiteral("fileId"), fileId);
        row.insert(QStringLiteral("fileName"), fileName);
        row.insert(QStringLiteral("release"), release.isEmpty() ? fileName : release);
        row.insert(QStringLiteral("language"), attrs.value(QStringLiteral("language")).toString().trimmed().toUpper());
        row.insert(QStringLiteral("downloadCount"), attrs.value(QStringLiteral("download_count")).toInt());
        row.insert(QStringLiteral("rating"), attrs.value(QStringLiteral("ratings")).toDouble());
        row.insert(QStringLiteral("hearingImpaired"), attrs.value(QStringLiteral("hearing_impaired")).toBool());
        out.append(row);
    }

    return out;
}

QString SubtitleSearchService::parseDownloadLink(const QByteArray &jsonData)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) {
        return {};
    }
    return doc.object().value(QStringLiteral("link")).toString().trimmed();
}

QString SubtitleSearchService::suggestQuery(const QString &titleOrPath) const
{
    return cleanMediaQuery(titleOrPath);
}

void SubtitleSearchService::search(const QString &query, const QString &language, const QString &apiKey)
{
    const QString cleanedQuery = query.trimmed();
    const QString cleanedKey = apiKey.trimmed();

    if (cleanedQuery.isEmpty()) {
        setStatusMessage(QStringLiteral("Enter a movie or episode title to search."));
        emit searchError(m_statusMessage);
        return;
    }

    if (cleanedKey.isEmpty()) {
        setStatusMessage(QStringLiteral("Add a free OpenSubtitles.com API key in Preferences (Ctrl+,) to search online subtitles."));
        emit searchError(m_statusMessage);
        return;
    }

    abortActiveReply();
    setBusy(true);
    setStatusMessage(QStringLiteral("Searching OpenSubtitles…"));

    QUrl url(QString::fromLatin1(kOpenSubtitlesApiBase) + QStringLiteral("/subtitles"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("query"), cleanedQuery);
    const QString cleanedLang = language.trimmed().toLower();
    if (!cleanedLang.isEmpty() && cleanedLang != QLatin1String("all")) {
        q.addQueryItem(QStringLiteral("languages"), cleanedLang);
    }
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("Api-Key", cleanedKey.toUtf8());

    QNetworkReply *reply = m_nam.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const QByteArray body = reply->readAll();
        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (m_activeReply == reply) {
            m_activeReply = nullptr;
        }
        reply->deleteLater();
        setBusy(false);

        if (netErr == QNetworkReply::OperationCanceledError) {
            return;
        }

        if (netErr != QNetworkReply::NoError || httpCode >= 400) {
            const QString msg = extractApiError(body, errStr);
            setStatusMessage(QStringLiteral("Subtitle search failed: %1").arg(msg));
            emit searchError(m_statusMessage);
            return;
        }

        m_results = parseSearchResponse(body);
        emit resultsChanged();
        setStatusMessage(
            m_results.isEmpty()
                ? QStringLiteral("No subtitles found for your query.")
                : QStringLiteral("Found %1 subtitle(s).").arg(m_results.size()));
    });
}

void SubtitleSearchService::downloadSubtitle(int fileId, const QString &fileName, const QString &apiKey)
{
    const QString cleanedKey = apiKey.trimmed();
    if (fileId <= 0 || cleanedKey.isEmpty()) {
        setStatusMessage(QStringLiteral("Missing subtitle file ID or OpenSubtitles API key."));
        emit searchError(m_statusMessage);
        return;
    }

    abortActiveReply();
    setBusy(true);
    setStatusMessage(QStringLiteral("Requesting subtitle download…"));

    const QUrl url(QString::fromLatin1(kOpenSubtitlesApiBase) + QStringLiteral("/download"));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("Api-Key", cleanedKey.toUtf8());

    QJsonObject payload;
    payload.insert(QStringLiteral("file_id"), fileId);

    QNetworkReply *reply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, fileId, fileName]() {
        const QByteArray body = reply->readAll();
        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (m_activeReply == reply) {
            m_activeReply = nullptr;
        }
        reply->deleteLater();

        if (netErr == QNetworkReply::OperationCanceledError) {
            setBusy(false);
            return;
        }

        if (netErr != QNetworkReply::NoError || httpCode >= 400) {
            setBusy(false);
            const QString msg = extractApiError(body, errStr);
            setStatusMessage(QStringLiteral("Download request failed: %1").arg(msg));
            emit searchError(m_statusMessage);
            return;
        }

        const QString link = parseDownloadLink(body);
        if (link.isEmpty()) {
            setBusy(false);
            setStatusMessage(QStringLiteral("OpenSubtitles did not return a download link."));
            emit searchError(m_statusMessage);
            return;
        }

        QNetworkRequest fileReq{QUrl(link)};
        fileReq.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
        QNetworkReply *dlReply = m_nam.get(fileReq);
        m_activeReply = dlReply;

        connect(dlReply, &QNetworkReply::finished, this, [this, dlReply, fileId, fileName]() {
            const QByteArray subBytes = dlReply->readAll();
            const auto dlErr = dlReply->error();
            const QString dlErrStr = dlReply->errorString();

            if (m_activeReply == dlReply) {
                m_activeReply = nullptr;
            }
            dlReply->deleteLater();
            setBusy(false);

            if (dlErr == QNetworkReply::OperationCanceledError) {
                return;
            }
            if (dlErr != QNetworkReply::NoError || subBytes.isEmpty()) {
                setStatusMessage(QStringLiteral("Subtitle download failed: %1").arg(dlErrStr));
                emit searchError(m_statusMessage);
                return;
            }

            QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
            if (cacheRoot.isEmpty()) {
                cacheRoot = QDir::tempPath() + QStringLiteral("/sourcemediaplayer");
            }
            const QString subDir = cacheRoot + QStringLiteral("/subtitles");
            QDir().mkpath(subDir);

            QString safeName = QFileInfo(fileName).fileName();
            safeName.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]+")), QStringLiteral("_"));
            if (safeName.isEmpty()) {
                safeName = QStringLiteral("subtitle_%1.srt").arg(fileId);
            }

            const QString destPath = QDir(subDir).filePath(safeName);
            QFile outFile(destPath);
            if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)
                || outFile.write(subBytes) != subBytes.size()) {
                setStatusMessage(QStringLiteral("Unable to save subtitle file locally."));
                emit searchError(m_statusMessage);
                return;
            }

            setStatusMessage(QStringLiteral("Subtitle saved and loaded."));
            emit subtitleDownloaded(destPath);
        });
    });
}

void SubtitleSearchService::clearResults()
{
    abortActiveReply();
    if (!m_results.isEmpty()) {
        m_results.clear();
        emit resultsChanged();
    }
    setStatusMessage({});
}

void SubtitleSearchService::setBusy(bool busy)
{
    if (m_busy != busy) {
        m_busy = busy;
        emit busyChanged();
    }
}

void SubtitleSearchService::setStatusMessage(const QString &message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
    }
}

void SubtitleSearchService::abortActiveReply()
{
    if (m_activeReply != nullptr) {
        QNetworkReply *reply = m_activeReply;
        m_activeReply = nullptr;
        reply->abort();
        reply->deleteLater();
    }
}

} // namespace smp
