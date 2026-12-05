#include "media/ThumbnailExtractor.hpp"

#include <QByteArray>
#include <QFileInfo>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace smp {

namespace {

constexpr int kMaxPacketsPerSeek = 300;

bool isLocalReadableFile(const QString &filePath)
{
    if (filePath.isEmpty()) {
        return false;
    }
    const QUrl url(filePath);
    if (url.isValid() && url.scheme().size() > 1 && !url.isLocalFile()) {
        return false;
    }
    const QFileInfo info(filePath);
    return info.exists() && info.isFile() && info.isReadable();
}

QSize fitAspectEven(int srcW, int srcH, const QSize &maxSize)
{
    if (srcW <= 0 || srcH <= 0) {
        return {240, 136};
    }

    const int boundW = std::max(32, maxSize.width() > 0 ? maxSize.width() : 240);
    const int boundH = std::max(32, maxSize.height() > 0 ? maxSize.height() : 136);

    const double scale = std::min(
        static_cast<double>(boundW) / static_cast<double>(srcW),
        static_cast<double>(boundH) / static_cast<double>(srcH));

    int dstW = std::max(2, static_cast<int>(std::round(srcW * scale)));
    int dstH = std::max(2, static_cast<int>(std::round(srcH * scale)));

    // Keep even dimensions for clean YUV/RGB scaling alignment.
    dstW &= ~1;
    dstH &= ~1;
    return {std::max(2, dstW), std::max(2, dstH)};
}

} // namespace

void ThumbnailExtractor::reset()
{
    m_swsCtx.reset();
    m_swsSrcW = 0;
    m_swsSrcH = 0;
    m_swsSrcFmt = AV_PIX_FMT_NONE;
    m_swsDstW = 0;
    m_swsDstH = 0;

    m_codecCtx.reset();
    m_formatCtx.reset();
    m_videoStreamIndex = -1;
    m_currentPath.clear();
}

bool ThumbnailExtractor::ensureOpen(const QString &filePath)
{
    if (m_currentPath == filePath && m_formatCtx && m_codecCtx && m_videoStreamIndex >= 0) {
        return true;
    }

    reset();

    if (!isLocalReadableFile(filePath)) {
        return false;
    }

    const QByteArray utf8Path = filePath.toUtf8();
    AVFormatContext *rawFmt = nullptr;
    if (avformat_open_input(&rawFmt, utf8Path.constData(), nullptr, nullptr) < 0 || rawFmt == nullptr) {
        return false;
    }
    m_formatCtx.reset(rawFmt);

    if (avformat_find_stream_info(m_formatCtx.get(), nullptr) < 0) {
        reset();
        return false;
    }

    const AVCodec *decoder = nullptr;
    const int streamIdx = av_find_best_stream(
        m_formatCtx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (streamIdx < 0 || decoder == nullptr) {
        reset();
        return false;
    }

    m_codecCtx.reset(avcodec_alloc_context3(decoder));
    if (!m_codecCtx) {
        reset();
        return false;
    }

    if (avcodec_parameters_to_context(
            m_codecCtx.get(), m_formatCtx->streams[streamIdx]->codecpar) < 0) {
        reset();
        return false;
    }

    m_codecCtx->thread_count = 2;
    if (avcodec_open2(m_codecCtx.get(), decoder, nullptr) < 0) {
        reset();
        return false;
    }

    m_videoStreamIndex = streamIdx;
    m_currentPath = filePath;
    return true;
}

bool ThumbnailExtractor::ensureScaler(
    int srcW, int srcH, AVPixelFormat srcFmt, int dstW, int dstH)
{
    if (m_swsCtx
        && m_swsSrcW == srcW
        && m_swsSrcH == srcH
        && m_swsSrcFmt == srcFmt
        && m_swsDstW == dstW
        && m_swsDstH == dstH) {
        return true;
    }

    SwsContext *rawSws = sws_getContext(
        srcW, srcH, srcFmt,
        dstW, dstH, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (rawSws == nullptr) {
        return false;
    }

    m_swsCtx.reset(rawSws);
    m_swsSrcW = srcW;
    m_swsSrcH = srcH;
    m_swsSrcFmt = srcFmt;
    m_swsDstW = dstW;
    m_swsDstH = dstH;
    return true;
}

QImage ThumbnailExtractor::extractFrame(
    const QString &filePath, double seconds, const QSize &maxSize)
{
    if (!ensureOpen(filePath)) {
        return {};
    }

    const double clampedSec = (std::isfinite(seconds) && seconds > 0.0) ? seconds : 0.0;
    const AVStream *stream = m_formatCtx->streams[m_videoStreamIndex];

    const auto us = static_cast<std::int64_t>(clampedSec * static_cast<double>(AV_TIME_BASE));
    std::int64_t targetTs = av_rescale_q(us, AV_TIME_BASE_Q, stream->time_base);
    if (stream->start_time != AV_NOPTS_VALUE) {
        targetTs += stream->start_time;
    }

    if (av_seek_frame(m_formatCtx.get(), m_videoStreamIndex, targetTs, AVSEEK_FLAG_BACKWARD) < 0) {
        av_seek_frame(m_formatCtx.get(), m_videoStreamIndex, 0, AVSEEK_FLAG_BACKWARD);
    }
    avcodec_flush_buffers(m_codecCtx.get());

    AVPacketPtr pkt(av_packet_alloc());
    AVFramePtr frame(av_frame_alloc());
    if (!pkt || !frame) {
        return {};
    }

    bool decoded = false;
    int packetsRead = 0;

    while (packetsRead < kMaxPacketsPerSeek && av_read_frame(m_formatCtx.get(), pkt.get()) >= 0) {
        if (pkt->stream_index != m_videoStreamIndex) {
            av_packet_unref(pkt.get());
            continue;
        }

        ++packetsRead;
        const int sendRes = avcodec_send_packet(m_codecCtx.get(), pkt.get());
        av_packet_unref(pkt.get());
        if (sendRes < 0 && sendRes != AVERROR(EAGAIN)) {
            continue;
        }

        const int recvRes = avcodec_receive_frame(m_codecCtx.get(), frame.get());
        if (recvRes == 0) {
            decoded = true;
            break;
        }
        if (recvRes != AVERROR(EAGAIN)) {
            break;
        }
    }

    if (!decoded) {
        // Flush buffered decoder frames near EOF.
        avcodec_send_packet(m_codecCtx.get(), nullptr);
        if (avcodec_receive_frame(m_codecCtx.get(), frame.get()) == 0) {
            decoded = true;
        }
    }

    if (!decoded || frame->width <= 0 || frame->height <= 0) {
        return {};
    }

    const QSize targetSize = fitAspectEven(frame->width, frame->height, maxSize);
    const auto srcFmt = static_cast<AVPixelFormat>(frame->format);
    if (!ensureScaler(frame->width, frame->height, srcFmt, targetSize.width(), targetSize.height())) {
        return {};
    }

    QImage image(targetSize.width(), targetSize.height(), QImage::Format_RGBA8888);
    if (image.isNull()) {
        return {};
    }

    std::uint8_t *dstData[4] = {image.bits(), nullptr, nullptr, nullptr};
    int dstLinesize[4] = {static_cast<int>(image.bytesPerLine()), 0, 0, 0};

    sws_scale(
        m_swsCtx.get(),
        frame->data,
        frame->linesize,
        0,
        frame->height,
        dstData,
        dstLinesize);

    return image;
}

} // namespace smp
