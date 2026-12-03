#include "library/LibraryStore.hpp"

#include "library/LibraryParser.hpp"
#include "library/MediaScanner.hpp"

#include <sqlite3.h>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>
#include <cmath>
#include <vector>

namespace smp {

namespace {

struct ExistingFileStamp {
    qint64 fileSize = -1;
    qint64 modifiedAt = -1;
};

struct ScannedRecord {
    QString path;
    QString folderRoot;
    QString mediaType;
    QString title;
    QString seriesName;
    int season = 0;
    int episode = 0;
    QString artist;
    QString album;
    int year = 0;
    double duration = 0.0;
    QString resolutionTag;
    QString codecTag;
    qint64 fileSize = 0;
    qint64 modifiedAt = 0;
};

QString formatDurationText(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return QStringLiteral("00:00");
    }
    const auto total = static_cast<qint64>(std::floor(seconds));
    const qint64 hours = total / 3600;
    const qint64 minutes = (total % 3600) / 60;
    const qint64 secs = total % 60;

    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString normalizeFolderPath(const QString &input)
{
    QString cleaned = input.trimmed();
    if (cleaned.isEmpty()) {
        return {};
    }
    const QUrl url(cleaned);
    if (url.isLocalFile()) {
        cleaned = url.toLocalFile();
    }
    const QFileInfo info(cleaned);
    if (!info.exists() || !info.isDir()) {
        return {};
    }
    return QDir::cleanPath(info.absoluteFilePath());
}

SqliteStmtPtr prepareStmt(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *raw = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &raw, nullptr) != SQLITE_OK) {
        return nullptr;
    }
    return SqliteStmtPtr(raw);
}

void bindText(sqlite3_stmt *stmt, int idx, const QString &text)
{
    const QByteArray utf8 = text.toUtf8();
    sqlite3_bind_text(stmt, idx, utf8.constData(), static_cast<int>(utf8.size()), SQLITE_TRANSIENT);
}

QString columnText(sqlite3_stmt *stmt, int col)
{
    const auto *txt = reinterpret_cast<const char *>(sqlite3_column_text(stmt, col));
    const int bytes = sqlite3_column_bytes(stmt, col);
    return txt != nullptr ? QString::fromUtf8(txt, bytes) : QString{};
}

} // namespace

LibraryStore::LibraryStore(const QString &dbPath, LibraryProbeFn probeFn, QObject *parent)
    : QObject(parent)
    , m_probeFn(std::move(probeFn))
{
    connect(&m_watcher, &QFutureWatcher<ScanOutcome>::finished, this, &LibraryStore::onScanFinished);

    if (dbPath.isEmpty()) {
        return;
    }

    if (dbPath != QLatin1String(":memory:")) {
        const QFileInfo info(dbPath);
        QDir().mkpath(info.absolutePath());
    }

    sqlite3 *rawDb = nullptr;
    const QByteArray utf8Path = dbPath.toUtf8();
    if (sqlite3_open_v2(
            utf8Path.constData(),
            &rawDb,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
            nullptr) != SQLITE_OK) {
        if (rawDb != nullptr) {
            sqlite3_close_v2(rawDb);
        }
        return;
    }

    m_db.reset(rawDb);
    if (!initSchema()) {
        m_db.reset();
    }
}

LibraryStore::~LibraryStore()
{
    m_rescanQueued = false;
    if (m_watcher.isRunning()) {
        m_watcher.waitForFinished();
    }
}

