#include "library/MediaScanner.hpp"
#include "library/PlaylistModel.hpp"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

QString createEmptyFile(const QString &dirPath, const QString &fileName)
{
    const QString fullPath = dirPath + QLatin1Char('/') + fileName;
    QFile file(fullPath);
    if (file.open(QIODevice::WriteOnly)) {
        file.close();
    }
    return fullPath;
}

} // namespace

class TestPlaylistModel : public QObject {
    Q_OBJECT

private slots:
    void mediaScanner_classificationAndNaturalSort()
    {
        QVERIFY(smp::MediaScanner::isMediaFile(QStringLiteral("/movies/film.mkv")));
        QVERIFY(smp::MediaScanner::isMediaFile(QStringLiteral("/music/track.FLAC")));
        QVERIFY(!smp::MediaScanner::isMediaFile(QStringLiteral("/subs/sub.srt")));

        QVERIFY(smp::MediaScanner::isSubtitleFile(QStringLiteral("/subs/sub.srt")));
        QVERIFY(smp::MediaScanner::isSubtitleFile(QStringLiteral("/subs/anime.ASS")));
        QVERIFY(!smp::MediaScanner::isSubtitleFile(QStringLiteral("/movies/film.mkv")));

        QVERIFY(smp::MediaScanner::isNetworkUrl(QStringLiteral("https://example.com/live.m3u8")));
        QVERIFY(!smp::MediaScanner::isNetworkUrl(QStringLiteral("/tmp/video.mp4")));

        QCOMPARE(smp::MediaScanner::displayTitleForSource(QStringLiteral("/dir/Friends.S04E14.mkv")),
                 QStringLiteral("Friends.S04E14"));
        QCOMPARE(smp::MediaScanner::displayTitleForSource(QStringLiteral("https://example.com/stream")),
                 QStringLiteral("https://example.com/stream"));

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        createEmptyFile(tempDir.path(), QStringLiteral("Show S04E10.mkv"));
        createEmptyFile(tempDir.path(), QStringLiteral("Show S04E2.mkv"));
        createEmptyFile(tempDir.path(), QStringLiteral("Show S04E01.mkv"));
        createEmptyFile(tempDir.path(), QStringLiteral("notes.txt"));
        createEmptyFile(tempDir.path(), QStringLiteral("Show S04E01.srt"));

        const QStringList scanned = smp::MediaScanner::scanDirectory(tempDir.path());
        QCOMPARE(scanned.size(), 3);
        QVERIFY(scanned.at(0).endsWith(QStringLiteral("Show S04E01.mkv")));
        QVERIFY(scanned.at(1).endsWith(QStringLiteral("Show S04E2.mkv")));
        QVERIFY(scanned.at(2).endsWith(QStringLiteral("Show S04E10.mkv")));
    }

    void playlist_navigationRepeatAndRemoval()
    {
        smp::PlaylistModel model;
        QSignalSpy playSpy(&model, &smp::PlaylistModel::playRequested);

        model.openMultiple({
            QStringLiteral("/tmp/a.mp4"),
            QStringLiteral("/tmp/b.mkv"),
            QStringLiteral("/tmp/c.flac")
        });

        QCOMPARE(model.count(), 3);
        QCOMPARE(model.currentIndex(), 0);
        QCOMPARE(playSpy.count(), 1);
        QCOMPARE(playSpy.last().first().toString(), QStringLiteral("/tmp/a.mp4"));

        QVERIFY(model.next(false));
        QCOMPARE(model.currentIndex(), 1);
        QVERIFY(model.next(false));
        QCOMPARE(model.currentIndex(), 2);

        // RepeatOff stops at end
        QCOMPARE(model.repeatMode(), smp::PlaylistModel::RepeatOff);
        QVERIFY(!model.next(false));
        QCOMPARE(model.currentIndex(), 2);

        // RepeatAll wraps around
        model.setRepeatMode(smp::PlaylistModel::RepeatAll);
        QVERIFY(model.next(false));
        QCOMPARE(model.currentIndex(), 0);
        QVERIFY(model.previous());
        QCOMPARE(model.currentIndex(), 2);

        // RepeatOne replays active index on EOF
        model.setRepeatMode(smp::PlaylistModel::RepeatOne);
        const int callsBefore = playSpy.count();
        QVERIFY(model.next(true));
        QCOMPARE(playSpy.count(), callsBefore + 1);
        QCOMPARE(model.currentIndex(), 2);

        // Remove middle item keeps current index synced
        model.removeAt(0);
        QCOMPARE(model.count(), 2);
        QCOMPARE(model.currentIndex(), 1);

        model.clear();
        QCOMPARE(model.count(), 0);
        QCOMPARE(model.currentIndex(), -1);
    }

    void playlist_asyncSiblingFolderScan()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString ep1 = createEmptyFile(tempDir.path(), QStringLiteral("Ep 1.mkv"));
        const QString ep2 = createEmptyFile(tempDir.path(), QStringLiteral("Ep 2.mkv"));
        const QString ep10 = createEmptyFile(tempDir.path(), QStringLiteral("Ep 10.mkv"));
        Q_UNUSED(ep1);
        Q_UNUSED(ep10);

        smp::PlaylistModel model;
        QSignalSpy playSpy(&model, &smp::PlaylistModel::playRequested);

        model.openFromPath(ep2);

        // Immediate playback before background scan finishes
        QCOMPARE(playSpy.count(), 1);
        QCOMPARE(playSpy.first().first().toString(), ep2);

        // Wait for background QtConcurrent scan to populate sibling episodes
        QTRY_COMPARE_WITH_TIMEOUT(model.count(), 3, 3000);
        QCOMPARE(model.scanning(), false);
        QCOMPARE(model.currentIndex(), 1);
        QCOMPARE(model.currentSource(), ep2);
        // Should NOT restart playback after background folder scan resolves
        QCOMPARE(playSpy.count(), 1);
    }
};

QTEST_MAIN(TestPlaylistModel)
#include "test_playlist_model.moc"
