#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>

namespace smp {

struct ClipExportResult {
    bool success = false;
    QString outputPath;
    QString errorMessage;
};

/**
 * Native C++20 libavformat lossless clip trimmer and FFmpeg Creator Studio
 * (Animated GIF/WebP, MP3/FLAC audio extraction) with non-blocking QtConcurrent execution.
 */
class ClipExporter : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool exporting READ exporting NOTIFY exportingChanged)
    Q_PROPERTY(QString lastOutputPath READ lastOutputPath NOTIFY lastOutputPathChanged)

public:
    explicit ClipExporter(QObject *parent = nullptr);
    ~ClipExporter() override;

    ClipExporter(const ClipExporter &) = delete;
    ClipExporter &operator=(const ClipExporter &) = delete;

    [[nodiscard]] bool exporting() const noexcept { return m_exporting; }
    [[nodiscard]] QString lastOutputPath() const { return m_lastOutputPath; }

    [[nodiscard]] static QString suggestOutputPath(
        const QString &inputPath,
        double startSec,
        double endSec,
        const QString &mode = QStringLiteral("lossless"));

    [[nodiscard]] static bool exportLosslessClip(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec,
        QString *errorOut = nullptr);

    [[nodiscard]] static bool exportCreatorClip(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec,
        const QString &mode,
        int maxWidth = 640,
        int fps = 15,
        QString *errorOut = nullptr);

    [[nodiscard]] Q_INVOKABLE QString suggestOutputPathFor(
        const QString &inputPath,
        double startSec,
        double endSec,
        const QString &mode = QStringLiteral("lossless")) const;

    Q_INVOKABLE bool startExport(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec);

    Q_INVOKABLE bool startExportEx(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec,
        const QString &mode,
        int maxWidth = 640,
        int fps = 15);

signals:
    void exportingChanged();
    void lastOutputPathChanged();
    void exportFinished(const QString &outputPath);
    void exportFailed(const QString &error);

private:
    void onExportFinished();

    bool m_exporting = false;
    QString m_lastOutputPath;
    QFutureWatcher<ClipExportResult> m_watcher;
};

} // namespace smp
