#pragma once

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>

class QNetworkReply;

namespace smp {

/**
 * Non-blocking OpenSubtitles REST API v1 client for online subtitle search
 * and local cache download, paired with pure static query/JSON parsers.
 */
class SubtitleSearchService : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit SubtitleSearchService(QObject *parent = nullptr);
    ~SubtitleSearchService() override;

    SubtitleSearchService(const SubtitleSearchService &) = delete;
    SubtitleSearchService &operator=(const SubtitleSearchService &) = delete;

    [[nodiscard]] bool busy() const noexcept { return m_busy; }
    [[nodiscard]] QVariantList results() const { return m_results; }
    [[nodiscard]] QString statusMessage() const { return m_statusMessage; }

    [[nodiscard]] static QString cleanMediaQuery(const QString &titleOrPath);
    [[nodiscard]] static QVariantList parseSearchResponse(const QByteArray &jsonData);
    [[nodiscard]] static QString parseDownloadLink(const QByteArray &jsonData);

    [[nodiscard]] Q_INVOKABLE QString suggestQuery(const QString &titleOrPath) const;
    Q_INVOKABLE void search(const QString &query, const QString &language, const QString &apiKey);
    Q_INVOKABLE void downloadSubtitle(int fileId, const QString &fileName, const QString &apiKey);
    Q_INVOKABLE void clearResults();

signals:
    void busyChanged();
    void resultsChanged();
    void statusMessageChanged();
    void subtitleDownloaded(const QString &localPath);
    void searchError(const QString &message);

private:
    void setBusy(bool busy);
    void setStatusMessage(const QString &message);
    void abortActiveReply();

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    bool m_busy = false;
    QVariantList m_results;
    QString m_statusMessage;
};

} // namespace smp
