#include "library/MediaScanner.hpp"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QUrl>

#include <algorithm>

namespace smp::MediaScanner {

namespace {

const QSet<QString> &mediaExtensions()
{
    static const QSet<QString> exts{
        QStringLiteral("mp4"),  QStringLiteral("mkv"),  QStringLiteral("avi"),
        QStringLiteral("webm"), QStringLiteral("mov"),  QStringLiteral("m4v"),
        QStringLiteral("ts"),   QStringLiteral("m2ts"), QStringLiteral("mts"),
        QStringLiteral("flv"),  QStringLiteral("wmv"),  QStringLiteral("mpg"),
        QStringLiteral("mpeg"), QStringLiteral("vob"),  QStringLiteral("ogv"),
        QStringLiteral("3gp"),  QStringLiteral("mp3"),  QStringLiteral("flac"),
        QStringLiteral("wav"),  QStringLiteral("ogg"),  QStringLiteral("opus"),
        QStringLiteral("m4a"),  QStringLiteral("aac"),  QStringLiteral("wma"),
        QStringLiteral("alac"), QStringLiteral("aiff"), QStringLiteral("ape"),
        QStringLiteral("wv"),   QStringLiteral("dsf")
    };
    return exts;
}

const QSet<QString> &audioExtensions()
{
    static const QSet<QString> exts{
        QStringLiteral("mp3"),  QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("ogg"),  QStringLiteral("opus"), QStringLiteral("m4a"),
        QStringLiteral("aac"),  QStringLiteral("wma"),  QStringLiteral("alac"),
        QStringLiteral("aiff"), QStringLiteral("ape"),  QStringLiteral("wv"),
        QStringLiteral("dsf")
    };
    return exts;
}

const QSet<QString> &subtitleExtensions()
{
    static const QSet<QString> exts{
        QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
        QStringLiteral("vtt"), QStringLiteral("sub"), QStringLiteral("idx"),
        QStringLiteral("sup"), QStringLiteral("lrc")
    };
    return exts;
}

const QSet<QString> &networkSchemes()
{
    static const QSet<QString> schemes{
        QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("rtsp"),
        QStringLiteral("rtmp"), QStringLiteral("mms"),   QStringLiteral("mmsh"),
        QStringLiteral("udp"),  QStringLiteral("ftp")
    };
    return schemes;
}

} // namespace

bool isMediaFile(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return mediaExtensions().contains(ext);
}

bool isAudioFile(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return audioExtensions().contains(ext);
}

bool isSubtitleFile(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return subtitleExtensions().contains(ext);
}

bool isNetworkUrl(const QString &source)
{
    const QUrl url(source.trimmed());
    return url.isValid() && networkSchemes().contains(url.scheme().toLower());
}

QString normalizeSource(const QString &source)
{
    const QString trimmed = source.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    if (isNetworkUrl(trimmed)) {
        return trimmed;
    }

    const QUrl url(trimmed);
    if (url.isLocalFile()) {
        return QDir::cleanPath(url.toLocalFile());
    }

    return QDir::cleanPath(trimmed);
}

QString displayTitleForSource(const QString &source)
{
    if (isNetworkUrl(source)) {
        return source;
    }

    const QFileInfo info(source);
    const QString base = info.completeBaseName();
    return base.isEmpty() ? info.fileName() : base;
}

QStringList scanDirectory(const QString &dirPath)
{
    const QDir dir(dirPath);
    if (!dir.exists()) {
        return {};
    }

    QStringList files;
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::NoSort);
    files.reserve(entries.size());

    for (const QFileInfo &entry : entries) {
        if (isMediaFile(entry.fileName())) {
            files.append(QDir::cleanPath(entry.absoluteFilePath()));
        }
    }

    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(files.begin(), files.end(), [&collator](const QString &a, const QString &b) {
        return collator.compare(a, b) < 0;
    });

    return files;
}

} // namespace smp::MediaScanner
