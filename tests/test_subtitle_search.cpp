#include "media/SubtitleSearchService.hpp"

#include <QtTest/QtTest>

class TestSubtitleSearch : public QObject {
    Q_OBJECT

private slots:
    void cleanMediaQueryNormalization()
    {
        QCOMPARE(
            smp::SubtitleSearchService::cleanMediaQuery(
                QStringLiteral("/run/media/dw/HDD/Friends.S04E14.1080p.x265.10bit.[Joy].mkv")),
            QStringLiteral("Friends S04E14"));

        QCOMPARE(
            smp::SubtitleSearchService::cleanMediaQuery(
                QStringLiteral("Inception (2010) 2160p UHD BluRay HEVC.mp4")),
            QStringLiteral("Inception"));

        QVERIFY(smp::SubtitleSearchService::cleanMediaQuery(QString{}).isEmpty());
    }

    void parseOpenSubtitlesSearchResponse()
    {
        const QByteArray json =
            "{"
            "  \"data\": ["
            "    {"
            "      \"attributes\": {"
            "        \"language\": \"en\","
            "        \"release\": \"Friends.S04E14.1080p.BluRay\","
            "        \"download_count\": 4821,"
            "        \"ratings\": 9.5,"
            "        \"hearing_impaired\": false,"
            "        \"files\": ["
            "          { \"file_id\": 98765, \"file_name\": \"Friends.S04E14.en.srt\" }"
            "        ]"
            "      }"
            "    },"
            "    {"
            "      \"attributes\": {"
            "        \"language\": \"es\","
            "        \"release\": \"\","
            "        \"download_count\": 120,"
            "        \"ratings\": 0.0,"
            "        \"hearing_impaired\": true,"
            "        \"files\": []"
            "      }"
            "    }"
            "  ]"
            "}";

        const QVariantList results = smp::SubtitleSearchService::parseSearchResponse(json);
        QCOMPARE(results.size(), 1);

        const QVariantMap first = results.first().toMap();
        QCOMPARE(first.value(QStringLiteral("fileId")).toInt(), 98765);
        QCOMPARE(first.value(QStringLiteral("fileName")).toString(), QStringLiteral("Friends.S04E14.en.srt"));
        QCOMPARE(first.value(QStringLiteral("release")).toString(), QStringLiteral("Friends.S04E14.1080p.BluRay"));
        QCOMPARE(first.value(QStringLiteral("language")).toString(), QStringLiteral("EN"));
        QCOMPARE(first.value(QStringLiteral("downloadCount")).toInt(), 4821);
        QCOMPARE(first.value(QStringLiteral("hearingImpaired")).toBool(), false);
    }

    void parseDownloadLinkAndMalformedJson()
    {
        QCOMPARE(
            smp::SubtitleSearchService::parseDownloadLink(
                "{\"link\":\"https://dl.opensubtitles.example/sub.srt\",\"remaining\":19}"),
            QStringLiteral("https://dl.opensubtitles.example/sub.srt"));

        QVERIFY(smp::SubtitleSearchService::parseDownloadLink(QByteArray("not-json")).isEmpty());
        QVERIFY(smp::SubtitleSearchService::parseSearchResponse(QByteArray("{invalid")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSubtitleSearch)
#include "test_subtitle_search.moc"
