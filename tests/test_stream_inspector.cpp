#include "media/StreamInspector.hpp"

#include <QSignalSpy>
#include <QtTest/QtTest>

class TestStreamInspector : public QObject {
    Q_OBJECT

private slots:
    void urlValidation()
    {
        QVERIFY(smp::StreamInspector::isInspectableUrl(QStringLiteral("https://www.youtube.com/watch?v=dQw4w9WgXcQ")));
        QVERIFY(smp::StreamInspector::isInspectableUrl(QStringLiteral("http://example.com/stream")));
        QVERIFY(!smp::StreamInspector::isInspectableUrl(QStringLiteral("/home/user/video.mkv")));
        QVERIFY(!smp::StreamInspector::isInspectableUrl(QStringLiteral("rtsp://camera.local/live")));
        QVERIFY(!smp::StreamInspector::isInspectableUrl(QString{}));
    }

    void parseYtDlpFormatsAndDeduplication()
    {
        const QByteArray sampleJson =
            "{"
            "  \"title\": \"AisDevLab Cinema Demo\","
            "  \"formats\": ["
            "    {\"format_id\":\"sb0\",\"protocol\":\"mhtml\",\"ext\":\"mhtml\",\"vcodec\":\"none\",\"acodec\":\"none\"},"
            "    {\"format_id\":\"140\",\"ext\":\"m4a\",\"vcodec\":\"none\",\"acodec\":\"mp4a.40.2\",\"abr\":128.0},"
            "    {\"format_id\":\"251\",\"ext\":\"webm\",\"vcodec\":\"none\",\"acodec\":\"opus\",\"abr\":160.0},"
            "    {\"format_id\":\"137\",\"height\":1080,\"fps\":30,\"vcodec\":\"avc1.640028\",\"acodec\":\"none\",\"filesize\":52428800},"
            "    {\"format_id\":\"299\",\"height\":1080,\"fps\":60,\"vcodec\":\"avc1.64002a\",\"acodec\":\"none\",\"filesize\":104857600},"
            "    {\"format_id\":\"313\",\"height\":2160,\"fps\":60,\"vcodec\":\"vp09.00.51\",\"acodec\":\"none\",\"filesize\":419430400},"
            "    {\"format_id\":\"22\",\"height\":720,\"fps\":30,\"vcodec\":\"avc1.64001F\",\"acodec\":\"mp4a.40.2\"}"
            "  ]"
            "}";

        QString title;
        const QVariantList list = smp::StreamInspector::parseYtDlpJson(sampleJson, &title);
        QCOMPARE(title, QStringLiteral("AisDevLab Cinema Demo"));
        // Auto + 2160p + 1080p + 720p + Audio Only = 5 entries
        QCOMPARE(list.size(), 5);

        QCOMPARE(list.at(0).toMap().value(QStringLiteral("format")).toString(),
                 QStringLiteral("bestvideo+bestaudio/best"));
        QVERIFY(list.at(1).toMap().value(QStringLiteral("label")).toString().contains(QStringLiteral("2160p (4K)")));
        QVERIFY(list.at(1).toMap().value(QStringLiteral("detail")).toString().contains(QStringLiteral("VP9")));
        QVERIFY(list.at(2).toMap().value(QStringLiteral("label")).toString().contains(QStringLiteral("1080p HD")));
        QVERIFY(list.at(2).toMap().value(QStringLiteral("detail")).toString().contains(QStringLiteral("60 fps")));
        QCOMPARE(list.at(4).toMap().value(QStringLiteral("format")).toString(),
                 QStringLiteral("bestaudio/best"));
        QVERIFY(list.at(4).toMap().value(QStringLiteral("detail")).toString().contains(QStringLiteral("160 kbps")));

        QVERIFY(smp::StreamInspector::parseYtDlpJson(QByteArray("not json")).isEmpty());
    }

    void managedYtDlpMetadataAndCancel()
    {
        QVERIFY(!smp::StreamInspector::managedYtDlpPath().isEmpty());
        QVERIFY(smp::StreamInspector::ytDlpDownloadUrl().startsWith(QStringLiteral("https://github.com/yt-dlp/yt-dlp/")));

        smp::StreamInspector inspector;
        QSignalSpy readySpy(&inspector, &smp::StreamInspector::readyToPlayUrl);
        QVERIFY(inspector.ensureYtDlpAndPlay(QStringLiteral("/tmp/local_demo.mkv"), QString{}));
        QCOMPARE(readySpy.count(), 1);
        QCOMPARE(readySpy.at(0).at(1).toString(), QStringLiteral("bestvideo+bestaudio/best"));

        inspector.cancel();
        QCOMPARE(inspector.busy(), false);
        QCOMPARE(inspector.updatingYtDlp(), false);
    }
};

QTEST_GUILESS_MAIN(TestStreamInspector)
#include "test_stream_inspector.moc"
