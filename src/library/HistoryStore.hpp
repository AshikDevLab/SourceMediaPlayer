#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include <memory>
#include <mutex>

struct sqlite3;
struct sqlite3_stmt;

namespace smp {

struct SqliteDbDeleter {
    void operator()(sqlite3 *db) const noexcept;
};
using SqliteDbPtr = std::unique_ptr<sqlite3, SqliteDbDeleter>;

struct SqliteStmtDeleter {
    void operator()(sqlite3_stmt *stmt) const noexcept;
};
using SqliteStmtPtr = std::unique_ptr<sqlite3_stmt, SqliteStmtDeleter>;

/**
 * SQLite-backed persistence for playback resume positions and timestamped bookmarks.
 */
class HistoryStore : public QObject {
    Q_OBJECT

public:
    explicit HistoryStore(const QString &dbPath, QObject *parent = nullptr);
    ~HistoryStore() override = default;

    HistoryStore(const HistoryStore &) = delete;
    HistoryStore &operator=(const HistoryStore &) = delete;

    [[nodiscard]] bool isOpen() const noexcept { return m_db != nullptr; }

    Q_INVOKABLE void saveProgress(
        const QString &mediaPath,
        const QString &title,
        double position,
        double duration);

    [[nodiscard]] Q_INVOKABLE double resumePosition(const QString &mediaPath) const;
    [[nodiscard]] Q_INVOKABLE QVariantList bookmarksFor(const QString &mediaPath) const;
    Q_INVOKABLE bool addBookmark(
        const QString &mediaPath,
        double position,
        const QString &label = QString());
    Q_INVOKABLE bool removeBookmark(int bookmarkId, const QString &mediaPath);
    [[nodiscard]] Q_INVOKABLE QVariantList recentHistory(int limit = 15) const;
    [[nodiscard]] Q_INVOKABLE QString latestPlayableMedia() const;
    Q_INVOKABLE bool removeHistoryEntry(const QString &mediaPath);
    Q_INVOKABLE void clearHistory();

signals:
    void bookmarksChanged(const QString &mediaPath);
    void historyChanged();

private:
    bool initSchema();

    mutable std::mutex m_mutex;
    SqliteDbPtr m_db;
};

} // namespace smp