bool LibraryStore::initSchema()
{
    static constexpr const char *kInitSql = R"sql(
        PRAGMA journal_mode=WAL;
        PRAGMA synchronous=NORMAL;
        PRAGMA foreign_keys=ON;

        CREATE TABLE IF NOT EXISTS library_folders (
            path     TEXT PRIMARY KEY,
            added_at INTEGER NOT NULL
        );

        CREATE TABLE IF NOT EXISTS library_items (
            path           TEXT PRIMARY KEY,
            folder_root    TEXT NOT NULL,
            media_type     TEXT NOT NULL,
            title          TEXT NOT NULL,
            series_name    TEXT NOT NULL,
            season         INTEGER NOT NULL,
            episode        INTEGER NOT NULL,
            artist         TEXT NOT NULL,
            album          TEXT NOT NULL,
            year           INTEGER NOT NULL,
            duration       REAL NOT NULL,
            resolution_tag TEXT NOT NULL,
            codec_tag      TEXT NOT NULL,
            file_size      INTEGER NOT NULL,
            modified_at    INTEGER NOT NULL,
            scanned_at     INTEGER NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_library_items_series
            ON library_items(media_type, series_name, season, episode);

        CREATE INDEX IF NOT EXISTS idx_library_items_folder
            ON library_items(folder_root);
    )sql";

    char *errMsg = nullptr;
    const int rc = sqlite3_exec(m_db.get(), kInitSql, nullptr, nullptr, &errMsg);
    if (errMsg != nullptr) {
        sqlite3_free(errMsg);
    }
    return rc == SQLITE_OK;
}

int LibraryStore::totalCount() const
{
    if (!m_db) {
        return 0;
    }
    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(m_db.get(), "SELECT COUNT(*) FROM library_items;");
    if (!stmt || sqlite3_step(stmt.get()) != SQLITE_ROW) {
        return 0;
    }
    return sqlite3_column_int(stmt.get(), 0);
}

QStringList LibraryStore::watchFolders() const
{
    QStringList list;
    if (!m_db) {
        return list;
    }

    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(
        m_db.get(),
        "SELECT path FROM library_folders ORDER BY added_at ASC, path ASC;");
    if (!stmt) {
        return list;
    }

    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        list.append(columnText(stmt.get(), 0));
    }
    return list;
}

bool LibraryStore::addFolder(const QString &folderUrlOrPath)
{
    if (!m_db) {
        return false;
    }

    const QString cleanDir = normalizeFolderPath(folderUrlOrPath);
    if (cleanDir.isEmpty()) {
        return false;
    }

    bool inserted = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "INSERT OR IGNORE INTO library_folders(path, added_at) VALUES(?1, ?2);");
        if (stmt) {
            bindText(stmt.get(), 1, cleanDir);
            sqlite3_bind_int64(stmt.get(), 2, QDateTime::currentSecsSinceEpoch());
            inserted = sqlite3_step(stmt.get()) == SQLITE_DONE && sqlite3_changes(m_db.get()) > 0;
        }
    }

    if (inserted) {
        emit foldersChanged();
        rescan();
    }
    return inserted;
}

bool LibraryStore::removeFolder(const QString &folderPath)
{
    if (!m_db) {
        return false;
    }

    const QString cleanDir = QDir::cleanPath(folderPath.trimmed());
    if (cleanDir.isEmpty()) {
        return false;
    }

    bool removed = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr delItems = prepareStmt(
            m_db.get(),
            "DELETE FROM library_items WHERE folder_root = ?1;");
        if (delItems) {
            bindText(delItems.get(), 1, cleanDir);
            sqlite3_step(delItems.get());
        }

        const SqliteStmtPtr delFolder = prepareStmt(
            m_db.get(),
            "DELETE FROM library_folders WHERE path = ?1;");
        if (delFolder) {
            bindText(delFolder.get(), 1, cleanDir);
            removed = sqlite3_step(delFolder.get()) == SQLITE_DONE && sqlite3_changes(m_db.get()) > 0;
        }
    }

    if (removed) {
        emit foldersChanged();
        emit libraryChanged();
    }
    return removed;
}

void LibraryStore::rescan()
{
    if (!m_db) {
        return;
    }

    if (m_scanning) {
        m_rescanQueued = true;
        return;
    }

    const QStringList folders = watchFolders();
    m_scanning = true;
    emit scanningChanged();

    m_watcher.setFuture(QtConcurrent::run([this, folders]() {
        return performIncrementalScan(folders);
    }));
}

