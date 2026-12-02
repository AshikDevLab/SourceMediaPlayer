#include "engine/FilterBuilder.hpp"

#include <QtTest/QtTest>

#include <array>

class TestFilterBuilder : public QObject {
    Q_OBJECT

private slots:
    void audioFilterGraph_flatAndZeroOverhead()
    {
        const auto flat = smp::FilterBuilder::presetGains(QStringLiteral("flat"));
        QCOMPARE(smp::FilterBuilder::buildAudioFilterGraph(flat, false), QString{});

        // Loudness normalization alone emits only dynaudnorm
        QCOMPARE(
            smp::FilterBuilder::buildAudioFilterGraph(flat, true),
            QStringLiteral("lavfi=[dynaudnorm=f=150:g=15]"));
    }

    void audioFilterGraph_eqClampingAndSyntax()
    {
        std::array<double, smp::FilterBuilder::kEqBandCount> gains{};
        gains[0] = 20.0;   // clamps to +12.0
        gains[5] = -18.0;  // clamps to -12.0
        gains[9] = 0.02;   // near-zero skipped

        const QString graph = smp::FilterBuilder::buildAudioFilterGraph(gains, true);
        QCOMPARE(
            graph,
            QStringLiteral(
                "lavfi=[equalizer=f=31:t=q:w=1.4:g=12.0,"
                "equalizer=f=1000:t=q:w=1.4:g=-12.0,"
                "dynaudnorm=f=150:g=15]"));
    }

    void presetsReturnValidCurves()
    {
        const QStringList names = {
            QStringLiteral("flat"),
            QStringLiteral("cinema"),
            QStringLiteral("vocal"),
            QStringLiteral("night"),
            QStringLiteral("bass")
        };

        for (const QString &name : names) {
            const auto curve = smp::FilterBuilder::presetGains(name);
            for (double g : curve) {
                QVERIFY(g >= -12.0 && g <= 12.0);
            }
        }

        QCOMPARE(smp::FilterBuilder::presetGains(QStringLiteral("bass"))[0], 6.0);
    }

    void videoFilterGraph_flips()
    {
        QCOMPARE(smp::FilterBuilder::buildVideoFilterGraph(false, false), QString{});
        QCOMPARE(smp::FilterBuilder::buildVideoFilterGraph(true, false), QStringLiteral("lavfi=[hflip]"));
        QCOMPARE(smp::FilterBuilder::buildVideoFilterGraph(false, true), QStringLiteral("lavfi=[vflip]"));
        QCOMPARE(smp::FilterBuilder::buildVideoFilterGraph(true, true), QStringLiteral("lavfi=[hflip,vflip]"));
    }
};

QTEST_GUILESS_MAIN(TestFilterBuilder)
#include "test_filter_builder.moc"
