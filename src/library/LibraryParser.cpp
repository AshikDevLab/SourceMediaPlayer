#include "library/LibraryParser.hpp"

#include "library/MediaScanner.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace smp::LibraryParser {

namespace {

QString cleanTokenString(QString text)
{
    text.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]")));
    text.remove(QRegularExpression(QStringLiteral("\\([^\\)]*\\)")));
    text.replace(QLatin1Char('.'), QLatin1Char(' '));
    text.replace(QLatin1Char('_'), QLatin1Char(' '));
    text.remove(QRegularExpression(
        QStringLiteral("\\b(2160p|1080p|720p|480p|4k|uhd|hdr10|hdr|dv|x264|x265|h264|h265|hevc|avc|av1|vp9|10bit|8bit|bluray|bdrip|brrip|webrip|web-dl|webdl|hdrip|dvdrip|remux|aac|dts|ac3|eac3|truehd|atmos|flac|proper|repack)\\b"),
        QRegularExpression::CaseInsensitiveOption));
    text.replace(QRegularExpression(QStringLiteral("^[-\\s•]+|[-\\s•]+$")), QString{});
    text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return text.trimmed();
}

QString extractResolutionTag(const QString &stem)
{
    if (stem.contains(QRegularExpression(QStringLiteral("\\b(2160p|4k|uhd)\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("4K");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\b1080p\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("1080p");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\b720p\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("720p");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\b480p\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("480p");
    }
    return {};
}

QString extractCodecTag(const QString &stem)
{
    if (stem.contains(QRegularExpression(QStringLiteral("\\b(x265|h\\.?265|hevc)\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("HEVC");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\b(x264|h\\.?264|avc)\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("H.264");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\bav1\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("AV1");
    }
    if (stem.contains(QRegularExpression(QStringLiteral("\\bvp9\\b"), QRegularExpression::CaseInsensitiveOption))) {
        return QStringLiteral("VP9");
    }
    return {};
}

int extractYear(const QString &text)
{
    static const QRegularExpression kYearRe(QStringLiteral("\\b(19\\d{2}|20\\d{2})\\b"));
    const QRegularExpressionMatch m = kYearRe.match(text);
    return m.hasMatch() ? m.captured(1).toInt() : 0;
}

QString resolveSeriesFromFolders(const QString &filePath)
{
    static const QRegularExpression kSeasonFolderRe(
        QStringLiteral("^(?:season[\\s._-]*|s)\\d{1,2}$"),
        QRegularExpression::CaseInsensitiveOption);

    const QString parentPath = QDir::cleanPath(QFileInfo(filePath).path());
    const QString leaf = QFileInfo(parentPath).fileName().trimmed();
    if (kSeasonFolderRe.match(leaf).hasMatch()) {
        const QString grandParentPath = QDir::cleanPath(QFileInfo(parentPath).path());
        const QString showDir = cleanTokenString(QFileInfo(grandParentPath).fileName());
        if (!showDir.isEmpty()) {
            return showDir;
        }
    }
    return cleanTokenString(leaf);
}

} // namespace

ParsedMediaInfo parseFilePath(const QString &filePath)
{
    ParsedMediaInfo info;
    const QFileInfo fi(filePath);
    const QString stem = fi.completeBaseName();

    if (MediaScanner::isAudioFile(filePath)) {
        info.mediaType = QStringLiteral("music");
        QString title = stem;
        title.remove(QRegularExpression(QStringLiteral("^\\d{1,3}[\\s._-]+")));
        title = title.replace(QLatin1Char('_'), QLatin1Char(' ')).trimmed();
        info.title = title.isEmpty() ? stem : title;

        const QString albumPath = QDir::cleanPath(fi.path());
        const QString albumName = QFileInfo(albumPath).fileName().trimmed();
        if (!albumName.isEmpty() && albumName != QLatin1String(".") && albumName != QLatin1String("/")) {
            info.album = albumName;
            const QString artistPath = QDir::cleanPath(QFileInfo(albumPath).path());
            const QString artistName = QFileInfo(artistPath).fileName().trimmed();
            if (!artistName.isEmpty() && artistName != QLatin1String(".") && artistName != QLatin1String("/")) {
                info.artist = artistName;
            }
        }
        return info;
    }

    info.resolutionTag = extractResolutionTag(stem);
    info.codecTag = extractCodecTag(stem);
    info.year = extractYear(stem);

    static const QRegularExpression kSxxExxRe(
        QStringLiteral("^(.*?)[\\s._-]*S(\\d{1,2})\\s*E(\\d{1,3})(.*)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kAltNxNNRe(
        QStringLiteral("^(.*?)[\\s._-]+(\\d{1,2})x(\\d{2,3})(.*)$"),
        QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatch epMatch = kSxxExxRe.match(stem);
    if (!epMatch.hasMatch()) {
        epMatch = kAltNxNNRe.match(stem);
    }

    if (epMatch.hasMatch()) {
        info.mediaType = QStringLiteral("episode");
        info.season = epMatch.captured(2).toInt();
        info.episode = epMatch.captured(3).toInt();

        QString series = cleanTokenString(epMatch.captured(1));
        if (series.isEmpty()) {
            series = resolveSeriesFromFolders(filePath);
        }
        info.seriesName = series.isEmpty() ? QStringLiteral("Unknown Series") : series;

        QString epTitle = cleanTokenString(epMatch.captured(4));
        if (epTitle.isEmpty()) {
            epTitle = QStringLiteral("S%1E%2")
                          .arg(info.season, 2, 10, QLatin1Char('0'))
                          .arg(info.episode, 2, 10, QLatin1Char('0'));
        }
        info.title = epTitle;
        return info;
    }

    // Folder-assisted TV match: Parent is "Season 2" / "S04" / "s4" and filename has E05 / Ep 05.
    static const QRegularExpression kSeasonDirRe(
        QStringLiteral("^(?:season[\\s._-]*|s)(\\d{1,2})$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kEpOnlyRe(
        QStringLiteral("\\bE(?:p(?:isode)?)?\\s*(\\d{1,3})\\b(.*)$"),
        QRegularExpression::CaseInsensitiveOption);

    const QRegularExpressionMatch dirMatch = kSeasonDirRe.match(fi.absoluteDir().dirName().trimmed());
    const QRegularExpressionMatch fileEpMatch = kEpOnlyRe.match(stem);
    if (dirMatch.hasMatch() && fileEpMatch.hasMatch()) {
        info.mediaType = QStringLiteral("episode");
        info.season = dirMatch.captured(1).toInt();
        info.episode = fileEpMatch.captured(1).toInt();
        info.seriesName = resolveSeriesFromFolders(filePath);
        if (info.seriesName.isEmpty()) {
            info.seriesName = QStringLiteral("Unknown Series");
        }

        QString epTitle = cleanTokenString(fileEpMatch.captured(2));
        if (epTitle.isEmpty()) {
            epTitle = QStringLiteral("Episode %1").arg(info.episode);
        }
        info.title = epTitle;
        return info;
    }

    info.mediaType = QStringLiteral("movie");
    QString movieTitle = cleanTokenString(stem);
    if (info.year > 0) {
        movieTitle.remove(QRegularExpression(QStringLiteral("\\b%1\\b").arg(info.year)));
        movieTitle.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
        movieTitle = movieTitle.trimmed();
    }
    info.title = movieTitle.isEmpty() ? stem : movieTitle;
    return info;
}

} // namespace smp::LibraryParser
