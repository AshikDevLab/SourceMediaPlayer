#include "engine/MpvController.hpp"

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
        controller.rotateClockwise();
        QCOMPARE(controller.videoRotate(), 90);
        controller.rotateClockwise();
        QCOMPARE(controller.videoRotate(), 180);
        controller.setShaderPreset(QStringLiteral("cinema_sharpen"));
        QCOMPARE(controller.shaderPreset(), QStringLiteral("cinema_sharpen"));

        controller.resetVideoStudio();
        QCOMPARE(controller.brightness(), 0);
        QCOMPARE(controller.videoZoom(), 0.0);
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
        controller.resetAudioStudio();
        QCOMPARE(controller.eqBands().at(0).toDouble(), 0.0);
        QCOMPARE(controller.eqPreset(), QStringLiteral("flat"));
        QCOMPARE(controller.audioDelay(), 0.0);
        QCOMPARE(controller.replayGainMode(), QStringLiteral("no"));

        controller.setSubScale(5.0);
        QCOMPARE(controller.subScale(), 2.5);
        controller.setSubPos(150);
        QCOMPARE(controller.subPos(), 100);
        controller.resetSubtitleStudio();
        QCOMPARE(controller.subScale(), 1.0);
        QCOMPARE(controller.subPos(), 100);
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
};

QTEST_MAIN(TestMpvController)
#include "test_mpv_controller.moc"
