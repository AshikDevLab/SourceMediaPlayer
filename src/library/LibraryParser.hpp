#pragma once

#include <QString>

namespace smp::LibraryParser {

struct ParsedMediaInfo {
    QString mediaType;      // "episode", "movie", or "music"
    QString title;
    QString seriesName;
    int season = 0;
    int episode = 0;
    QString artist;
    QString album;
    int year = 0;
    QString resolutionTag;
    QString codecTag;
};

/**
 * Classifies and extracts human-readable title, TV series/season/episode numbers,
 * resolution, codec, and release year from local media filenames and folder trees.
 */
[[nodiscard]] ParsedMediaInfo parseFilePath(const QString &filePath);

} // namespace smp::LibraryParser
