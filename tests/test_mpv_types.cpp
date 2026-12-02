#include "engine/MpvTypes.hpp"

#include <QtTest/QtTest>

#include <limits>
#include <utility>

class TestMpvTypes : public QObject {
    Q_OBJECT

private slots:
    void formatTime_edgeCases()
    {
        QCOMPARE(smp::formatTime(-10.0), QStringLiteral("00:00"));
        QCOMPARE(smp::formatTime(-0.1), QStringLiteral("00:00"));
        QCOMPARE(smp::formatTime(std::numeric_limits<double>::quiet_NaN()), QStringLiteral("00:00"));
        QCOMPARE(smp::formatTime(std::numeric_limits<double>::infinity()), QStringLiteral("00:00"));
        QCOMPARE(smp::formatTime(-std::numeric_limits<double>::infinity()), QStringLiteral("00:00"));
        QCOMPARE(smp::formatTime(0.0), QStringLiteral("00:00"));
    }

    void formatTime_minutesAndHours()
    {
        QCOMPARE(smp::formatTime(9.8), QStringLiteral("00:09"));
        QCOMPARE(smp::formatTime(59.9), QStringLiteral("00:59"));
        QCOMPARE(smp::formatTime(60.0), QStringLiteral("01:00"));
        QCOMPARE(smp::formatTime(3599.0), QStringLiteral("59:59"));
        QCOMPARE(smp::formatTime(3600.0), QStringLiteral("01:00:00"));
        QCOMPARE(smp::formatTime(3661.4), QStringLiteral("01:01:01"));
        QCOMPARE(smp::formatTime(360000.0), QStringLiteral("100:00:00"));
    }

    void raiiPtr_nullAndMoveSemantics()
    {
        smp::MpvHandlePtr emptyHandle;
        QCOMPARE(emptyHandle.get(), nullptr);

        smp::MpvHandlePtr movedHandle = std::move(emptyHandle);
        QCOMPARE(movedHandle.get(), nullptr);

        smp::MpvRenderContextPtr emptyRender;
        QCOMPARE(emptyRender.get(), nullptr);

        smp::MpvRenderContextPtr movedRender = std::move(emptyRender);
        QCOMPARE(movedRender.get(), nullptr);
    }
};

QTEST_GUILESS_MAIN(TestMpvTypes)
#include "test_mpv_types.moc"
