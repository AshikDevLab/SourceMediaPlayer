#pragma once

#include <QCache>
#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QSize>
#include <QString>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace smp {

/**
 * Non-blocking Qt Quick async image provider for embedded/sidecar album art.
 * Expected image ID format: "cover?path=<percentEncodedLocalPath>"
 */
class AlbumArtProvider : public QQuickAsyncImageProvider {
public:
    AlbumArtProvider();
    ~AlbumArtProvider() override;

    AlbumArtProvider(const AlbumArtProvider &) = delete;
    AlbumArtProvider &operator=(const AlbumArtProvider &) = delete;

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
    bool m_stopping = false;

    std::thread m_workerThread;
};

} // namespace smp
