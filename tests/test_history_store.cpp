#include "library/HistoryStore.hpp"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <QtTest/QtTest>

class TestHistoryStore : public QObject {
    Q_OBJECT

private slots:
    void progressUpsertAndResumeThresholds()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.path() + QStringLiteral("/nested/history.db");

        {
            smp::HistoryStore store(dbPath);
            QVERIFY(store.isOpen());

            const QString movie = QStringLiteral("/media/Episode 01.mkv");

            // Below 5s threshold resets resume position to 0
            store.saveProgress(movie, QStringLiteral("Episode 01"), 3.5, 1300.0);
            QCOMPARE(store.resumePosition(movie), 0.0);

            // Normal mid-episode position persists
            store.saveProgress(movie, QStringLiteral("Episode 01"), 420.5, 1300.0);
            QCOMPARE(store.resumePosition(movie), 420.5);

            // Above 96% completion resets resume position to 0
            store.saveProgress(movie, QStringLiteral("Episode 01"), 1260.0, 1300.0);
            QCOMPARE(store.resumePosition(movie), 0.0);

            // Re-save active progress to verify persistence across reopen
            store.saveProgress(movie, QStringLiteral("Episode 01"), 615.25, 1300.0);
        }

        // Reopen database from disk
        smp::HistoryStore reopened(dbPath);
        QVERIFY(reopened.isOpen());
        QCOMPARE(reopened.resumePosition(QStringLiteral("/media/Episode 01.mkv")), 615.25);

        const QVariantList recent = reopened.recentHistory(10);
        QCOMPARE(recent.size(), 1);
        QCOMPARE(recent.first().toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Episode 01"));
        QCOMPARE(recent.first().toMap().value(QStringLiteral("formattedPosition")).toString(),
                 QStringLiteral("10:15"));
        QCOMPARE(recent.first().toMap().value(QStringLiteral("formattedDuration")).toString(),
                 QStringLiteral("21:40"));

        QSignalSpy histSpy(&reopened, &smp::HistoryStore::historyChanged);
        reopened.saveProgress(QStringLiteral("/media/Episode 02.mkv"), QStringLiteral("Episode 02"), 90.0, 1200.0);
        QCOMPARE(histSpy.count(), 1);
        QCOMPARE(reopened.recentHistory(10).size(), 2);

        QVERIFY(reopened.removeHistoryEntry(QStringLiteral("/media/Episode 01.mkv")));
        QCOMPARE(histSpy.count(), 2);
        QCOMPARE(reopened.recentHistory(10).size(), 1);

        reopened.clearHistory();
        QCOMPARE(histSpy.count(), 3);
        QCOMPARE(reopened.recentHistory(10).size(), 0);

        // Verify spammy MKV metadata & UNC encoder paths sanitize cleanly via LibraryParser
        reopened.saveProgress(
            QStringLiteral("/shows/Dark/S01E03 Past and Present (1080p x265).mkv"),
            QStringLiteral("PSArips.com | Dark.S01E03.Past.and.Present.DUAL-AUDIO.GER-ENG"),
            300.0,
            2700.0);
        reopened.saveProgress(
            QStringLiteral("/shows/Friends/s2/Friends S02E01 The One.mkv"),
            QStringLiteral("\\\\LIL-ALIENR2\\Encoder Output\\Friends Season 2 (1080p BD x265)"),
            120.0,
            1350.0);
        const QVariantList sanitized = reopened.recentHistory(10);
        QCOMPARE(sanitized.size(), 2);
        QCOMPARE(sanitized.at(0).toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Friends • S02E01 The One"));
        QCOMPARE(sanitized.at(1).toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Dark • S01E03 Past and Present"));
    }

    void bookmarksCrudAndOrdering()
    {
        smp::HistoryStore store(QStringLiteral(":memory:"));
        QVERIFY(store.isOpen());

        QSignalSpy spy(&store, &smp::HistoryStore::bookmarksChanged);
        const QString media = QStringLiteral("/media/Movie.mp4");

        QVERIFY(store.addBookmark(media, 185.0, QStringLiteral("Opening Scene")));
        QVERIFY(store.addBookmark(media, 42.0));
        QCOMPARE(spy.count(), 2);

        const QVariantList list = store.bookmarksFor(media);
        QCOMPARE(list.size(), 2);

        // Ordered ascending by position
        const QVariantMap first = list.at(0).toMap();
        const QVariantMap second = list.at(1).toMap();
        QCOMPARE(first.value(QStringLiteral("position")).toDouble(), 42.0);
        QCOMPARE(first.value(QStringLiteral("formattedPosition")).toString(), QStringLiteral("00:42"));
        QCOMPARE(first.value(QStringLiteral("label")).toString(), QStringLiteral("Bookmark 00:42"));
        QCOMPARE(second.value(QStringLiteral("position")).toDouble(), 185.0);
        QCOMPARE(second.value(QStringLiteral("label")).toString(), QStringLiteral("Opening Scene"));

        const int idToRemove = first.value(QStringLiteral("id")).toInt();
        QVERIFY(store.removeBookmark(idToRemove, media));
        QCOMPARE(spy.count(), 3);
        QCOMPARE(store.bookmarksFor(media).size(), 1);
    }

    void latestPlayableMediaSkipsMissingFiles()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString existingFile = tempDir.path() + QStringLiteral("/existing.mp4");
        {
            QFile f(existingFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("data");
        }

        smp::HistoryStore store(QStringLiteral(":memory:"));
        QVERIFY(store.isOpen());
        QVERIFY(store.latestPlayableMedia().isEmpty());

        store.saveProgress(existingFile, QStringLiteral("Existing"), 30.0, 600.0);
        QThread::sleep(1);
        store.saveProgress(
            tempDir.path() + QStringLiteral("/deleted.mkv"),
            QStringLiteral("Deleted"),
            45.0,
            600.0);

        // Most recent deleted entry should be skipped cleanly in favor of the existing file
        QCOMPARE(store.latestPlayableMedia(), existingFile);

        QThread::sleep(1);
        const QString streamUrl = QStringLiteral("https://example.com/vod.mp4");
        store.saveProgress(streamUrl, QStringLiteral("Web VOD"), 20.0, 600.0);
        QCOMPARE(store.latestPlayableMedia(), streamUrl);

        store.clearHistory();
        QVERIFY(store.latestPlayableMedia().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestHistoryStore)
#include "test_history_store.moc"
