#pragma once

#include <QString>
#include <QStringList>

namespace smp::MediaScanner {

[[nodiscard]] bool isMediaFile(const QString &path);
[[nodiscard]] bool isAudioFile(const QString &path);
[[nodiscard]] bool isSubtitleFile(const QString &path);
[[nodiscard]] bool isNetworkUrl(const QString &source);
[[nodiscard]] QString normalizeSource(const QString &source);
[[nodiscard]] QString displayTitleForSource(const QString &source);
[[nodiscard]] QStringList scanDirectory(const QString &dirPath);

} // namespace smp::MediaScanner
