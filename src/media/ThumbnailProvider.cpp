#include "media/ThumbnailProvider.hpp"

#include "media/ThumbnailExtractor.hpp"

#include <QMetaObject>
#include <QUrl>
#include <QUrlQuery>

#include <utility>

namespace smp {

namespace {

constexpr int kThumbnailCacheCapacity = 160;
constexpr std::size_t kMaxCardQueueSize = 64;

struct ResponseState {
    std::mutex mutex;
    QQuickImageResponse *response = nullptr;
    bool canceled = false;
    bool finished = false;
    QImage image;
};

void completeResponse(const std::shared_ptr<ResponseState> &state, QImage image)
{
    std::lock_guard lock(state->mutex);
    if (state->finished || state->response == nullptr) {
        return;
    }

    state->image = state->canceled ? QImage() : std::move(image);
    state->finished = true;
    QMetaObject::invokeMethod(state->response, &QQuickImageResponse::finished, Qt::QueuedConnection);
}

class ThumbnailResponse final : public QQuickImageResponse {
public:
    explicit ThumbnailResponse(std::shared_ptr<ResponseState> state)
        : m_state(std::move(state))
    {
        std::lock_guard lock(m_state->mutex);
        m_state->response = this;
    }

    ~ThumbnailResponse() override
    {
        std::lock_guard lock(m_state->mutex);
        m_state->canceled = true;
        m_state->response = nullptr;
    }

    [[nodiscard]] QQuickTextureFactory *textureFactory() const override
    {
        std::lock_guard lock(m_state->mutex);
        if (m_state->image.isNull()) {
            return nullptr;
        }
        return QQuickTextureFactory::textureFactoryForImage(m_state->image);
    }

    void cancel() override
    {
        completeResponse(m_state, {});
    }

private:
    std::shared_ptr<ResponseState> m_state;
};

struct ParsedRequest {
    QString cacheKey;
    QString filePath;
    double seconds = 0.0;
    bool isCard = false;
    bool valid = false;
};

ParsedRequest parseThumbnailId(const QString &id)
{
    ParsedRequest out;
    QString raw = id;
    if (raw.startsWith(QLatin1String("card/"))) {
        out.isCard = true;
        raw.remove(0, 5);
    }

    const QUrl url(QStringLiteral("thumb://local/") + raw);
    const QUrlQuery query(url);

    QString secStr = url.path();
    if (secStr.startsWith(QLatin1Char('/'))) {
        secStr.remove(0, 1);
    }

    bool ok = false;
    const double seconds = secStr.toDouble(&ok);
    const QString path = query.queryItemValue(QStringLiteral("path"), QUrl::FullyDecoded);
    if (!ok || path.isEmpty()) {
        return out;
    }

    out.seconds = std::max(0.0, seconds);
    out.filePath = path;
    out.cacheKey = out.isCard
        ? (QStringLiteral("card#") + path)
        : (path + QLatin1Char('#') + QString::number(out.seconds, 'f', 1));
    out.valid = true;
    return out;
}

} // namespace

struct ThumbnailProvider::PendingRequest {
    QString cacheKey;
    QString filePath;
    double seconds = 0.0;
    QSize maxSize;
    std::shared_ptr<ResponseState> state;
};

ThumbnailProvider::ThumbnailProvider()
    : m_cache(kThumbnailCacheCapacity)
    , m_workerThread(&ThumbnailProvider::workerLoop, this)
{
}

ThumbnailProvider::~ThumbnailProvider()
{
    std::shared_ptr<PendingRequest> leftover;
    std::deque<std::shared_ptr<PendingRequest>> cardLeftovers;
    {
        std::lock_guard lock(m_queueMutex);
        m_stopping = true;
        leftover = std::exchange(m_pending, nullptr);
        cardLeftovers = std::move(m_cardQueue);
    }
    if (leftover && leftover->state) {
        completeResponse(leftover->state, {});
    }
    for (const auto &item : cardLeftovers) {
        if (item && item->state) {
            completeResponse(item->state, {});
        }
    }
    m_queueCv.notify_all();

    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }
}

QQuickImageResponse *ThumbnailProvider::requestImageResponse(
    const QString &id, const QSize &requestedSize)
{
    auto state = std::make_shared<ResponseState>();
    auto *response = new ThumbnailResponse(state);

    const ParsedRequest parsed = parseThumbnailId(id);
    if (!parsed.valid) {
        completeResponse(state, {});
        return response;
    }

    {
        std::lock_guard cacheLock(m_cacheMutex);
        if (const QImage *cached = m_cache.object(parsed.cacheKey)) {
            completeResponse(state, *cached);
            return response;
        }
    }

    const QSize targetSize(
        requestedSize.width() > 0 ? requestedSize.width() : 240,
        requestedSize.height() > 0 ? requestedSize.height() : 136);

    auto req = std::make_shared<PendingRequest>(PendingRequest{
        parsed.cacheKey,
        parsed.filePath,
        parsed.seconds,
        targetSize,
        state
    });

    std::shared_ptr<PendingRequest> superseded;
    {
        std::lock_guard queueLock(m_queueMutex);
        if (m_stopping) {
            completeResponse(state, {});
            return response;
        }
        if (parsed.isCard) {
            if (m_cardQueue.size() >= kMaxCardQueueSize) {
                superseded = std::move(m_cardQueue.front());
                m_cardQueue.pop_front();
            }
            m_cardQueue.push_back(std::move(req));
        } else {
            superseded = std::exchange(m_pending, std::move(req));
        }
    }

    if (superseded && superseded->state) {
        completeResponse(superseded->state, {});
    }

    m_queueCv.notify_one();
    return response;
}

void ThumbnailProvider::workerLoop()
{
    ThumbnailExtractor extractor;

    while (true) {
        std::shared_ptr<PendingRequest> req;
        {
            std::unique_lock lock(m_queueMutex);
            m_queueCv.wait(lock, [this]() {
                return m_stopping || m_pending != nullptr || !m_cardQueue.empty();
            });

            if (m_stopping) {
                break;
            }
            if (m_pending != nullptr) {
                req = std::exchange(m_pending, nullptr);
            } else if (!m_cardQueue.empty()) {
                req = std::move(m_cardQueue.front());
                m_cardQueue.pop_front();
            }
        }

        if (!req || !req->state) {
            continue;
        }

        {
            std::lock_guard stateLock(req->state->mutex);
            if (req->state->canceled || req->state->finished) {
                continue;
            }
        }

        QImage frame = extractor.extractFrame(req->filePath, req->seconds, req->maxSize);
        if (!frame.isNull()) {
            std::lock_guard cacheLock(m_cacheMutex);
            m_cache.insert(req->cacheKey, new QImage(frame));
        }

        completeResponse(req->state, std::move(frame));
    }
}

} // namespace smp
