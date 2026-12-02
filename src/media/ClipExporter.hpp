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
 * Native C++20 libavformat lossless stream-copy clip trimmer with non-blocking
 * QtConcurrent execution for UI trim workflows.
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
        double endSec);

    [[nodiscard]] static bool exportLosslessClip(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec,
        QString *errorOut = nullptr);

    [[nodiscard]] Q_INVOKABLE QString suggestOutputPathFor(
        const QString &inputPath,
        double startSec,
        double endSec) const;

    Q_INVOKABLE bool startExport(
        const QString &inputPath,
        const QString &outputPath,
        double startSec,
        double endSec);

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
