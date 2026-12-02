#include "engine/FilterBuilder.hpp"

#include <QStringList>

#include <algorithm>
#include <cmath>

namespace smp::FilterBuilder {

QString buildAudioFilterGraph(
    const std::array<double, kEqBandCount> &gainsDb,
    bool loudnessNorm)
{
    QStringList filters;
    filters.reserve(kEqBandCount + 1);

    for (int i = 0; i < kEqBandCount; ++i) {
        const double raw = std::isfinite(gainsDb[static_cast<std::size_t>(i)])
            ? gainsDb[static_cast<std::size_t>(i)]
            : 0.0;
        const double clamped = std::clamp(raw, -12.0, 12.0);
        if (std::abs(clamped) < 0.05) {
            continue;
        }
        filters.append(
            QStringLiteral("equalizer=f=%1:t=q:w=1.4:g=%2")
                .arg(kEqFrequenciesHz[static_cast<std::size_t>(i)])
                .arg(QString::number(clamped, 'f', 1)));
    }

    if (loudnessNorm) {
        filters.append(QStringLiteral("dynaudnorm=f=150:g=15"));
    }

    if (filters.isEmpty()) {
        return {};
    }

    return QStringLiteral("lavfi=[%1]").arg(filters.join(QLatin1Char(',')));
}

QString buildVideoFilterGraph(bool flipHorizontal, bool flipVertical)
{
    QStringList filters;
    if (flipHorizontal) {
        filters.append(QStringLiteral("hflip"));
    }
    if (flipVertical) {
        filters.append(QStringLiteral("vflip"));
    }
    if (filters.isEmpty()) {
        return {};
    }
    return QStringLiteral("lavfi=[%1]").arg(filters.join(QLatin1Char(',')));
}

std::array<double, kEqBandCount> presetGains(const QString &presetName)
{
    const QString key = presetName.trimmed().toLower();
    if (key == QLatin1String("cinema")) {
        return {3.5, 2.5, 1.0, 0.0, -0.5, 0.5, 1.5, 2.5, 3.0, 2.0};
    }
    if (key == QLatin1String("vocal")) {
        return {-2.0, -1.5, -0.5, 1.5, 3.0, 4.0, 3.5, 2.0, 0.5, -1.0};
    }
    if (key == QLatin1String("night")) {
        return {-4.0, -3.0, -1.0, 1.0, 2.5, 3.0, 2.0, 1.0, -1.5, -2.5};
    }
    if (key == QLatin1String("bass")) {
        return {6.0, 5.0, 3.5, 1.5, 0.0, 0.0, 0.5, 1.0, 1.5, 1.0};
    }
    return {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
}

} // namespace smp::FilterBuilder
