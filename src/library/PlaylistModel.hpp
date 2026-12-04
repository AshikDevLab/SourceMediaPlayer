#pragma once

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>

namespace smp {

struct PlaylistItem {
    QString source;
    QString title;
};

/**
 * Virtualized playlist model with async non-blocking sibling folder scanning,
 * natural episode sorting, shuffle, and repeat modes.
 */
class PlaylistModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString currentSource READ currentSource NOTIFY currentIndexChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(RepeatMode repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)

public:
    enum Roles {
        SourceRole = Qt::UserRole + 1,
        TitleRole,
        IsCurrentRole,
        IndexRole
    };

    enum RepeatMode {
        RepeatOff = 0,
        RepeatOne = 1,
        RepeatAll = 2
    };
    Q_ENUM(RepeatMode)

    explicit PlaylistModel(QObject *parent = nullptr);
    ~PlaylistModel() override;

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const noexcept { return static_cast<int>(m_items.size()); }
    [[nodiscard]] int currentIndex() const noexcept { return m_currentIndex; }
    [[nodiscard]] QString currentSource() const;
    [[nodiscard]] bool shuffle() const noexcept { return m_shuffle; }
    [[nodiscard]] RepeatMode repeatMode() const noexcept { return m_repeatMode; }
    [[nodiscard]] bool scanning() const noexcept { return m_scanning; }

    void setShuffle(bool shuffle);
    void setRepeatMode(RepeatMode mode);

    Q_INVOKABLE void openFromPath(const QString &source);
    Q_INVOKABLE void openMultiple(const QStringList &sources);
    Q_INVOKABLE bool loadM3uFile(const QString &filePath);
    Q_INVOKABLE bool saveM3uFile(const QString &filePath) const;
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE bool next(bool fromEof = false);
    Q_INVOKABLE bool previous();
    Q_INVOKABLE void moveItem(int fromIndex, int toIndex);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeatMode();
    [[nodiscard]] Q_INVOKABLE bool isSubtitlePath(const QString &source) const;

    [[nodiscard]] static QList<PlaylistItem> parseM3uContent(
        const QString &content,
        const QString &baseDir = {});

signals:
    void countChanged();
    void currentIndexChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void scanningChanged();
    void playRequested(const QString &source);

private:
    void startDirectoryScan(const QString &dirPath, const QString &activeSource, bool autoPlayFirst);
    void onScanFinished(QFutureWatcher<QStringList> *watcher, std::uint64_t gen);
    void replaceItems(QList<PlaylistItem> items, int newCurrentIndex);
    void setCurrentIndexInternal(int index);

    QList<PlaylistItem> m_items;
    int m_currentIndex = -1;
    bool m_shuffle = false;
    RepeatMode m_repeatMode = RepeatOff;
    bool m_scanning = false;

    std::uint64_t m_scanGeneration = 0;
    QString m_pendingActiveSource;
    bool m_pendingAutoPlayFirst = false;
    QList<QFutureWatcher<QStringList> *> m_watchers;
};

} // namespace smp
