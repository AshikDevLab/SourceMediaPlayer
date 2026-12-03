#pragma once

#include <QCache>
#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QSize>
#include <QString>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

namespace smp {

/**
 * Non-blocking Qt Quick async image provider for seekbar hover thumbnails.
 * Uses a single FFmpeg worker thread with request coalescing and an LRU cache.
 *
 * Expected image ID format: "<seconds>?path=<percentEncodedLocalPath>"
 */
class ThumbnailProvider : public QQuickAsyncImageProvider {
public:
    ThumbnailProvider();
    ~ThumbnailProvider() override;

    ThumbnailProvider(const ThumbnailProvider &) = delete;
    ThumbnailProvider &operator=(const ThumbnailProvider &) = delete;

    [[nodiscard]] QQuickImageResponse *requestImageResponse(
        const QString &id, const QSize &requestedSize) override;

private:
    struct PendingRequest;

    void workerLoop();

    std::mutex m_cacheMutex;
    QCache<QString, QImage> m_cache;

    std::mutex m_queueMutex;
    std::condition_variable m_queueCv;
    std::shared_ptr<PendingRequest> m_pending;
    std::deque<std::shared_ptr<PendingRequest>> m_cardQueue;
    bool m_stopping = false;

    std::thread m_workerThread;
};

} // namespace smp
