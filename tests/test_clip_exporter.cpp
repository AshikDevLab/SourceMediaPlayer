#include "media/ClipExporter.hpp"
#include "media/MediaInspector.hpp"

#include <QFileInfo>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestClipExporter : public QObject {
    Q_OBJECT

private slots:
    void inspectInvalidPaths()
    {
        QCOMPARE(smp::MediaInspector::inspect(QString{}).valid, false);
        QCOMPARE(smp::MediaInspector::inspect(QStringLiteral("/tmp/definitely-missing-audio.flac")).valid, false);
        QCOMPARE(smp::MediaInspector::inspect(QStringLiteral("https://example.com/track.mp3")).valid, false);

        QVERIFY(smp::MediaInspector::extractAlbumArt(QString{}).isNull());
        QVERIFY(smp::MediaInspector::extractAlbumArt(QStringLiteral("https://example.com/cover.mp3")).isNull());
    }

    void inspectFlacWithEmbeddedCoverArt()
    {
        const QString ffmpegExe = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegExe.isEmpty()) {
            QSKIP("ffmpeg binary not found in PATH");
        }

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString coverPath = tempDir.path() + QStringLiteral("/cover.png");
        QImage coverImg(120, 120, QImage::Format_RGB32);
        coverImg.fill(QColor(0x3B, 0x82, 0xF6));
        QVERIFY(coverImg.save(coverPath, "PNG"));

        const QString flacPath = tempDir.path() + QStringLiteral("/audiophile_track.flac");
        QProcess proc;
        proc.start(ffmpegExe, {
            QStringLiteral("-y"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("sine=frequency=440:sample_rate=48000:duration=2"),
            QStringLiteral("-i"), coverPath,
            QStringLiteral("-map"), QStringLiteral("0:a"),
            QStringLiteral("-map"), QStringLiteral("1:v"),
            QStringLiteral("-c:a"), QStringLiteral("flac"),
            QStringLiteral("-c:v"), QStringLiteral("png"),
            QStringLiteral("-disposition:v"), QStringLiteral("attached_pic"),
            QStringLiteral("-metadata"), QStringLiteral("title=Nocturne Test"),
            QStringLiteral("-metadata"), QStringLiteral("artist=AisDevLab"),
            QStringLiteral("-metadata"), QStringLiteral("album=Cinema Sessions"),
            flacPath
        });
        QVERIFY(proc.waitForFinished(15000));
        if (proc.exitCode() != 0) {
            QSKIP("ffmpeg flac+attached_pic encoding unavailable in environment");
        }

        const smp::MediaMetadata meta = smp::MediaInspector::inspect(flacPath);
        QVERIFY(meta.valid);
        QVERIFY(meta.hasAudio);
        QVERIFY(!meta.hasVideo);
        QVERIFY(meta.hasAttachedArt);
        QCOMPARE(meta.title, QStringLiteral("Nocturne Test"));
        QCOMPARE(meta.artist, QStringLiteral("AisDevLab"));
        QCOMPARE(meta.album, QStringLiteral("Cinema Sessions"));
        QVERIFY(meta.audioSpecSummary().contains(QStringLiteral("FLAC")));

        const QImage extracted = smp::MediaInspector::extractAlbumArt(flacPath, QSize(96, 96));
        QVERIFY(!extracted.isNull());
        QCOMPARE(extracted.width(), 96);
        QCOMPARE(extracted.height(), 96);
    }

    void exportLosslessClipValidAndInvalid()
    {
        const QString ffmpegExe = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegExe.isEmpty()) {
            QSKIP("ffmpeg binary not found in PATH");
        }

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString inputPath = tempDir.path() + QStringLiteral("/source.mp4");
        const QString outputPath = tempDir.path() + QStringLiteral("/trimmed_clip.mp4");

        QProcess proc;
        proc.start(ffmpegExe, {
            QStringLiteral("-y"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("testsrc=size=320x180:rate=24:duration=4"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("sine=frequency=523:sample_rate=44100:duration=4"),
            QStringLiteral("-c:v"), QStringLiteral("mpeg4"),
            QStringLiteral("-g"), QStringLiteral("12"),
            QStringLiteral("-c:a"), QStringLiteral("aac"),
            inputPath
        });
        QVERIFY(proc.waitForFinished(15000));
        QCOMPARE(proc.exitCode(), 0);
        QVERIFY(QFileInfo::exists(inputPath));

        QString err;
        QVERIFY(!smp::ClipExporter::exportLosslessClip(inputPath, outputPath, 2.0, 2.0, &err));
        QVERIFY(!QFileInfo::exists(outputPath));
        QVERIFY(!smp::ClipExporter::exportLosslessClip(
            QStringLiteral("https://example.com/video.mp4"), outputPath, 0.0, 1.0, &err));
        QVERIFY(!smp::ClipExporter::exportLosslessClip(inputPath, inputPath, 0.5, 2.0, &err));

        err.clear();
        const bool ok = smp::ClipExporter::exportLosslessClip(inputPath, outputPath, 1.0, 3.0, &err);
        QVERIFY2(ok, qPrintable(err));
        QVERIFY(QFileInfo::exists(outputPath));
        QVERIFY(QFileInfo(outputPath).size() > 0);

        const smp::MediaMetadata outMeta = smp::MediaInspector::inspect(outputPath);
        QVERIFY(outMeta.valid);
        QVERIFY(outMeta.hasVideo);
        QVERIFY(outMeta.hasAudio);
        QVERIFY(outMeta.durationSec >= 1.0 && outMeta.durationSec <= 3.8);
    }

    void suggestOutputPathAndCreatorModes()
    {
        QVERIFY(smp::ClipExporter::suggestOutputPath(
                    QStringLiteral("/movies/clip.mkv"), 10.0, 25.0, QStringLiteral("lossless"))
                    .endsWith(QStringLiteral(".mkv")));
        QVERIFY(smp::ClipExporter::suggestOutputPath(
                    QStringLiteral("/movies/clip.mkv"), 10.0, 25.0, QStringLiteral("gif"))
                    .endsWith(QStringLiteral(".gif")));
        QVERIFY(smp::ClipExporter::suggestOutputPath(
                    QStringLiteral("/movies/clip.mkv"), 10.0, 25.0, QStringLiteral("webp"))
                    .endsWith(QStringLiteral(".webp")));
        QVERIFY(smp::ClipExporter::suggestOutputPath(
                    QStringLiteral("/movies/clip.mkv"), 10.0, 25.0, QStringLiteral("mp3"))
                    .endsWith(QStringLiteral(".mp3")));
        QVERIFY(smp::ClipExporter::suggestOutputPath(
                    QStringLiteral("/movies/clip.mkv"), 10.0, 25.0, QStringLiteral("flac"))
                    .endsWith(QStringLiteral(".flac")));

        const QString ffmpegExe = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegExe.isEmpty()) {
            QSKIP("ffmpeg binary not found in PATH");
        }

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString inputPath = tempDir.path() + QStringLiteral("/source.mp4");

        QProcess proc;
        proc.start(ffmpegExe, {
            QStringLiteral("-y"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("testsrc=size=320x180:rate=24:duration=2"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("sine=frequency=440:sample_rate=44100:duration=2"),
            QStringLiteral("-c:v"), QStringLiteral("mpeg4"),
            QStringLiteral("-c:a"), QStringLiteral("aac"),
            inputPath
        });
        QVERIFY(proc.waitForFinished(15000));
        QCOMPARE(proc.exitCode(), 0);

        QString err;
        const QString gifOut = tempDir.path() + QStringLiteral("/out.gif");
        QVERIFY2(
            smp::ClipExporter::exportCreatorClip(
                inputPath, gifOut, 0.2, 1.4, QStringLiteral("gif"), 320, 12, &err),
            qPrintable(err));
        QVERIFY(QFileInfo::exists(gifOut));
        QVERIFY(QFileInfo(gifOut).size() > 0);

        err.clear();
        const QString flacOut = tempDir.path() + QStringLiteral("/out.flac");
        QVERIFY2(
            smp::ClipExporter::exportCreatorClip(
                inputPath, flacOut, 0.2, 1.4, QStringLiteral("flac"), 640, 15, &err),
            qPrintable(err));
        const smp::MediaMetadata flacMeta = smp::MediaInspector::inspect(flacOut);
        QVERIFY(flacMeta.valid);
        QVERIFY(flacMeta.hasAudio);
        QVERIFY(!flacMeta.hasVideo);
    }
};

QTEST_GUILESS_MAIN(TestClipExporter)
#include "test_clip_exporter.moc"
