#include "library/PlaylistModel.hpp"

#include "library/MediaScanner.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QTextStream>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

namespace smp {

PlaylistModel::PlaylistModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

PlaylistModel::~PlaylistModel()
{
    ++m_scanGeneration;
    for (auto *watcher : std::as_const(m_watchers)) {
        if (watcher != nullptr && watcher->isRunning()) {
            watcher->waitForFinished();
        }
    }
}

int PlaylistModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const PlaylistItem &item = m_items.at(index.row());
    switch (role) {
    case SourceRole:
        return item.source;
    case TitleRole:
    case Qt::DisplayRole:
        return item.title;
    case IsCurrentRole:
        return index.row() == m_currentIndex;
    case IndexRole:
        return index.row();
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const
{
    return {
        {SourceRole, "source"},
        {TitleRole, "title"},
        {IsCurrentRole, "isCurrent"},
        {IndexRole, "itemIndex"}
    };
}

QString PlaylistModel::currentSource() const
{
    if (m_currentIndex < 0 || m_currentIndex >= m_items.size()) {
        return {};
    }
    return m_items.at(m_currentIndex).source;
}

void PlaylistModel::setShuffle(bool shuffle)
{
    if (m_shuffle == shuffle) {
        return;
    }
    m_shuffle = shuffle;
    emit shuffleChanged();
}

void PlaylistModel::setRepeatMode(RepeatMode mode)
{
    if (m_repeatMode == mode) {
        return;
    }
    m_repeatMode = mode;
    emit repeatModeChanged();
}

void PlaylistModel::openFromPath(const QString &source)
{
    const QString normalized = MediaScanner::normalizeSource(source);
    if (normalized.isEmpty()) {
        return;
    }

    ++m_scanGeneration;

    if (MediaScanner::isNetworkUrl(normalized)) {
        replaceItems({{normalized, MediaScanner::displayTitleForSource(normalized)}}, 0);
        emit playRequested(normalized);
        return;
    }

    const QFileInfo info(normalized);
    if (info.isDir()) {
        startDirectoryScan(info.absoluteFilePath(), {}, true);
        return;
    }

    const QString ext = info.suffix().toLower();
    if (ext == QLatin1String("m3u") || ext == QLatin1String("m3u8")) {
        (void)loadM3uFile(info.exists() ? QDir::cleanPath(info.absoluteFilePath()) : normalized);
        return;
    }

    const QString absPath = info.exists() ? QDir::cleanPath(info.absoluteFilePath()) : normalized;
    replaceItems({{absPath, MediaScanner::displayTitleForSource(absPath)}}, 0);
    emit playRequested(absPath);

    if (info.exists()) {
        startDirectoryScan(info.absolutePath(), absPath, false);
    }
}

void PlaylistModel::openMultiple(const QStringList &sources)
{
    QStringList normalizedList;
    normalizedList.reserve(sources.size());

    for (const QString &raw : sources) {
        const QString norm = MediaScanner::normalizeSource(raw);
        if (!norm.isEmpty()) {
            normalizedList.append(norm);
        }
    }

    if (normalizedList.isEmpty()) {
        return;
    }

    if (normalizedList.size() == 1) {
        openFromPath(normalizedList.first());
        return;
    }

    ++m_scanGeneration;
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }

    QList<PlaylistItem> items;
    items.reserve(normalizedList.size());
    for (const QString &src : normalizedList) {
        if (MediaScanner::isNetworkUrl(src) || MediaScanner::isMediaFile(src)) {
            items.append({src, MediaScanner::displayTitleForSource(src)});
        }
    }

    if (items.isEmpty()) {
        return;
    }

    replaceItems(std::move(items), 0);
    emit playRequested(m_items.first().source);
}

void PlaylistModel::playIndex(int index)
{
    if (index < 0 || index >= m_items.size()) {
        return;
    }

    setCurrentIndexInternal(index);
    emit playRequested(m_items.at(index).source);
}

bool PlaylistModel::next(bool fromEof)
{
    if (m_items.isEmpty()) {
        return false;
    }

    if (fromEof && m_repeatMode == RepeatOne && m_currentIndex >= 0 && m_currentIndex < m_items.size()) {
        emit playRequested(m_items.at(m_currentIndex).source);
        return true;
    }

    if (m_shuffle) {
        if (m_items.size() == 1) {
            if (m_repeatMode != RepeatOff) {
                playIndex(0);
                return true;
            }
            return false;
        }

        int nextIdx = m_currentIndex;
        while (nextIdx == m_currentIndex) {
            nextIdx = QRandomGenerator::global()->bounded(static_cast<int>(m_items.size()));
        }
        playIndex(nextIdx);
        return true;
    }

    if (m_currentIndex + 1 < m_items.size()) {
        playIndex(m_currentIndex + 1);
        return true;
    }

    if (m_repeatMode == RepeatAll) {
        playIndex(0);
        return true;
    }

    return false;
}

bool PlaylistModel::previous()
{
    if (m_items.isEmpty()) {
        return false;
    }

    if (m_currentIndex > 0) {
        playIndex(m_currentIndex - 1);
        return true;
    }

    if (m_repeatMode == RepeatAll) {
        playIndex(static_cast<int>(m_items.size()) - 1);
        return true;
    }

    return false;
}

QList<PlaylistItem> PlaylistModel::parseM3uContent(const QString &content, const QString &baseDir)
{
    QList<PlaylistItem> parsed;
    QString normalized = content;
    normalized.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    QString pendingTitle;
    const QDir base(baseDir);
    const QStringList lines = normalized.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith(QLatin1String("#EXTINF:"), Qt::CaseInsensitive)) {
            const qsizetype commaIdx = line.indexOf(QLatin1Char(','));
            if (commaIdx >= 0 && commaIdx + 1 < line.size()) {
                pendingTitle = line.mid(commaIdx + 1).trimmed();
            }
            continue;
        }
        if (line.startsWith(QLatin1Char('#'))) {
            continue;
        }