LibraryStore::ScanOutcome LibraryStore::performIncrementalScan(const QStringList &folders) const
{
    ScanOutcome outcome;
    if (!m_db) {
        return outcome;
    }

    QHash<QString, ExistingFileStamp> existingStamps;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "SELECT path, file_size, modified_at FROM library_items;");
        if (stmt) {
            while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
                ExistingFileStamp stamp;
                stamp.fileSize = sqlite3_column_int64(stmt.get(), 1);
                stamp.modifiedAt = sqlite3_column_int64(stmt.get(), 2);
                existingStamps.insert(columnText(stmt.get(), 0), stamp);
            }
        }
    }

    QSet<QString> seenPaths;
    std::vector<ScannedRecord> toUpsert;

    for (const QString &rootDir : folders) {
        QDirIterator it(
            rootDir,
            QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
            QDirIterator::Subdirectories);

        while (it.hasNext()) {
            const QString rawPath = it.next();
            const QString filePath = QDir::cleanPath(rawPath);
            if (!MediaScanner::isMediaFile(filePath) || seenPaths.contains(filePath)) {
                continue;
            }
            seenPaths.insert(filePath);

            const QFileInfo fi = it.fileInfo();
            const qint64 fSize = fi.size();
            const qint64 mTime = fi.lastModified().toSecsSinceEpoch();

            const auto existingIt = existingStamps.constFind(filePath);
            if (existingIt != existingStamps.constEnd()
                && existingIt->fileSize == fSize
                && existingIt->modifiedAt == mTime) {
                continue;
            }

            LibraryParser::ParsedMediaInfo parsed = LibraryParser::parseFilePath(filePath);
            double duration = 0.0;

            if (m_probeFn) {
                const LibraryProbeResult probed = m_probeFn(filePath);
                if (probed.valid) {
                    duration = std::max(0.0, probed.durationSec);
                    if (parsed.mediaType == QLatin1String("music")) {
                        if (!probed.title.trimmed().isEmpty()) {
                            parsed.title = probed.title.trimmed();
                        }
                        if (!probed.artist.trimmed().isEmpty()) {
                            parsed.artist = probed.artist.trimmed();
                        }
                        if (!probed.album.trimmed().isEmpty()) {
                            parsed.album = probed.album.trimmed();
                        }
                    }
                    if (parsed.codecTag.isEmpty() && !probed.codecTag.trimmed().isEmpty()) {
                        parsed.codecTag = probed.codecTag.trimmed();
                    }
                }
            }

            toUpsert.push_back(ScannedRecord{
                filePath,
                rootDir,
                parsed.mediaType,
                parsed.title,
                parsed.seriesName,
                parsed.season,
                parsed.episode,
                parsed.artist,
                parsed.album,
                parsed.year,
                duration,
                parsed.resolutionTag,
                parsed.codecTag,
                fSize,
                mTime
            });
        }
    }

    QStringList toDelete;
    for (auto it = existingStamps.cbegin(); it != existingStamps.cend(); ++it) {
        if (!seenPaths.contains(it.key())) {
            toDelete.append(it.key());
        }
    }

    if (toUpsert.empty() && toDelete.isEmpty()) {
        return outcome;
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    std::lock_guard lock(m_mutex);

    char *errMsg = nullptr;
    if (sqlite3_exec(m_db.get(), "BEGIN TRANSACTION;", nullptr, nullptr, &errMsg) != SQLITE_OK) {
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
        return outcome;
    }

    if (!toUpsert.empty()) {
        const SqliteStmtPtr upsertStmt = prepareStmt(
            m_db.get(),
            "INSERT INTO library_items("
            "path, folder_root, media_type, title, series_name, season, episode, "
            "artist, album, year, duration, resolution_tag, codec_tag, file_size, modified_at, scanned_at) "
            "VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16) "
            "ON CONFLICT(path) DO UPDATE SET "
            "folder_root = excluded.folder_root, "
            "media_type = excluded.media_type, "
            "title = excluded.title, "
            "series_name = excluded.series_name, "
            "season = excluded.season, "
            "episode = excluded.episode, "
            "artist = excluded.artist, "
            "album = excluded.album, "
            "year = excluded.year, "
            "duration = excluded.duration, "
            "resolution_tag = excluded.resolution_tag, "
            "codec_tag = excluded.codec_tag, "
            "file_size = excluded.file_size, "
            "modified_at = excluded.modified_at, "
            "scanned_at = excluded.scanned_at;");

        if (upsertStmt) {
            for (const ScannedRecord &rec : toUpsert) {
                sqlite3_reset(upsertStmt.get());
                sqlite3_clear_bindings(upsertStmt.get());
                bindText(upsertStmt.get(), 1, rec.path);
                bindText(upsertStmt.get(), 2, rec.folderRoot);
                bindText(upsertStmt.get(), 3, rec.mediaType);
                bindText(upsertStmt.get(), 4, rec.title);
                bindText(upsertStmt.get(), 5, rec.seriesName);
                sqlite3_bind_int(upsertStmt.get(), 6, rec.season);
                sqlite3_bind_int(upsertStmt.get(), 7, rec.episode);
                bindText(upsertStmt.get(), 8, rec.artist);
                bindText(upsertStmt.get(), 9, rec.album);
                sqlite3_bind_int(upsertStmt.get(), 10, rec.year);
                sqlite3_bind_double(upsertStmt.get(), 11, rec.duration);
                bindText(upsertStmt.get(), 12, rec.resolutionTag);
                bindText(upsertStmt.get(), 13, rec.codecTag);
                sqlite3_bind_int64(upsertStmt.get(), 14, rec.fileSize);
                sqlite3_bind_int64(upsertStmt.get(), 15, rec.modifiedAt);
                sqlite3_bind_int64(upsertStmt.get(), 16, now);
                if (sqlite3_step(upsertStmt.get()) == SQLITE_DONE) {
                    ++outcome.upsertedCount;
                }
            }
        }
    }

    if (!toDelete.isEmpty()) {
        const SqliteStmtPtr delStmt = prepareStmt(
            m_db.get(),
            "DELETE FROM library_items WHERE path = ?1;");
        if (delStmt) {
            for (const QString &stalePath : toDelete) {
                sqlite3_reset(delStmt.get());
                sqlite3_clear_bindings(delStmt.get());
                bindText(delStmt.get(), 1, stalePath);
                if (sqlite3_step(delStmt.get()) == SQLITE_DONE) {
                    ++outcome.prunedCount;
                }
            }
        }
    }

    if (sqlite3_exec(m_db.get(), "COMMIT;", nullptr, nullptr, &errMsg) != SQLITE_OK) {
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
        sqlite3_exec(m_db.get(), "ROLLBACK;", nullptr, nullptr, nullptr);
    }

    return outcome;
}

