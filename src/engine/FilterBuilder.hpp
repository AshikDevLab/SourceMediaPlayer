#pragma once

#include <QString>

#include <array>

namespace smp::FilterBuilder {

inline constexpr int kEqBandCount = 10;
inline constexpr std::array<int, kEqBandCount> kEqFrequenciesHz{
    31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000
};

[[nodiscard]] QString buildAudioFilterGraph(
    const std::array<double, kEqBandCount> &gainsDb,
    bool loudnessNorm);

[[nodiscard]] QString buildVideoFilterGraph(bool flipHorizontal, bool flipVertical);

[[nodiscard]] std::array<double, kEqBandCount> presetGains(const QString &presetName);

} // namespace smp::FilterBuilder
