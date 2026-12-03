#include "library/LibraryParser.hpp"
#include "library/LibraryStore.hpp"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>
#include <QtTest/QtTest>

#include <atomic>

namespace {

void touchDummyFile(const QString &filePath, const QByteArray &content = "dummy")
{
    const QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());
    QFile f(filePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(content);
    }
}

} // namespace

class TestLibraryStore : public QObject {
    Q_OBJECT

private slots:
    void parseTvEpisodesMoviesAndMusic()
    {
        {
            const auto ep = smp::LibraryParser::parseFilePath(
                QStringLiteral("/media/Friends/s4/Friends S04E14 The One with Joey's Dirty Day (1080p x265 10bit Joy).mkv"));
            QCOMPARE(ep.mediaType, QStringLiteral("episode"));
            QCOMPARE(ep.seriesName, QStringLiteral("Friends"));
            QCOMPARE(ep.season, 4);
            QCOMPARE(ep.episode, 14);
            QCOMPARE(ep.title, QStringLiteral("The One with Joey's Dirty Day"));
            QCOMPARE(ep.resolutionTag, QStringLiteral("1080p"));
            QCOMPARE(ep.codecTag, QStringLiteral("HEVC"));
        }

        {
            const auto ep2 = smp::LibraryParser::parseFilePath(
                QStringLiteral("/shows/Breaking.Bad.2x03.Bit.by.a.Dead.Bee.720p.x264.mp4"));
            QCOMPARE(ep2.mediaType, QStringLiteral("episode"));
            QCOMPARE(ep2.seriesName, QStringLiteral("Breaking Bad"));
            QCOMPARE(ep2.season, 2);
            QCOMPARE(ep2.episode, 3);
            QCOMPARE(ep2.title, QStringLiteral("Bit by a Dead Bee"));
            QCOMPARE(ep2.resolutionTag, QStringLiteral("720p"));
            QCOMPARE(ep2.codecTag, QStringLiteral("H.264"));
        }

        {
            const auto ep3 = smp::LibraryParser::parseFilePath(
                QStringLiteral("/shows/Severance/Season 2/E05 Trojan Horse.mkv"));
            QCOMPARE(ep3.mediaType, QStringLiteral("episode"));
            QCOMPARE(ep3.seriesName, QStringLiteral("Severance"));
            QCOMPARE(ep3.season, 2);
            QCOMPARE(ep3.episode, 5);
            QCOMPARE(ep3.title, QStringLiteral("Trojan Horse"));
        }

        {
            const auto mov = smp::LibraryParser::parseFilePath(
                QStringLiteral("/movies/Inception (2010) 2160p UHD HEVC.mkv"));
            QCOMPARE(mov.mediaType, QStringLiteral("movie"));
            QCOMPARE(mov.title, QStringLiteral("Inception"));
            QCOMPARE(mov.year, 2010);
            QCOMPARE(mov.resolutionTag, QStringLiteral("4K"));
            QCOMPARE(mov.codecTag, QStringLiteral("HEVC"));
        }

        {
            const auto song = smp::LibraryParser::parseFilePath(
                QStringLiteral("/music/AisDevLab/Cinema Sessions/01 - Nocturne Test.flac"));
            QCOMPARE(song.mediaType, QStringLiteral("music"));
            QCOMPARE(song.title, QStringLiteral("Nocturne Test"));
            QCOMPARE(song.album, QStringLiteral("Cinema Sessions"));
            QCOMPARE(song.artist, QStringLiteral("AisDevLab"));
        }
    }

    void scanIncrementalGroupAndPrune()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString mediaRoot = tempDir.path() + QStringLiteral("/Media");
        const QString dbPath = tempDir.path() + QStringLiteral("/library.db");

        const QString movieFile = mediaRoot + QStringLiteral("/Movies/Inception (2010) 1080p x265.mkv");
        const QString epS1File = mediaRoot + QStringLiteral("/TV/Friends S01E02 The Sonogram.mkv");
        const QString epS2File = mediaRoot + QStringLiteral("/TV/Friends S02E01 Ross's New Girlfriend.mkv");
        const QString musicFile = mediaRoot + QStringLiteral("/Music/Album/01 Track.flac");