void LibraryStore::onScanFinished()
{
    const ScanOutcome outcome = m_watcher.result();
    m_scanning = false;
    emit scanningChanged();

    if (outcome.upsertedCount > 0 || outcome.prunedCount > 0) {
        emit libraryChanged();
    }

    if (m_rescanQueued) {
        m_rescanQueued = false;
        rescan();
    }
}

QVariantList LibraryStore::queryItems(
    const QString &category,
    const QString &searchQuery,
    const QString &seriesFilter,
    int seasonFilter) const
{
    QVariantList result;
    if (!m_db) {
        return result;
    }

    const QString cat = category.trimmed().toLower();
    const QString search = searchQuery.trimmed();
    const QString series = seriesFilter.trimmed();

    std::lock_guard lock(m_mutex);

    if (cat == QLatin1String("series") && series.isEmpty()) {
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "SELECT series_name, COUNT(*), COUNT(DISTINCT season), MIN(path), "
            "MAX(duration), MAX(resolution_tag), MAX(codec_tag) "
            "FROM library_items "
            "WHERE media_type = 'episode' "
            "GROUP BY series_name "
            "ORDER BY series_name COLLATE NOCASE ASC;");
        if (!stmt) {
            return result;
        }

        while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
            const QString sName = columnText(stmt.get(), 0);
            if (!search.isEmpty() && !sName.contains(search, Qt::CaseInsensitive)) {
                continue;
            }

            const double dur = sqlite3_column_double(stmt.get(), 4);
            QVariantMap row;
            row.insert(QStringLiteral("isSeriesGroup"), true);
            row.insert(QStringLiteral("mediaType"), QStringLiteral("series"));
            row.insert(QStringLiteral("seriesName"), sName);
            row.insert(QStringLiteral("title"), sName);
            row.insert(QStringLiteral("episodeCount"), sqlite3_column_int(stmt.get(), 1));
            row.insert(QStringLiteral("seasonCount"), sqlite3_column_int(stmt.get(), 2));
            row.insert(QStringLiteral("samplePath"), columnText(stmt.get(), 3));
            row.insert(QStringLiteral("path"), columnText(stmt.get(), 3));
            row.insert(QStringLiteral("duration"), dur);
            row.insert(QStringLiteral("formattedDuration"), formatDurationText(dur));
            row.insert(QStringLiteral("resolutionTag"), columnText(stmt.get(), 5));
            row.insert(QStringLiteral("codecTag"), columnText(stmt.get(), 6));
            row.insert(QStringLiteral("isAudio"), false);
            result.append(row);
        }
        return result;
    }

    const char *sql =
        "SELECT path, media_type, title, series_name, season, episode, artist, album, "
        "year, duration, resolution_tag, codec_tag "
        "FROM library_items "
        "ORDER BY CASE media_type WHEN 'movie' THEN 0 WHEN 'episode' THEN 1 ELSE 2 END, "
        "series_name COLLATE NOCASE ASC, season ASC, episode ASC, title COLLATE NOCASE ASC;";

    if (cat == QLatin1String("movies")) {
        sql =
            "SELECT path, media_type, title, series_name, season, episode, artist, album, "
            "year, duration, resolution_tag, codec_tag "
            "FROM library_items WHERE media_type = 'movie' "
            "ORDER BY title COLLATE NOCASE ASC;";
    } else if (cat == QLatin1String("music")) {
        sql =
            "SELECT path, media_type, title, series_name, season, episode, artist, album, "
            "year, duration, resolution_tag, codec_tag "
            "FROM library_items WHERE media_type = 'music' "
            "ORDER BY artist COLLATE NOCASE ASC, album COLLATE NOCASE ASC, title COLLATE NOCASE ASC;";
    } else if (cat == QLatin1String("series") && !series.isEmpty()) {
        sql = seasonFilter >= 0
            ? "SELECT path, media_type, title, series_name, season, episode, artist, album, "
              "year, duration, resolution_tag, codec_tag "
              "FROM library_items WHERE media_type = 'episode' AND series_name = ?1 AND season = ?2 "
              "ORDER BY season ASC, episode ASC, title COLLATE NOCASE ASC;"
            : "SELECT path, media_type, title, series_name, season, episode, artist, album, "
              "year, duration, resolution_tag, codec_tag "
              "FROM library_items WHERE media_type = 'episode' AND series_name = ?1 "
              "ORDER BY season ASC, episode ASC, title COLLATE NOCASE ASC;";
    }

    const SqliteStmtPtr stmt = prepareStmt(m_db.get(), sql);
    if (!stmt) {
        return result;
    }

    if (cat == QLatin1String("series") && !series.isEmpty()) {
        bindText(stmt.get(), 1, series);
        if (seasonFilter >= 0) {
            sqlite3_bind_int(stmt.get(), 2, seasonFilter);
        }
    }

    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        const QString itemPath = columnText(stmt.get(), 0);
        const QString mediaType = columnText(stmt.get(), 1);
        const QString title = columnText(stmt.get(), 2);
        const QString sName = columnText(stmt.get(), 3);
        const int season = sqlite3_column_int(stmt.get(), 4);
        const int episode = sqlite3_column_int(stmt.get(), 5);
        const QString artist = columnText(stmt.get(), 6);
        const QString album = columnText(stmt.get(), 7);
        const int year = sqlite3_column_int(stmt.get(), 8);
        const double dur = sqlite3_column_double(stmt.get(), 9);
        const QString resTag = columnText(stmt.get(), 10);
        const QString codecTag = columnText(stmt.get(), 11);

        if (!search.isEmpty()) {
            const bool matches = title.contains(search, Qt::CaseInsensitive)
                || sName.contains(search, Qt::CaseInsensitive)
                || artist.contains(search, Qt::CaseInsensitive)
                || album.contains(search, Qt::CaseInsensitive);
            if (!matches) {
                continue;
            }
        }

        QVariantMap row;
        row.insert(QStringLiteral("isSeriesGroup"), false);
        row.insert(QStringLiteral("path"), itemPath);
        row.insert(QStringLiteral("mediaType"), mediaType);
        row.insert(QStringLiteral("title"), title);
        row.insert(QStringLiteral("seriesName"), sName);
        row.insert(QStringLiteral("season"), season);
        row.insert(QStringLiteral("episode"), episode);
        row.insert(QStringLiteral("episodeCode"),
                   mediaType == QLatin1String("episode")
                       ? QStringLiteral("S%1E%2")
                             .arg(season, 2, 10, QLatin1Char('0'))
                             .arg(episode, 2, 10, QLatin1Char('0'))
                       : QString{});
        row.insert(QStringLiteral("artist"), artist);
        row.insert(QStringLiteral("album"), album);
        row.insert(QStringLiteral("year"), year);
        row.insert(QStringLiteral("duration"), dur);
        row.insert(QStringLiteral("formattedDuration"), formatDurationText(dur));
        row.insert(QStringLiteral("resolutionTag"), resTag);
        row.insert(QStringLiteral("codecTag"), codecTag);
        row.insert(QStringLiteral("isAudio"), mediaType == QLatin1String("music"));
        result.append(row);
    }

    return result;
}

