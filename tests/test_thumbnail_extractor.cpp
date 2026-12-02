#include "media/ThumbnailExtractor.hpp"

#include <QFileInfo>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestThumbnailExtractor : public QObject {
    Q_OBJECT

private slots:
    void invalidAndNetworkPathsReturnNull()
    {
        smp::ThumbnailExtractor extractor;
        QVERIFY(extractor.extractFrame(QString{}, 1.0).isNull());
        QVERIFY(extractor.extractFrame(QStringLiteral("/tmp/definitely-missing-file.mkv"), 1.0).isNull());
        QVERIFY(extractor.extractFrame(QStringLiteral("https://example.com/stream.m3u8"), 1.0).isNull());
    }

    void extractFramesFromSyntheticVideo()
    {
        const QString ffmpegExe = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegExe.isEmpty()) {
            QSKIP("ffmpeg binary not found in PATH");
        }

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString samplePath = tempDir.path() + QStringLiteral("/sample.mp4");

        QProcess proc;
        proc.start(ffmpegExe, {
            QStringLiteral("-y"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("testsrc=size=320x180:rate=10:duration=2"),
            QStringLiteral("-c:v"), QStringLiteral("mpeg4"),
            samplePath
        });
        QVERIFY(proc.waitForFinished(15000));
        QCOMPARE(proc.exitCode(), 0);
        QVERIFY(QFileInfo::exists(samplePath));

        smp::ThumbnailExtractor extractor;
        const QImage frame0 = extractor.extractFrame(samplePath, 0.2, QSize(160, 90));
        QVERIFY(!frame0.isNull());
        QCOMPARE(frame0.width(), 160);
        QCOMPARE(frame0.height(), 90);

        const QImage frame1 = extractor.extractFrame(samplePath, 1.4, QSize(240, 136));
        QVERIFY(!frame1.isNull());
        QVERIFY(frame1.width() > 0 && frame1.width() <= 240);
        QVERIFY(frame1.height() > 0 && frame1.height() <= 136);

        extractor.reset();
    }
};

QTEST_GUILESS_MAIN(TestThumbnailExtractor)
#include "test_thumbnail_extractor.moc"
