#include "library/MediaScanner.hpp"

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

bool naturalLess(const QString &a, const QString &b)
{
    int ia = 0;
    int ib = 0;
    const int na = a.size();
    const int nb = b.size();

    while (ia < na && ib < nb) {
        const QChar ca = a.at(ia);
        const QChar cb = b.at(ib);

        if (ca.isDigit() && cb.isDigit()) {
            const int startA = ia;
            const int startB = ib;
            while (ia < na && a.at(ia).isDigit()) {
                ++ia;
            }
            while (ib < nb && b.at(ib).isDigit()) {
                ++ib;
            }

            int sigA = startA;
            while (sigA < ia && a.at(sigA).digitValue() == 0) {
                ++sigA;
            }
            int sigB = startB;
            while (sigB < ib && b.at(sigB).digitValue() == 0) {
                ++sigB;
            }

            const int lenA = ia - sigA;
            const int lenB = ib - sigB;
            if (lenA != lenB) {
                return lenA < lenB;
            }

            for (int k = 0; k < lenA; ++k) {
                const int da = a.at(sigA + k).digitValue();
                const int db = b.at(sigB + k).digitValue();
                if (da != db) {
                    return da < db;
                }
            }

            const int rawLenA = ia - startA;
            const int rawLenB = ib - startB;
            if (rawLenA != rawLenB) {
                return rawLenA < rawLenB;
            }
            continue;
        }

        const QChar la = ca.toLower();
        const QChar lb = cb.toLower();
        if (la != lb) {
            return la < lb;
        }
        ++ia;
        ++ib;
    }

    if (ia != na || ib != nb) {
        return ia == na;
    }
    return a < b;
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

    std::sort(files.begin(), files.end(), naturalLess);

    return files;
}

} // namespace smp::MediaScanner