QVariantList LibraryStore::seasonsForSeries(const QString &seriesName) const
{
    QVariantList seasons;
    if (!m_db || seriesName.trimmed().isEmpty()) {
        return seasons;
    }

    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(
        m_db.get(),
        "SELECT DISTINCT season FROM library_items "
        "WHERE media_type = 'episode' AND series_name = ?1 "
        "ORDER BY season ASC;");
    if (!stmt) {
        return seasons;
    }

    bindText(stmt.get(), 1, seriesName.trimmed());
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        seasons.append(sqlite3_column_int(stmt.get(), 0));
    }
    return seasons;
}

QVariantMap LibraryStore::countsSummary() const
{
    int allCount = 0;
    int movieCount = 0;
    int episodeCount = 0;
    int seriesCount = 0;
    int musicCount = 0;

    if (m_db) {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "SELECT "
            "COUNT(*), "
            "COALESCE(SUM(CASE WHEN media_type = 'movie' THEN 1 ELSE 0 END), 0), "
            "COALESCE(SUM(CASE WHEN media_type = 'episode' THEN 1 ELSE 0 END), 0), "
            "COUNT(DISTINCT CASE WHEN media_type = 'episode' THEN series_name ELSE NULL END), "
            "COALESCE(SUM(CASE WHEN media_type = 'music' THEN 1 ELSE 0 END), 0) "
            "FROM library_items;");
        if (stmt && sqlite3_step(stmt.get()) == SQLITE_ROW) {
            allCount = sqlite3_column_int(stmt.get(), 0);
            movieCount = sqlite3_column_int(stmt.get(), 1);
            episodeCount = sqlite3_column_int(stmt.get(), 2);
            seriesCount = sqlite3_column_int(stmt.get(), 3);
            musicCount = sqlite3_column_int(stmt.get(), 4);
        }
    }

    return {
        {QStringLiteral("all"), allCount},
        {QStringLiteral("movies"), movieCount},
        {QStringLiteral("episodes"), episodeCount},
        {QStringLiteral("series"), seriesCount},
        {QStringLiteral("music"), musicCount}
    };
}

} // namespace smp
