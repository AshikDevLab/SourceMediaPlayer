#pragma once

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/frame.h>
#include <libavutil/imgutils.h>
#include <libavutil/mathematics.h>
#include <libswscale/swscale.h>
}

#include <memory>

namespace smp {

/// RAII deleter for AVFormatContext opened via avformat_open_input.
struct AVFormatContextDeleter {
    void operator()(AVFormatContext *ctx) const noexcept
    {
        if (ctx != nullptr) {
            avformat_close_input(&ctx);
        }
    }
};
using AVFormatContextPtr = std::unique_ptr<AVFormatContext, AVFormatContextDeleter>;

/// RAII deleter for AVFormatContext allocated via avformat_alloc_output_context2.
struct AVOutputFormatContextDeleter {
    void operator()(AVFormatContext *ctx) const noexcept
    {
        if (ctx != nullptr) {
            if (ctx->oformat != nullptr && (ctx->oformat->flags & AVFMT_NOFILE) == 0 && ctx->pb != nullptr) {
                avio_closep(&ctx->pb);
            }
            avformat_free_context(ctx);
        }
    }
};
using AVOutputFormatContextPtr = std::unique_ptr<AVFormatContext, AVOutputFormatContextDeleter>;

/// RAII deleter for AVCodecContext allocated via avcodec_alloc_context3.
struct AVCodecContextDeleter {
    void operator()(AVCodecContext *ctx) const noexcept
    {
        if (ctx != nullptr) {
            avcodec_free_context(&ctx);
        }
    }
};
using AVCodecContextPtr = std::unique_ptr<AVCodecContext, AVCodecContextDeleter>;

/// RAII deleter for AVFrame allocated via av_frame_alloc.
struct AVFrameDeleter {
    void operator()(AVFrame *frame) const noexcept
    {
        if (frame != nullptr) {
            av_frame_free(&frame);
        }
    }
};
using AVFramePtr = std::unique_ptr<AVFrame, AVFrameDeleter>;

/// RAII deleter for AVPacket allocated via av_packet_alloc.
struct AVPacketDeleter {
    void operator()(AVPacket *pkt) const noexcept
    {
        if (pkt != nullptr) {
            av_packet_free(&pkt);
        }
    }
};
using AVPacketPtr = std::unique_ptr<AVPacket, AVPacketDeleter>;

/// RAII deleter for SwsContext created via sws_getContext.
struct SwsContextDeleter {
    void operator()(SwsContext *ctx) const noexcept
    {
        if (ctx != nullptr) {
            sws_freeContext(ctx);
        }
    }
};
using SwsContextPtr = std::unique_ptr<SwsContext, SwsContextDeleter>;

} // namespace smp