        QString resolved = line;
        const bool isNet = MediaScanner::isNetworkUrl(resolved);
        if (!isNet) {
            const QUrl url(resolved);
            if (url.isLocalFile()) {
                resolved = url.toLocalFile();
            } else if (!baseDir.isEmpty() && QFileInfo(resolved).isRelative()) {
                resolved = QDir::cleanPath(base.filePath(resolved));
            } else {
                resolved = QDir::cleanPath(resolved);
            }
        }

        const QString title = pendingTitle.isEmpty()
            ? MediaScanner::displayTitleForSource(resolved)
            : pendingTitle;
        parsed.append({resolved, title});
        pendingTitle.clear();
    }

    return parsed;
}

bool PlaylistModel::loadM3uFile(const QString &filePath)
{
    QString resolved = filePath.trimmed();
    const QUrl url(resolved);
    if (url.isLocalFile()) {
        resolved = url.toLocalFile();
    }

    QFile file(resolved);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QString content = QString::fromUtf8(file.readAll());
    QList<PlaylistItem> parsed = parseM3uContent(content, QFileInfo(resolved).absolutePath());
    if (parsed.isEmpty()) {
        return false;
    }

    ++m_scanGeneration;
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }

    replaceItems(std::move(parsed), 0);
    emit playRequested(m_items.first().source);
    return true;
}

bool PlaylistModel::saveM3uFile(const QString &filePath) const
{
    if (m_items.isEmpty()) {
        return false;
    }

    QString resolved = filePath.trimmed();
    const QUrl url(resolved);
    if (url.isLocalFile()) {
        resolved = url.toLocalFile();
    }
    if (resolved.isEmpty()) {
        return false;
    }
    if (!resolved.endsWith(QLatin1String(".m3u"), Qt::CaseInsensitive)
        && !resolved.endsWith(QLatin1String(".m3u8"), Qt::CaseInsensitive)) {
        resolved += QStringLiteral(".m3u");
    }

    QDir().mkpath(QFileInfo(resolved).absolutePath());
    QFile file(resolved);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }

    QTextStream out(&file);
    out << "#EXTM3U\n";
    for (const PlaylistItem &item : m_items) {
        QString title = item.title;
        title.replace(QLatin1Char('\n'), QLatin1Char(' '));
        title.replace(QLatin1Char('\r'), QLatin1Char(' '));
        out << "#EXTINF:-1," << title << "\n" << item.source << "\n";
    }
    out.flush();
    return file.error() == QFileDevice::NoError;
}

void PlaylistModel::moveItem(int fromIndex, int toIndex)
{
    const int n = static_cast<int>(m_items.size());
    if (fromIndex < 0 || fromIndex >= n || toIndex < 0 || toIndex >= n || fromIndex == toIndex) {
        return;
    }

    const int destRow = (toIndex > fromIndex) ? (toIndex + 1) : toIndex;
    beginMoveRows(QModelIndex(), fromIndex, fromIndex, QModelIndex(), destRow);
    m_items.move(fromIndex, toIndex);
    endMoveRows();

    const int oldCurrent = m_currentIndex;
    if (m_currentIndex == fromIndex) {
        m_currentIndex = toIndex;
    } else if (fromIndex < m_currentIndex && m_currentIndex <= toIndex) {
        --m_currentIndex;
    } else if (toIndex <= m_currentIndex && m_currentIndex < fromIndex) {
        ++m_currentIndex;
    }

    const int lo = std::min(fromIndex, toIndex);
    const int hi = std::max(fromIndex, toIndex);
    emit dataChanged(index(lo, 0), index(hi, 0), {IndexRole, IsCurrentRole});
    if (m_currentIndex != oldCurrent) {
        emit currentIndexChanged();
    }
}

