#include "media/MediaInspector.hpp"

#include "media/FfmpegTypes.hpp"

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <cmath>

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

QString readTag(AVDictionary *dict, const char *key)
{
    if (dict == nullptr || key == nullptr) {
        return {};
    }
    const AVDictionaryEntry *entry = av_dict_get(dict, key, nullptr, 0);
    if (entry == nullptr || entry->value == nullptr) {
        return {};
    }
    return QString::fromUtf8(entry->value).trimmed();
}

QString formatSampleRateKhz(int hz)
{
    if (hz <= 0) {
        return {};
    }
    const double khz = static_cast<double>(hz) / 1000.0;
    if (std::abs(khz - std::round(khz)) < 0.05) {
        return QStringLiteral("%1 kHz").arg(qRound(khz));
    }
    return QStringLiteral("%1 kHz").arg(QString::number(khz, 'f', 1));
}

QString formatChannels(int ch)
{
    if (ch <= 0) {
        return {};
    }
    if (ch == 1) {
        return QStringLiteral("Mono");
    }
    if (ch == 2) {
        return QStringLiteral("Stereo");
    }
    return QStringLiteral("%1ch").arg(ch);
}

QImage scaleCoverIfNeeded(QImage image, const QSize &maxSize)
{
    if (image.isNull() || !maxSize.isValid()) {
        return image;
    }
    if (image.width() > maxSize.width() || image.height() > maxSize.height()) {
        return image.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return image;
}

} // namespace

QString MediaMetadata::audioSpecSummary() const
{
    QStringList parts;
    if (!audioCodec.isEmpty()) {
        parts.append(audioCodec);
    }
    const QString rateStr = formatSampleRateKhz(sampleRate);
    if (!rateStr.isEmpty()) {
        parts.append(rateStr);
    }
    if (bitDepth > 0) {
        parts.append(QStringLiteral("%1-bit").arg(bitDepth));
    }
    const QString chStr = formatChannels(channels);
    if (!chStr.isEmpty()) {
        parts.append(chStr);
    }
    if (bitrateKbps > 0) {
        parts.append(QStringLiteral("%1 kbps").arg(bitrateKbps));
    }
    return parts.join(QStringLiteral(" • "));
}

MediaMetadata MediaInspector::inspect(const QString &filePath)
{
    MediaMetadata meta;
    if (!isLocalReadableFile(filePath)) {
        return meta;
    }

    const QByteArray utf8Path = filePath.toUtf8();
    AVFormatContext *rawFmt = nullptr;
    if (avformat_open_input(&rawFmt, utf8Path.constData(), nullptr, nullptr) < 0 || rawFmt == nullptr) {
        return meta;
    }
    AVFormatContextPtr fmtCtx(rawFmt);

    if (avformat_find_stream_info(fmtCtx.get(), nullptr) < 0) {
        return meta;
    }

    meta.valid = true;
    if (fmtCtx->duration != AV_NOPTS_VALUE && fmtCtx->duration > 0) {
        meta.durationSec = static_cast<double>(fmtCtx->duration) / static_cast<double>(AV_TIME_BASE);
    }

    meta.title = readTag(fmtCtx->metadata, "title");
    meta.artist = readTag(fmtCtx->metadata, "artist");
    if (meta.artist.isEmpty()) {
        meta.artist = readTag(fmtCtx->metadata, "album_artist");
    }
    meta.album = readTag(fmtCtx->metadata, "album");

    for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
        const AVStream *stream = fmtCtx->streams[i];
        if (stream == nullptr || stream->codecpar == nullptr) {
            continue;
        }
        const AVCodecParameters *par = stream->codecpar;
        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0) {
                meta.hasAttachedArt = true;
            } else {
                meta.hasVideo = true;
            }
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO && !meta.hasAudio) {
            meta.hasAudio = true;
            const char *codecName = avcodec_get_name(par->codec_id);
            if (codecName != nullptr) {
                meta.audioCodec = QString::fromLatin1(codecName).toUpper();
            }
            meta.sampleRate = par->sample_rate;
            meta.bitDepth = par->bits_per_raw_sample > 0
                ? par->bits_per_raw_sample
                : par->bits_per_coded_sample;
            meta.channels = par->ch_layout.nb_channels;
            const qint64 bps = par->bit_rate > 0 ? par->bit_rate : fmtCtx->bit_rate;
            if (bps > 0) {
                meta.bitrateKbps = bps / 1000;
            }

            if (meta.title.isEmpty()) {
                meta.title = readTag(stream->metadata, "title");
            }
            if (meta.artist.isEmpty()) {
                meta.artist = readTag(stream->metadata, "artist");
                if (meta.artist.isEmpty()) {
                    meta.artist = readTag(stream->metadata, "album_artist");
                }
            }
            if (meta.album.isEmpty()) {
                meta.album = readTag(stream->metadata, "album");
            }
        }
    }

    if (meta.title.isEmpty()) {
        meta.title = QFileInfo(filePath).completeBaseName();
    }

    return meta;
}

QImage MediaInspector::extractAlbumArt(const QString &filePath, const QSize &maxSize)
{
    if (!isLocalReadableFile(filePath)) {
        return {};
    }

    const QByteArray utf8Path = filePath.toUtf8();
    AVFormatContext *rawFmt = nullptr;
    if (avformat_open_input(&rawFmt, utf8Path.constData(), nullptr, nullptr) >= 0 && rawFmt != nullptr) {
        AVFormatContextPtr fmtCtx(rawFmt);
        if (avformat_find_stream_info(fmtCtx.get(), nullptr) >= 0) {
            for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
                const AVStream *stream = fmtCtx->streams[i];
                if (stream == nullptr) {
                    continue;
                }
                if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0
                    && stream->attached_pic.data != nullptr
                    && stream->attached_pic.size > 0) {
                    QImage img = QImage::fromData(
                        stream->attached_pic.data,
                        stream->attached_pic.size);
                    if (!img.isNull()) {
                        return scaleCoverIfNeeded(std::move(img), maxSize);
                    }
                }
            }
        }
    }

    // Fall back to common folder-level cover art files alongside local tracks.
    static const QStringList kSidecarNames = {
        QStringLiteral("cover.jpg"),
        QStringLiteral("cover.jpeg"),
        QStringLiteral("cover.png"),
        QStringLiteral("cover.webp"),
        QStringLiteral("folder.jpg"),
        QStringLiteral("folder.png"),
        QStringLiteral("front.jpg"),
        QStringLiteral("front.png"),
        QStringLiteral("album.jpg"),
        QStringLiteral("album.png")
    };

    const QDir dir = QFileInfo(filePath).absoluteDir();
    const QStringList entries = dir.entryList(QDir::Files | QDir::Readable);
    for (const QString &candidate : kSidecarNames) {
        for (const QString &entry : entries) {
            if (entry.compare(candidate, Qt::CaseInsensitive) == 0) {
                QImage img(dir.filePath(entry));
                if (!img.isNull()) {
                    return scaleCoverIfNeeded(std::move(img), maxSize);
                }
            }
        }
    }

    return {};
}

} // namespace smp
