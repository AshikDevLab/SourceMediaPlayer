#pragma once

#include "media/FfmpegTypes.hpp"

#include <QImage>
#include <QSize>
#include <QString>

namespace smp {

/**
 * Single-session FFmpeg video frame extractor for seekbar thumbnail previews.
 * Reuses the demuxer/decoder/scaler context while scrubbing within the same file.
 * Not thread-safe: intended for use from a dedicated worker thread.
 */
class ThumbnailExtractor {
public:
    ThumbnailExtractor() = default;
    ~ThumbnailExtractor() = default;

    ThumbnailExtractor(const ThumbnailExtractor &) = delete;
    ThumbnailExtractor &operator=(const ThumbnailExtractor &) = delete;

    [[nodiscard]] QImage extractFrame(
        const QString &filePath,
        double seconds,
        const QSize &maxSize = QSize(240, 136));

    void reset();

private:
    bool ensureOpen(const QString &filePath);
    bool ensureScaler(int srcW, int srcH, AVPixelFormat srcFmt, int dstW, int dstH);

    QString m_currentPath;
    AVFormatContextPtr m_formatCtx;
    AVCodecContextPtr m_codecCtx;
    int m_videoStreamIndex = -1;

    SwsContextPtr m_swsCtx;
    int m_swsSrcW = 0;
    int m_swsSrcH = 0;
    AVPixelFormat m_swsSrcFmt = AV_PIX_FMT_NONE;
    int m_swsDstW = 0;
    int m_swsDstH = 0;
};

} // namespace smp