void PlaylistModel::removeAt(int index)
{
    if (index < 0 || index >= m_items.size()) {
        return;
    }

    const int oldCurrent = m_currentIndex;
    beginRemoveRows(QModelIndex(), index, index);
    m_items.removeAt(index);
    endRemoveRows();

    int newCurrent = oldCurrent;
    if (m_items.isEmpty()) {
        newCurrent = -1;
    } else if (index < oldCurrent) {
        newCurrent = oldCurrent - 1;
    } else if (index == oldCurrent) {
        newCurrent = std::min(oldCurrent, static_cast<int>(m_items.size()) - 1);
    }

    m_currentIndex = newCurrent;
    if (m_currentIndex >= 0 && m_currentIndex < m_items.size()) {
        const QModelIndex idx = this->index(m_currentIndex, 0);
        emit dataChanged(idx, idx, {IsCurrentRole});
    }

    emit countChanged();
    if (m_currentIndex != oldCurrent || index == oldCurrent) {
        emit currentIndexChanged();
    }
}

void PlaylistModel::clear()
{
    ++m_scanGeneration;
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }

    if (m_items.isEmpty() && m_currentIndex == -1) {
        return;
    }

    beginResetModel();
    m_items.clear();
    m_currentIndex = -1;
    endResetModel();

    emit countChanged();
    emit currentIndexChanged();
}

void PlaylistModel::toggleShuffle()
{
    setShuffle(!m_shuffle);
}

void PlaylistModel::cycleRepeatMode()
{
    switch (m_repeatMode) {
    case RepeatOff:
        setRepeatMode(RepeatAll);
        break;
    case RepeatAll:
        setRepeatMode(RepeatOne);
        break;
    case RepeatOne:
        setRepeatMode(RepeatOff);
        break;
    }
}

bool PlaylistModel::isSubtitlePath(const QString &source) const
{
    return MediaScanner::isSubtitleFile(MediaScanner::normalizeSource(source));
}

void PlaylistModel::startDirectoryScan(const QString &dirPath, const QString &activeSource, bool autoPlayFirst)
{
    const std::uint64_t gen = m_scanGeneration;
    m_pendingActiveSource = activeSource;
    m_pendingAutoPlayFirst = autoPlayFirst;

    if (!m_scanning) {
        m_scanning = true;
        emit scanningChanged();
    }

    auto *watcher = new QFutureWatcher<QStringList>(this);
    m_watchers.append(watcher);
    connect(watcher, &QFutureWatcher<QStringList>::finished,
            this, [this, watcher, gen]() {
                onScanFinished(watcher, gen);
            });
    watcher->setFuture(QtConcurrent::run([dirPath]() {
        return MediaScanner::scanDirectory(dirPath);
    }));
}

void PlaylistModel::onScanFinished(QFutureWatcher<QStringList> *watcher, std::uint64_t gen)
{
    m_watchers.removeOne(watcher);
    const QStringList files = watcher->result();
    watcher->deleteLater();

    if (gen != m_scanGeneration) {
        return;
    }

    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }

    if (files.isEmpty()) {
        return;
    }

    QList<PlaylistItem> scanned;
    scanned.reserve(files.size());
    int selectedIdx = 0;

    for (int i = 0; i < files.size(); ++i) {
        const QString &file = files.at(i);
        scanned.append({file, MediaScanner::displayTitleForSource(file)});
        if (!m_pendingActiveSource.isEmpty() && file == m_pendingActiveSource) {
            selectedIdx = i;
        }
    }

    replaceItems(std::move(scanned), selectedIdx);

    if (m_pendingAutoPlayFirst && !m_items.isEmpty()) {
        emit playRequested(m_items.first().source);
    }
}

void PlaylistModel::replaceItems(QList<PlaylistItem> items, int newCurrentIndex)
{
    beginResetModel();
    m_items = std::move(items);
    m_currentIndex = (newCurrentIndex >= 0 && newCurrentIndex < m_items.size()) ? newCurrentIndex : -1;
    endResetModel();

    emit countChanged();
    emit currentIndexChanged();
}

void PlaylistModel::setCurrentIndexInternal(int index)
{
    if (m_currentIndex == index) {
        return;
    }

    const int previous = m_currentIndex;
    m_currentIndex = index;

    if (previous >= 0 && previous < m_items.size()) {
        const QModelIndex oldIdx = this->index(previous, 0);
        emit dataChanged(oldIdx, oldIdx, {IsCurrentRole});
    }
    if (m_currentIndex >= 0 && m_currentIndex < m_items.size()) {
        const QModelIndex newIdx = this->index(m_currentIndex, 0);
        emit dataChanged(newIdx, newIdx, {IsCurrentRole});
    }

    emit currentIndexChanged();
}

} // namespace smp
