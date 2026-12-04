#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>

class QNetworkReply;
class QProcess;

namespace smp {

/**
 * Asynchronous yt-dlp JSON metadata inspector and managed binary updater.
 * Automatically installs the latest official yt-dlp release on first web URL
 * use so users get zero-config YouTube/web playback without terminal commands.
 */
class StreamInspector : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool ytDlpAvailable READ ytDlpAvailable NOTIFY ytDlpStatusChanged)
    Q_PROPERTY(bool hasManagedYtDlp READ hasManagedYtDlp NOTIFY ytDlpStatusChanged)
    Q_PROPERTY(bool updatingYtDlp READ updatingYtDlp NOTIFY updatingYtDlpChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(QString streamTitle READ streamTitle NOTIFY resultsChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QVariantList qualities READ qualities NOTIFY resultsChanged)

public:
    explicit StreamInspector(QObject *parent = nullptr);
    ~StreamInspector() override;

    StreamInspector(const StreamInspector &) = delete;
    StreamInspector &operator=(const StreamInspector &) = delete;

    [[nodiscard]] bool busy() const noexcept { return m_busy; }
    [[nodiscard]] bool ytDlpAvailable() const;
    [[nodiscard]] bool hasManagedYtDlp() const;
    [[nodiscard]] bool updatingYtDlp() const noexcept { return m_updatingYtDlp; }
    [[nodiscard]] double downloadProgress() const noexcept { return m_downloadProgress; }
    [[nodiscard]] QString streamTitle() const { return m_streamTitle; }
    [[nodiscard]] QString statusMessage() const { return m_statusMessage; }
    [[nodiscard]] QVariantList qualities() const { return m_qualities; }

    [[nodiscard]] static QString managedYtDlpPath();
    [[nodiscard]] static QString ytDlpDownloadUrl();
    [[nodiscard]] static QString resolveYtDlpBinary();
    [[nodiscard]] static bool isInspectableUrl(const QString &url);
    [[nodiscard]] static QVariantList parseYtDlpJson(
        const QByteArray &jsonBytes,
        QString *titleOut = nullptr);

    Q_INVOKABLE bool inspectUrl(const QString &url);
    Q_INVOKABLE bool updateYtDlp();
    Q_INVOKABLE bool ensureYtDlpAndPlay(
        const QString &url,
        const QString &formatExpr = QStringLiteral("bestvideo+bestaudio/best"));
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void clear();

signals:
    void busyChanged();
    void ytDlpStatusChanged();
    void updatingYtDlpChanged();
    void downloadProgressChanged();
    void statusMessageChanged();
    void resultsChanged();
    void ytDlpUpdated(const QString &binaryPath);
    void readyToPlayUrl(const QString &url, const QString &formatExpr);

private:
    void setBusy(bool busy);
    void setUpdatingYtDlp(bool updating);
    void setDownloadProgress(double progress);
    void setStatusMessage(const QString &message);
    void cleanupProcess();
    void cleanupDownload();

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_downloadReply;
    QPointer<QProcess> m_process;
    QTimer m_timeoutTimer;

    bool m_busy = false;
    bool m_updatingYtDlp = false;
    bool m_canceled = false;
    double m_downloadProgress = 0.0;
    QString m_streamTitle;
    QString m_statusMessage;
    QVariantList m_qualities;
    QString m_pendingInspectUrl;
    QString m_pendingPlayUrl;
    QString m_pendingPlayFormat;
};

} // namespace smp