        touchDummyFile(movieFile);
        touchDummyFile(epS1File);
        touchDummyFile(epS2File);
        touchDummyFile(musicFile);

        std::atomic<int> probeCalls{0};
        auto probeFn = [&probeCalls](const QString &path) {
            ++probeCalls;
            smp::LibraryProbeResult res;
            res.valid = true;
            res.durationSec = path.endsWith(QLatin1String(".flac")) ? 215.0 : 1320.0;
            res.codecTag = path.endsWith(QLatin1String(".flac")) ? QStringLiteral("FLAC") : QString{};
            return res;
        };

        smp::LibraryStore store(dbPath, probeFn);
        QVERIFY(store.isOpen());

        QSignalSpy libSpy(&store, &smp::LibraryStore::libraryChanged);
        QVERIFY(store.addFolder(mediaRoot));
        QCOMPARE(store.watchFolders().size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(store.scanning(), false, 4000);
        QVERIFY(libSpy.count() >= 1);
        QCOMPARE(probeCalls.load(), 4);

        const QVariantMap counts = store.countsSummary();
        QCOMPARE(counts.value(QStringLiteral("all")).toInt(), 4);
        QCOMPARE(counts.value(QStringLiteral("movies")).toInt(), 1);
        QCOMPARE(counts.value(QStringLiteral("episodes")).toInt(), 2);
        QCOMPARE(counts.value(QStringLiteral("series")).toInt(), 1);
        QCOMPARE(counts.value(QStringLiteral("music")).toInt(), 1);

        // Warm rescan skips unchanged files (zero redundant probe calls)
        store.rescan();
        QTRY_COMPARE_WITH_TIMEOUT(store.scanning(), false, 4000);
        QCOMPARE(probeCalls.load(), 4);

        // Series grouping & season drill-down
        const QVariantList seriesGroups = store.queryItems(QStringLiteral("series"));
        QCOMPARE(seriesGroups.size(), 1);
        QCOMPARE(seriesGroups.first().toMap().value(QStringLiteral("seriesName")).toString(),
                 QStringLiteral("Friends"));
        QCOMPARE(seriesGroups.first().toMap().value(QStringLiteral("seasonCount")).toInt(), 2);
        QCOMPARE(seriesGroups.first().toMap().value(QStringLiteral("episodeCount")).toInt(), 2);

        const QVariantList seasons = store.seasonsForSeries(QStringLiteral("Friends"));
        QCOMPARE(seasons.size(), 2);
        QCOMPARE(seasons.at(0).toInt(), 1);
        QCOMPARE(seasons.at(1).toInt(), 2);

        const QVariantList s2Eps = store.queryItems(
            QStringLiteral("series"), QString{}, QStringLiteral("Friends"), 2);
        QCOMPARE(s2Eps.size(), 1);
        QCOMPARE(s2Eps.first().toMap().value(QStringLiteral("episodeCode")).toString(),
                 QStringLiteral("S02E01"));

        // Search filter across library
        QCOMPARE(store.queryItems(QStringLiteral("all"), QStringLiteral("Inception")).size(), 1);
        QCOMPARE(store.queryItems(QStringLiteral("music"), QStringLiteral("Track")).size(), 1);

        // Deleting a file on disk prunes it on next rescan
        QVERIFY(QFile::remove(movieFile));
        store.rescan();
        QTRY_COMPARE_WITH_TIMEOUT(store.scanning(), false, 4000);
        QCOMPARE(store.totalCount(), 3);
        QCOMPARE(store.countsSummary().value(QStringLiteral("movies")).toInt(), 0);

        // Removing folder removes all associated library items
        QVERIFY(store.removeFolder(mediaRoot));
        QCOMPARE(store.watchFolders().size(), 0);
        QCOMPARE(store.totalCount(), 0);
    }
};

QTEST_MAIN(TestLibraryStore)
#include "test_library_store.moc"
