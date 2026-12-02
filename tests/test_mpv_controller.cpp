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
};

QTEST_MAIN(TestMpvController)
#include "test_mpv_controller.moc"
