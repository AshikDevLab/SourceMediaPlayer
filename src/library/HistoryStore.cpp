#include "library/HistoryStore.hpp"

#include <sqlite3.h>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace smp {

void SqliteDbDeleter::operator()(sqlite3 *db) const noexcept
{
    if (db != nullptr) {
        sqlite3_close_v2(db);
    }
}

void SqliteStmtDeleter::operator()(sqlite3_stmt *stmt) const noexcept
{
    if (stmt != nullptr) {
        sqlite3_finalize(stmt);
    }
}

namespace {

QString formatTimestamp(double seconds)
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

HistoryStore::HistoryStore(const QString &dbPath, QObject *parent)
    : QObject(parent)
{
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

bool HistoryStore::initSchema()
{
    static constexpr const char *kInitSql = R"sql(
        PRAGMA journal_mode=WAL;
        PRAGMA synchronous=NORMAL;
        PRAGMA foreign_keys=ON;

        CREATE TABLE IF NOT EXISTS playback_history (
            media_path TEXT PRIMARY KEY,
            title      TEXT NOT NULL,
            position   REAL NOT NULL,
            duration   REAL NOT NULL,
            updated_at INTEGER NOT NULL
        );

        CREATE TABLE IF NOT EXISTS bookmarks (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            media_path TEXT NOT NULL,
            position   REAL NOT NULL,
            label      TEXT NOT NULL,
            created_at INTEGER NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_bookmarks_media_pos
            ON bookmarks(media_path, position);
    )sql";

    char *errMsg = nullptr;
    const int rc = sqlite3_exec(m_db.get(), kInitSql, nullptr, nullptr, &errMsg);
    if (errMsg != nullptr) {
        sqlite3_free(errMsg);
    }
    return rc == SQLITE_OK;
}

void HistoryStore::saveProgress(
    const QString &mediaPath,
    const QString &title,
    double position,
    double duration)
{
    if (!m_db || mediaPath.isEmpty() || !std::isfinite(position) || !std::isfinite(duration)
        || duration <= 0.0) {
        return;
    }

    double storedPos = std::clamp(position, 0.0, duration);
    if (storedPos < 5.0 || (duration > 30.0 && (storedPos / duration) >= 0.96)) {
        storedPos = 0.0;
    }

    const QString effectiveTitle = title.isEmpty()
        ? QFileInfo(mediaPath).completeBaseName()
        : title;
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    bool ok = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "INSERT INTO playback_history(media_path, title, position, duration, updated_at) "
            "VALUES(?1, ?2, ?3, ?4, ?5) "
            "ON CONFLICT(media_path) DO UPDATE SET "
            "title = excluded.title, "
            "position = excluded.position, "
            "duration = excluded.duration, "
            "updated_at = excluded.updated_at;");
        if (stmt) {
            bindText(stmt.get(), 1, mediaPath);
            bindText(stmt.get(), 2, effectiveTitle);
            sqlite3_bind_double(stmt.get(), 3, storedPos);
            sqlite3_bind_double(stmt.get(), 4, duration);
            sqlite3_bind_int64(stmt.get(), 5, now);
            ok = sqlite3_step(stmt.get()) == SQLITE_DONE;
        }
    }

    if (ok) {
        emit historyChanged();
    }
}

double HistoryStore::resumePosition(const QString &mediaPath) const
{
    if (!m_db || mediaPath.isEmpty()) {
        return 0.0;
    }

    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(
        m_db.get(),
        "SELECT position FROM playback_history WHERE media_path = ?1 LIMIT 1;");
    if (!stmt) {
        return 0.0;
    }

    bindText(stmt.get(), 1, mediaPath);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        const double pos = sqlite3_column_double(stmt.get(), 0);
        return (std::isfinite(pos) && pos >= 5.0) ? pos : 0.0;
    }

    return 0.0;
}

QVariantList HistoryStore::bookmarksFor(const QString &mediaPath) const
{
    QVariantList result;
    if (!m_db || mediaPath.isEmpty()) {
        return result;
    }

    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(
        m_db.get(),
        "SELECT id, position, label FROM bookmarks "
        "WHERE media_path = ?1 ORDER BY position ASC, id ASC;");
    if (!stmt) {
        return result;
    }

    bindText(stmt.get(), 1, mediaPath);
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        const int id = sqlite3_column_int(stmt.get(), 0);
        const double pos = sqlite3_column_double(stmt.get(), 1);
        const QString label = columnText(stmt.get(), 2);

        QVariantMap row;
        row.insert(QStringLiteral("id"), id);
        row.insert(QStringLiteral("position"), pos);
        row.insert(QStringLiteral("formattedPosition"), formatTimestamp(pos));
        row.insert(QStringLiteral("label"), label);
        result.append(row);
    }

    return result;
}

