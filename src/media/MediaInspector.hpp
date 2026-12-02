#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QtGlobal>

namespace smp {

struct MediaMetadata {
    bool valid = false;
    bool hasVideo = false;
    bool hasAudio = false;
    bool hasAttachedArt = false;
    double durationSec = 0.0;
    QString title;
    QString artist;
    QString album;
    QString audioCodec;
    int sampleRate = 0;
    int bitDepth = 0;
    int channels = 0;
    qint64 bitrateKbps = 0;

    [[nodiscard]] QString audioSpecSummary() const;
};

/**
 * Stateless FFmpeg libavformat inspector for audio metadata, stream topology,
 * and embedded or folder-sidecar album cover art. Safe to run on worker threads.
 */
class MediaInspector {
public:
    [[nodiscard]] static MediaMetadata inspect(const QString &filePath);
    [[nodiscard]] static QImage extractAlbumArt(
        const QString &filePath,
        const QSize &maxSize = QSize(640, 640));
};

} // namespace smp
