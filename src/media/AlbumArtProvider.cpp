#include "media/AlbumArtProvider.hpp"

#include "media/MediaInspector.hpp"

#include <QMetaObject>
#include <QUrl>
#include <QUrlQuery>

#include <utility>

namespace smp {

namespace {

constexpr int kAlbumArtCacheCapacity = 24;

struct ArtResponseState {
    std::mutex mutex;
    QQuickImageResponse *response = nullptr;
    bool canceled = false;
    bool finished = false;
    QImage image;
};

void completeArtResponse(const std::shared_ptr<ArtResponseState> &state, QImage image)
{
    std::lock_guard lock(state->mutex);
    if (state->finished || state->response == nullptr) {
        return;
    }

    state->image = state->canceled ? QImage() : std::move(image);
    state->finished = true;
    QMetaObject::invokeMethod(state->response, &QQuickImageResponse::finished, Qt::QueuedConnection);
}

class AlbumArtResponse final : public QQuickImageResponse {
public:
    explicit AlbumArtResponse(std::shared_ptr<ArtResponseState> state)
        : m_state(std::move(state))
    {
        std::lock_guard lock(m_state->mutex);
        m_state->response = this;
    }

    ~AlbumArtResponse() override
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
        completeArtResponse(m_state, {});
    }

private:
    std::shared_ptr<ArtResponseState> m_state;
};

QString parseAlbumArtPath(const QString &id)
{
    const QUrl url(QStringLiteral("art://local/") + id);
    const QUrlQuery query(url);
    return query.queryItemValue(QStringLiteral("path"), QUrl::FullyDecoded);
}

} // namespace

struct AlbumArtProvider::PendingRequest {
    QString filePath;
    QSize maxSize;
    std::shared_ptr<ArtResponseState> state;
};

AlbumArtProvider::AlbumArtProvider()
    : m_cache(kAlbumArtCacheCapacity)
    , m_workerThread(&AlbumArtProvider::workerLoop, this)
{
}

AlbumArtProvider::~AlbumArtProvider()
{
    std::shared_ptr<PendingRequest> leftover;
    {
        std::lock_guard lock(m_queueMutex);
        m_stopping = true;
        leftover = std::exchange(m_pending, nullptr);
    }
    if (leftover && leftover->state) {
        completeArtResponse(leftover->state, {});
    }
    m_queueCv.notify_all();

    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }
}

QQuickImageResponse *AlbumArtProvider::requestImageResponse(
    const QString &id, const QSize &requestedSize)
{
    auto state = std::make_shared<ArtResponseState>();
    auto *response = new AlbumArtResponse(state);

    const QString filePath = parseAlbumArtPath(id);
    if (filePath.isEmpty()) {
        completeArtResponse(state, {});
        return response;
    }

    {
        std::lock_guard cacheLock(m_cacheMutex);
        if (const QImage *cached = m_cache.object(filePath)) {
            completeArtResponse(state, *cached);
            return response;
        }
    }

    const QSize targetSize(
        requestedSize.width() > 0 ? requestedSize.width() : 640,
        requestedSize.height() > 0 ? requestedSize.height() : 640);

    auto req = std::make_shared<PendingRequest>(PendingRequest{
        filePath,
        targetSize,
        state
    });

    std::shared_ptr<PendingRequest> superseded;
    {
        std::lock_guard queueLock(m_queueMutex);
        if (m_stopping) {
            completeArtResponse(state, {});
            return response;
        }
        superseded = std::exchange(m_pending, std::move(req));
    }

    if (superseded && superseded->state) {
        completeArtResponse(superseded->state, {});
    }

    m_queueCv.notify_one();
    return response;
}

void AlbumArtProvider::workerLoop()
{
    while (true) {
        std::shared_ptr<PendingRequest> req;
        {
            std::unique_lock lock(m_queueMutex);
            m_queueCv.wait(lock, [this]() {
                return m_stopping || m_pending != nullptr;
            });

            if (m_stopping) {
                break;
            }
            req = std::exchange(m_pending, nullptr);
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

        QImage cover = MediaInspector::extractAlbumArt(req->filePath, req->maxSize);
        if (!cover.isNull()) {
            std::lock_guard cacheLock(m_cacheMutex);
            m_cache.insert(req->filePath, new QImage(cover));
        }

        completeArtResponse(req->state, std::move(cover));
    }
}

} // namespace smp
