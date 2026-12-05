#include "engine/MpvController.hpp"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <clocale>

class TestMpvController : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C");
    }

    void initializationAndDefaults()
    {
        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);
        QCOMPARE(controller.paused(), true);
        QCOMPARE(controller.position(), 0.0);
        QCOMPARE(controller.duration(), 0.0);
        QCOMPARE(controller.volume(), 100.0);
        QCOMPARE(controller.muted(), false);
        QCOMPARE(controller.speed(), 1.0);
        QCOMPARE(controller.hasMedia(), false);
        QCOMPARE(controller.isAudioOnly(), false);
        QVERIFY(controller.artist().isEmpty());
        QVERIFY(controller.album().isEmpty());
        QVERIFY(controller.audioSpecSummary().isEmpty());
        QCOMPARE(controller.replayGainMode(), QStringLiteral("no"));
        QVERIFY(controller.takeScreenshot().isEmpty());
        QVERIFY(controller.queryMediaInfo().isEmpty());
        controller.copyToClipboard(QStringLiteral("SourceMediaPlayer"));
        QCOMPARE(controller.eofReached(), false);
        QCOMPARE(controller.formattedPosition(), QStringLiteral("00:00"));
        QCOMPARE(controller.formattedDuration(), QStringLiteral("00:00"));
    }

    void volumeAndSpeedClamping()
    {
        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);

        controller.setVolume(-10.0);
        QCOMPARE(controller.volume(), 0.0);

        controller.setVolume(150.0);
        QCOMPARE(controller.volume(), 150.0);

        controller.setVolume(250.0);
        QCOMPARE(controller.volume(), 200.0);

        controller.adjustVolume(-25.0);
        QCOMPARE(controller.volume(), 175.0);

        controller.setSpeed(0.1);
        QCOMPARE(controller.speed(), 0.25);

        controller.setSpeed(2.0);
        QCOMPARE(controller.speed(), 2.0);

        controller.setSpeed(10.0);
        QCOMPARE(controller.speed(), 4.0);
    }

    void muteToggle()
    {
        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);

        QCOMPARE(controller.muted(), false);
        controller.toggleMute();
        QCOMPARE(controller.muted(), true);
        controller.toggleMute();
        QCOMPARE(controller.muted(), false);
    }

    void renderReadyQueuesPendingMedia()
    {
        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);

        QCOMPARE(controller.renderReady(), false);
        QVERIFY(controller.pendingMedia().isEmpty());

        const QString samplePath = QStringLiteral("/tmp/nonexistent-demo.mkv");
        controller.openMedia(samplePath);
        QCOMPARE(controller.renderReady(), false);
        QCOMPARE(controller.pendingMedia(), samplePath);

        controller.notifyRenderContextReady();
        QCOMPARE(controller.renderReady(), true);
        QVERIFY(controller.pendingMedia().isEmpty());
    }

    void studioClampingAndResetDefaults()
    {
        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);

        controller.setBrightness(200);
        QCOMPARE(controller.brightness(), 100);
        controller.setBrightness(-250);
        QCOMPARE(controller.brightness(), -100);

        controller.setVideoZoom(5.0);
        QCOMPARE(controller.videoZoom(), 2.0);
        controller.setVideoPanX(2.5);
        QCOMPARE(controller.videoPanX(), 1.0);
        controller.setVideoPanY(-2.5);
        QCOMPARE(controller.videoPanY(), -1.0);
        controller.setDeinterlace(true);
        QCOMPARE(controller.deinterlace(), true);
        controller.setToneMapping(QStringLiteral("HABLE"));
        QCOMPARE(controller.toneMapping(), QStringLiteral("hable"));
        controller.setToneMapping(QStringLiteral("invalid-curve"));
        QCOMPARE(controller.toneMapping(), QStringLiteral("auto"));
        controller.setHwdecMode(QStringLiteral("NO"));
        QCOMPARE(controller.hwdecMode(), QStringLiteral("no"));
        controller.setHwdecMode(QStringLiteral("bad-hwdec"));
        QCOMPARE(controller.hwdecMode(), QStringLiteral("auto-safe"));
        controller.rotateClockwise();
        QCOMPARE(controller.videoRotate(), 90);
        controller.rotateClockwise();
        QCOMPARE(controller.videoRotate(), 180);
        controller.setShaderPreset(QStringLiteral("cinema_sharpen"));
        QCOMPARE(controller.shaderPreset(), QStringLiteral("cinema_sharpen"));

        controller.resetVideoStudio();
        QCOMPARE(controller.brightness(), 0);
        QCOMPARE(controller.videoZoom(), 0.0);
        QCOMPARE(controller.videoPanX(), 0.0);
        QCOMPARE(controller.videoPanY(), 0.0);
        QCOMPARE(controller.deinterlace(), false);
        QCOMPARE(controller.toneMapping(), QStringLiteral("auto"));
        QCOMPARE(controller.hwdecMode(), QStringLiteral("auto-safe"));
        QCOMPARE(controller.videoRotate(), 0);
        QCOMPARE(controller.shaderPreset(), QStringLiteral("none"));

        controller.setEqBand(0, 20.0);
        QCOMPARE(controller.eqBands().at(0).toDouble(), 12.0);
        QCOMPARE(controller.eqPreset(), QStringLiteral("custom"));
        controller.setAudioDelay(-10.0);
        QCOMPARE(controller.audioDelay(), -5.0);
        controller.setReplayGainMode(QStringLiteral("track"));
        QCOMPARE(controller.replayGainMode(), QStringLiteral("track"));
        controller.setReplayGainMode(QStringLiteral("invalid-mode"));
        QCOMPARE(controller.replayGainMode(), QStringLiteral("no"));
        controller.setReplayGainMode(QStringLiteral("ALBUM"));
        QCOMPARE(controller.replayGainMode(), QStringLiteral("album"));
        controller.setAudioChannels(QStringLiteral("5.1"));
        QCOMPARE(controller.audioChannels(), QStringLiteral("5.1"));
        controller.setAudioChannels(QStringLiteral("bad-ch"));
        QCOMPARE(controller.audioChannels(), QStringLiteral("auto"));
        controller.setAudioPassthrough(true);
        QCOMPARE(controller.audioPassthrough(), true);
        QVERIFY(!controller.audioDevices().isEmpty());
        controller.setAudioDevice(QStringLiteral("pulse/custom-sink"));
        QCOMPARE(controller.activeAudioDevice(), QStringLiteral("pulse/custom-sink"));
        controller.setAudioDevice(QString{});
        QCOMPARE(controller.activeAudioDevice(), QStringLiteral("auto"));
        controller.resetAudioStudio();
        QCOMPARE(controller.eqBands().at(0).toDouble(), 0.0);
        QCOMPARE(controller.eqPreset(), QStringLiteral("flat"));
        QCOMPARE(controller.audioDelay(), 0.0);
        QCOMPARE(controller.replayGainMode(), QStringLiteral("no"));
        QCOMPARE(controller.audioChannels(), QStringLiteral("auto"));
        QCOMPARE(controller.audioPassthrough(), false);

        controller.setSubScale(5.0);
        QCOMPARE(controller.subScale(), 2.5);
        controller.setSubPos(150);
        QCOMPARE(controller.subPos(), 100);
        controller.setSubFont(QStringLiteral("sans-serif"));
        QCOMPARE(controller.subFont(), QStringLiteral("sans-serif"));
        controller.setSubColor(QStringLiteral("#fde047"));
        QCOMPARE(controller.subColor(), QStringLiteral("#FDE047"));
        controller.setSubColor(QStringLiteral("not-a-color"));
        QCOMPARE(controller.subColor(), QStringLiteral("#FFFFFF"));
        controller.setSubBorderSize(12.0);
        QCOMPARE(controller.subBorderSize(), 6.0);
        controller.setSubBackOpacity(2.0);
        QCOMPARE(controller.subBackOpacity(), 1.0);
        controller.resetSubtitleStudio();
        QCOMPARE(controller.subScale(), 1.0);
        QCOMPARE(controller.subPos(), 100);
        QVERIFY(controller.subFont().isEmpty());
        QCOMPARE(controller.subColor(), QStringLiteral("#FFFFFF"));
        QCOMPARE(controller.subBorderSize(), 2.5);
        QCOMPARE(controller.subBackOpacity(), 0.0);
    }

    void displayTitleSanitization()
    {
        QCOMPARE(
            smp::MpvController::sanitizeDisplayTitle(
                QStringLiteral("\\\\LIL-ALIENR2\\Encoder Output\\Friends Season 2 (1080p BD x265 10bit Joy)\\Friends S02E16 The One Where Joey Moves Out 1080p BluRay Remux AVC DD 5.1-KST (1080p x265 10bit Joy).mkv"),
                QStringLiteral("/HDD/Friends/s2/Friends S02E16 The One Where Joey Moves Out (1080p x265 10bit Joy).mkv")),
            QStringLiteral("Friends • S02E16 The One Where Joey Moves Out"));

        QCOMPARE(
            smp::MpvController::sanitizeDisplayTitle(
                QStringLiteral("PSArips.com | Dark.S01E03.Past.and.Present.DUAL-AUDIO.GER-ENG.1080p"),
                QStringLiteral("/HDD/Dark/Dark.S01E03.Past.and.Present.1080p.mkv")),
            QStringLiteral("Dark • S01E03 Past and Present"));

        QCOMPARE(
            smp::MpvController::sanitizeDisplayTitle(
                QStringLiteral("Nocturne Op. 9 No. 2"),
                QStringLiteral("/Music/01 Nocturne.flac")),
            QStringLiteral("Nocturne Op. 9 No. 2"));
    }

    void openDiscFolderSetsScheme()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QDir root(tempDir.path());
        QVERIFY(root.mkpath(QStringLiteral("dvd_disc/VIDEO_TS")));
        QVERIFY(root.mkpath(QStringLiteral("bd_disc/BDMV")));

        smp::MpvController controller;
        QVERIFY(controller.rawHandle() != nullptr);
        QCOMPARE(controller.renderReady(), false);

        controller.openDiscFolder(root.filePath(QStringLiteral("dvd_disc")));
        QCOMPARE(controller.pendingMedia(), QStringLiteral("dvd://"));

        controller.openDiscFolder(root.filePath(QStringLiteral("bd_disc")));
        QCOMPARE(controller.pendingMedia(), QStringLiteral("bd://"));

        controller.openDiscFolder(root.filePath(QStringLiteral("bd_disc/BDMV")));
        QCOMPARE(controller.pendingMedia(), QStringLiteral("bd://"));
    }
};

QTEST_MAIN(TestMpvController)
#include "test_mpv_controller.moc"