bool HistoryStore::addBookmark(const QString &mediaPath, double position, const QString &label)
{
    if (!m_db || mediaPath.isEmpty() || !std::isfinite(position) || position < 0.0) {
        return false;
    }

    const QString effectiveLabel = label.trimmed().isEmpty()
        ? QStringLiteral("Bookmark %1").arg(formatTimestamp(position))
        : label.trimmed();
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    bool ok = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "INSERT INTO bookmarks(media_path, position, label, created_at) "
            "VALUES(?1, ?2, ?3, ?4);");
        if (stmt) {
            bindText(stmt.get(), 1, mediaPath);
            sqlite3_bind_double(stmt.get(), 2, position);
            bindText(stmt.get(), 3, effectiveLabel);
            sqlite3_bind_int64(stmt.get(), 4, now);
            ok = sqlite3_step(stmt.get()) == SQLITE_DONE;
        }
    }

    if (ok) {
        emit bookmarksChanged(mediaPath);
    }
    return ok;
}

bool HistoryStore::removeBookmark(int bookmarkId, const QString &mediaPath)
{
    if (!m_db || bookmarkId <= 0) {
        return false;
    }

    bool ok = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "DELETE FROM bookmarks WHERE id = ?1;");
        if (stmt) {
            sqlite3_bind_int(stmt.get(), 1, bookmarkId);
            ok = sqlite3_step(stmt.get()) == SQLITE_DONE && sqlite3_changes(m_db.get()) > 0;
        }
    }

    if (ok) {
        emit bookmarksChanged(mediaPath);
    }
    return ok;
}

QVariantList HistoryStore::recentHistory(int limit) const
{
    QVariantList result;
    if (!m_db || limit <= 0) {
        return result;
    }

    std::lock_guard lock(m_mutex);
    const SqliteStmtPtr stmt = prepareStmt(
        m_db.get(),
        "SELECT media_path, title, position, duration, updated_at "
        "FROM playback_history ORDER BY updated_at DESC LIMIT ?1;");
    if (!stmt) {
        return result;
    }

    sqlite3_bind_int(stmt.get(), 1, limit);
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        const double pos = sqlite3_column_double(stmt.get(), 2);
        const double dur = sqlite3_column_double(stmt.get(), 3);
        QVariantMap row;
        row.insert(QStringLiteral("mediaPath"), columnText(stmt.get(), 0));
        row.insert(QStringLiteral("title"), columnText(stmt.get(), 1));
        row.insert(QStringLiteral("position"), pos);
        row.insert(QStringLiteral("duration"), dur);
        row.insert(QStringLiteral("formattedPosition"), formatTimestamp(pos));
        row.insert(QStringLiteral("formattedDuration"), formatTimestamp(dur));
        row.insert(QStringLiteral("updatedAt"), static_cast<qint64>(sqlite3_column_int64(stmt.get(), 4)));
        result.append(row);
    }

    return result;
}

bool HistoryStore::removeHistoryEntry(const QString &mediaPath)
{
    if (!m_db || mediaPath.isEmpty()) {
        return false;
    }

    bool ok = false;
    {
        std::lock_guard lock(m_mutex);
        const SqliteStmtPtr stmt = prepareStmt(
            m_db.get(),
            "DELETE FROM playback_history WHERE media_path = ?1;");
        if (stmt) {
            bindText(stmt.get(), 1, mediaPath);
            ok = sqlite3_step(stmt.get()) == SQLITE_DONE && sqlite3_changes(m_db.get()) > 0;
        }
    }

    if (ok) {
        emit historyChanged();
    }
    return ok;
}

void HistoryStore::clearHistory()
{
    if (!m_db) {
        return;
    }

    {
        std::lock_guard lock(m_mutex);
        char *errMsg = nullptr;
        sqlite3_exec(m_db.get(), "DELETE FROM playback_history;", nullptr, nullptr, &errMsg);
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
    }
    emit historyChanged();
}

} // namespace smp
