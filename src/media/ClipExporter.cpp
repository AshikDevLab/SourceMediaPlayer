#include "media/ClipExporter.hpp"

#include "media/FfmpegTypes.hpp"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace smp {

namespace {

bool isLocalReadableFile(const QString &filePath)
{
    if (filePath.isEmpty()) {
        return false;
    }
    const QUrl url(filePath);
    if (url.isValid() && !url.scheme().isEmpty() && !url.isLocalFile()) {
        return false;
    }
    const QFileInfo info(filePath);
    return info.exists() && info.isFile() && info.isReadable();
}

QString formatClipStamp(double seconds)
{
    const qint64 whole = std::max<qint64>(0, static_cast<qint64>(std::floor(seconds)));
    const qint64 mins = whole / 60;
    const qint64 secs = whole % 60;
    return QStringLiteral("%1-%2")
        .arg(mins, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString ffmpegErrorString(int errCode)
{
    char buf[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(errCode, buf, sizeof(buf));
    return QString::fromUtf8(buf);
}

bool isMp4Family(const QString &extensionLower)
{
    return extensionLower == QLatin1String("mp4")
        || extensionLower == QLatin1String("mov")
        || extensionLower == QLatin1String("m4v");
}

bool setFailure(QString *errorOut, const QString &message)
{
    if (errorOut != nullptr) {
        *errorOut = message;
    }
    return false;
}

} // namespace

ClipExporter::ClipExporter(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<ClipExportResult>::finished, this, &ClipExporter::onExportFinished);
}

ClipExporter::~ClipExporter()
{
    if (m_watcher.isRunning()) {
        m_watcher.waitForFinished();
    }
}

QString ClipExporter::suggestOutputPath(const QString &inputPath, double startSec, double endSec)
{
    QString outDir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (outDir.isEmpty()) {
        outDir = QDir::homePath() + QStringLiteral("/Videos");
    }
    outDir += QStringLiteral("/SourceMediaPlayer");

    const QFileInfo info(inputPath);
    QString baseName = info.completeBaseName();
    baseName.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]+")), QStringLiteral("_"));
    if (baseName.isEmpty()) {
        baseName = QStringLiteral("clip");
    }

    static const QStringList kMuxableExtensions = {
        QStringLiteral("mkv"), QStringLiteral("mp4"), QStringLiteral("mov"),
        QStringLiteral("webm"), QStringLiteral("m4v"), QStringLiteral("ts"),
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("m4a"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav")
    };
    const QString srcExt = info.suffix().toLower();
    const QString ext = kMuxableExtensions.contains(srcExt) ? srcExt : QStringLiteral("mkv");

    const QString fileName = QStringLiteral("%1_clip_%2_to_%3.%4")
                                 .arg(baseName, formatClipStamp(startSec), formatClipStamp(endSec), ext);
    return QDir(outDir).filePath(fileName);
}

QString ClipExporter::suggestOutputPathFor(
    const QString &inputPath,
    double startSec,
    double endSec) const
{
    return suggestOutputPath(inputPath, startSec, endSec);
}

bool ClipExporter::startExport(
    const QString &inputPath,
    const QString &outputPath,
    double startSec,
    double endSec)
{
    if (m_exporting) {
        return false;
    }

    m_exporting = true;
    emit exportingChanged();

    m_watcher.setFuture(QtConcurrent::run([inputPath, outputPath, startSec, endSec]() {
        ClipExportResult result;
        result.outputPath = outputPath;
        result.success = exportLosslessClip(
            inputPath, outputPath, startSec, endSec, &result.errorMessage);
        return result;
    }));

    return true;
}

void ClipExporter::onExportFinished()
{
    const ClipExportResult result = m_watcher.result();
    m_exporting = false;
    emit exportingChanged();

    if (result.success) {
        if (m_lastOutputPath != result.outputPath) {
            m_lastOutputPath = result.outputPath;
            emit lastOutputPathChanged();
        }
        emit exportFinished(result.outputPath);
    } else {
        emit exportFailed(result.errorMessage.isEmpty()
                              ? QStringLiteral("Lossless clip export failed.")
                              : result.errorMessage);
    }
}

bool ClipExporter::exportLosslessClip(
    const QString &inputPath,
    const QString &outputPath,
    double startSec,
    double endSec,
    QString *errorOut)
{
    if (!isLocalReadableFile(inputPath)) {
        return setFailure(errorOut, QStringLiteral("Source file is missing or not a local file."));
    }

    const QString cleanedOut = outputPath.trimmed();
    if (cleanedOut.isEmpty()) {
        return setFailure(errorOut, QStringLiteral("Output file path is empty."));
    }

    const QFileInfo inInfo(inputPath);
    const QFileInfo outInfo(cleanedOut);
    if (inInfo.absoluteFilePath() == outInfo.absoluteFilePath()
        || (!inInfo.canonicalFilePath().isEmpty()
            && inInfo.canonicalFilePath() == outInfo.canonicalFilePath())) {
        return setFailure(errorOut, QStringLiteral("Output path must differ from the source file."));
    }

    if (!std::isfinite(startSec) || !std::isfinite(endSec) || startSec < 0.0 || endSec <= startSec + 0.05) {
        return setFailure(errorOut, QStringLiteral("End time must be greater than start time."));
    }

    if (!outInfo.dir().exists() && !QDir().mkpath(outInfo.dir().absolutePath())) {
        return setFailure(errorOut, QStringLiteral("Unable to create output directory."));
    }

    const QByteArray inUtf8 = inputPath.toUtf8();
    AVFormatContext *rawIn = nullptr;
    const int openInRes = avformat_open_input(&rawIn, inUtf8.constData(), nullptr, nullptr);
    if (openInRes < 0 || rawIn == nullptr) {
        return setFailure(errorOut, QStringLiteral("Failed to open source: %1").arg(ffmpegErrorString(openInRes)));
    }
    AVFormatContextPtr inCtx(rawIn);

    const int infoRes = avformat_find_stream_info(inCtx.get(), nullptr);
    if (infoRes < 0) {
        return setFailure(errorOut, QStringLiteral("Failed to probe streams: %1").arg(ffmpegErrorString(infoRes)));
    }

    const QByteArray outUtf8 = cleanedOut.toUtf8();
    AVFormatContext *rawOut = nullptr;
    const int allocOutRes = avformat_alloc_output_context2(&rawOut, nullptr, nullptr, outUtf8.constData());
    if (allocOutRes < 0 || rawOut == nullptr) {
        return setFailure(
            errorOut,
            QStringLiteral("Unsupported output container: %1").arg(ffmpegErrorString(allocOutRes)));
    }
    AVOutputFormatContextPtr outCtx(rawOut);

    const QString outExt = outInfo.suffix().toLower();
    std::vector<int> streamMap(inCtx->nb_streams, -1);
    bool hasVideoStream = false;

    for (unsigned int i = 0; i < inCtx->nb_streams; ++i) {
        const AVStream *inStream = inCtx->streams[i];
        if (inStream == nullptr || inStream->codecpar == nullptr) {
            continue;
        }

        const AVMediaType type = inStream->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO) {
            if ((inStream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0) {
                continue;
            }
            hasVideoStream = true;
        } else if (type == AVMEDIA_TYPE_SUBTITLE) {
            if (isMp4Family(outExt) && inStream->codecpar->codec_id != AV_CODEC_ID_MOV_TEXT) {
                continue;
            }
            if (outExt == QLatin1String("webm")) {
                continue;
            }
        } else if (type != AVMEDIA_TYPE_AUDIO) {
            continue;
        }

        AVStream *outStream = avformat_new_stream(outCtx.get(), nullptr);
        if (outStream == nullptr) {
            return setFailure(errorOut, QStringLiteral("Failed to allocate output stream."));
        }
        if (avcodec_parameters_copy(outStream->codecpar, inStream->codecpar) < 0) {
            return setFailure(errorOut, QStringLiteral("Failed to copy codec parameters."));
        }
        outStream->codecpar->codec_tag = 0;
        outStream->time_base = inStream->time_base;
        streamMap[i] = static_cast<int>(outCtx->nb_streams - 1);
    }

    if (outCtx->nb_streams == 0) {
        return setFailure(errorOut, QStringLiteral("No compatible media streams to export."));
    }

    if ((outCtx->oformat->flags & AVFMT_NOFILE) == 0) {
        const int ioRes = avio_open(&outCtx->pb, outUtf8.constData(), AVIO_FLAG_WRITE);
        if (ioRes < 0) {
            return setFailure(
                errorOut,
                QStringLiteral("Unable to open output file: %1").arg(ffmpegErrorString(ioRes)));
        }
    }

    const int hdrRes = avformat_write_header(outCtx.get(), nullptr);
    if (hdrRes < 0) {
        outCtx.reset();
        QFile::remove(cleanedOut);
        return setFailure(
            errorOut,
            QStringLiteral("Failed to write container header: %1").arg(ffmpegErrorString(hdrRes)));
    }

    const auto startUs = static_cast<std::int64_t>(startSec * static_cast<double>(AV_TIME_BASE));
    const auto endUs = static_cast<std::int64_t>(endSec * static_cast<double>(AV_TIME_BASE));

    if (startSec > 0.0) {
        av_seek_frame(inCtx.get(), -1, startUs, AVSEEK_FLAG_BACKWARD);
    }

    AVPacketPtr pkt(av_packet_alloc());
    if (!pkt) {
        outCtx.reset();
        QFile::remove(cleanedOut);
        return setFailure(errorOut, QStringLiteral("Failed to allocate AVPacket."));
    }

    bool started = !hasVideoStream && startSec <= 0.0;
    std::int64_t originUs = started ? 0 : -1;
    std::vector<std::int64_t> lastDts(outCtx->nb_streams, AV_NOPTS_VALUE);
    std::size_t writtenPackets = 0;

    while (av_read_frame(inCtx.get(), pkt.get()) >= 0) {
        const int inIdx = pkt->stream_index;
        if (inIdx < 0 || static_cast<unsigned int>(inIdx) >= inCtx->nb_streams || streamMap[inIdx] < 0) {
            av_packet_unref(pkt.get());
            continue;
        }

        const int outIdx = streamMap[inIdx];
        const AVStream *inStream = inCtx->streams[inIdx];
        AVStream *outStream = outCtx->streams[outIdx];

        const std::int64_t rawTs = pkt->dts != AV_NOPTS_VALUE ? pkt->dts : pkt->pts;
        if (rawTs == AV_NOPTS_VALUE) {
            av_packet_unref(pkt.get());
            continue;
        }

        const std::int64_t pktUs = av_rescale_q(rawTs, inStream->time_base, AV_TIME_BASE_Q);

        if (!started) {
            if (hasVideoStream) {
                const bool isVideoKey = inStream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO
                    && (pkt->flags & AV_PKT_FLAG_KEY) != 0;
                if (isVideoKey && pktUs <= endUs) {
                    started = true;
                    originUs = pktUs;
                }
            } else if (pktUs >= startUs && pktUs <= endUs) {
                started = true;
                originUs = pktUs;
            }

            if (!started) {
                av_packet_unref(pkt.get());
                continue;
            }
        }

        if (pktUs < originUs) {
            av_packet_unref(pkt.get());
            continue;
        }

        if (pktUs > endUs) {
            const bool isPrimaryVideo = hasVideoStream
                && inStream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO;
            av_packet_unref(pkt.get());
            if (isPrimaryVideo || !hasVideoStream) {
                break;
            }
            continue;
        }

        const std::int64_t originInStreamTb = av_rescale_q(originUs, AV_TIME_BASE_Q, inStream->time_base);
        const auto rounding = static_cast<AVRounding>(AV_ROUND_NEAR_INF | AV_ROUND_PASS_MINMAX);

        if (pkt->dts != AV_NOPTS_VALUE) {
            const std::int64_t rebasedDts = std::max<std::int64_t>(0, pkt->dts - originInStreamTb);
            pkt->dts = av_rescale_q_rnd(rebasedDts, inStream->time_base, outStream->time_base, rounding);
        }
        if (pkt->pts != AV_NOPTS_VALUE) {
            const std::int64_t rebasedPts = std::max<std::int64_t>(0, pkt->pts - originInStreamTb);
            pkt->pts = av_rescale_q_rnd(rebasedPts, inStream->time_base, outStream->time_base, rounding);
        }

        if (pkt->dts == AV_NOPTS_VALUE && pkt->pts != AV_NOPTS_VALUE) {
            pkt->dts = pkt->pts;
        }

        if (pkt->dts != AV_NOPTS_VALUE) {
            if (lastDts[outIdx] != AV_NOPTS_VALUE && pkt->dts <= lastDts[outIdx]) {
                pkt->dts = lastDts[outIdx] + 1;
            }
            if (pkt->pts == AV_NOPTS_VALUE || pkt->pts < pkt->dts) {
                pkt->pts = pkt->dts;
            }
            lastDts[outIdx] = pkt->dts;
        }

        if (pkt->duration > 0) {
            pkt->duration = av_rescale_q(pkt->duration, inStream->time_base, outStream->time_base);
        }

        pkt->pos = -1;
        pkt->stream_index = outIdx;

        const int writeRes = av_interleaved_write_frame(outCtx.get(), pkt.get());
        if (writeRes < 0) {
            av_packet_unref(pkt.get());
            outCtx.reset();
            QFile::remove(cleanedOut);
            return setFailure(
                errorOut,
                QStringLiteral("Failed while writing packet: %1").arg(ffmpegErrorString(writeRes)));
        }
        ++writtenPackets;
    }

    if (writtenPackets == 0) {
        outCtx.reset();
        QFile::remove(cleanedOut);
        return setFailure(errorOut, QStringLiteral("No media packets found in the selected time range."));
    }

    const int trailerRes = av_write_trailer(outCtx.get());
    if (trailerRes < 0) {
        outCtx.reset();
        QFile::remove(cleanedOut);
        return setFailure(
            errorOut,
            QStringLiteral("Failed to finalize clip container: %1").arg(ffmpegErrorString(trailerRes)));
    }

    return true;
}

} // namespace smp
