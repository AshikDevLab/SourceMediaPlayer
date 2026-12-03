#pragma once

#include "library/HistoryStore.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <mutex>

namespace smp {

struct LibraryProbeResult {
    double durationSec = 0.0;
    QString title;
    QString artist;
    QString album;
    QString codecTag;
    bool valid = false;
};

using LibraryProbeFn = std::function<LibraryProbeResult(const QString &filePath)>;

/**
 * SQLite-backed local media library store with non-blocking incremental folder
 * scanning, TV series/season grouping, and FFmpeg metadata enrichment via DI.
 */
class LibraryStore : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY libraryChanged)
    Q_PROPERTY(QStringList watchFolders READ watchFolders NOTIFY foldersChanged)

public:
    explicit LibraryStore(
        const QString &dbPath,
        LibraryProbeFn probeFn = {},
        QObject *parent = nullptr);
    ~LibraryStore() override;

    LibraryStore(const LibraryStore &) = delete;
    LibraryStore &operator=(const LibraryStore &) = delete;

    [[nodiscard]] bool isOpen() const noexcept { return m_db != nullptr; }
    [[nodiscard]] bool scanning() const noexcept { return m_scanning; }
    [[nodiscard]] int totalCount() const;
    [[nodiscard]] QStringList watchFolders() const;

    Q_INVOKABLE bool addFolder(const QString &folderUrlOrPath);
    Q_INVOKABLE bool removeFolder(const QString &folderPath);
    Q_INVOKABLE void rescan();

    [[nodiscard]] Q_INVOKABLE QVariantList queryItems(
        const QString &category = QStringLiteral("all"),
        const QString &searchQuery = {},
        const QString &seriesFilter = {},
        int seasonFilter = -1) const;

    [[nodiscard]] Q_INVOKABLE QVariantList seasonsForSeries(const QString &seriesName) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap countsSummary() const;

signals:
    void scanningChanged();
    void foldersChanged();
    void libraryChanged();

private:
    struct ScanOutcome {
        int upsertedCount = 0;
        int prunedCount = 0;
    };

    bool initSchema();
    ScanOutcome performIncrementalScan(const QStringList &folders) const;
    void onScanFinished();

    mutable std::mutex m_mutex;
    SqliteDbPtr m_db;
    LibraryProbeFn m_probeFn;
    QFutureWatcher<ScanOutcome> m_watcher;
    bool m_scanning = false;
    bool m_rescanQueued = false;
};

} // namespace smp
