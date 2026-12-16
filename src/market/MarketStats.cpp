#include "market/MarketStats.h"

#include <QString>

#include <algorithm>
#include <cmath>

namespace MarketStats {

namespace {
constexpr double kPercent = 100.0;
constexpr double kTradingDaysPerYear = 252.0;
constexpr double kWeeksPerYear = 52.0;
constexpr double kMonthsPerYear = 12.0;
constexpr qsizetype kMinPointsForVolatility = 3;
} // namespace

double changePercent(double from, double to)
{
    if (!Market::hasValue(from) || !Market::hasValue(to) || from == 0.0) {
        return Market::kNoValue;
    }
    return (to - from) / from * kPercent;
}

double pointsPerYear(const QString& interval)
{
    if (interval == QLatin1String("1wk")) {
        return kWeeksPerYear;
    }
    if (interval == QLatin1String("1mo")) {
        return kMonthsPerYear;
    }
    return kTradingDaysPerYear;
}

Summary summarize(const QVector<qint64>& times, const QVector<double>& closes, double pointsPerYear)
{
    Summary summary;
    const qsizetype count = std::min(times.size(), closes.size());
    if (count == 0) {
        return summary;
    }
    summary.first = closes.first();
    summary.last = closes.at(count - 1);
    summary.changePercent = changePercent(summary.first, summary.last);
    summary.high = summary.first;
    summary.low = summary.first;
    summary.highTime = times.first();
    summary.lowTime = times.first();

    double peak = summary.first;
    double drawdown = 0.0;
    for (qsizetype i = 0; i < count; ++i) {
        const double close = closes.at(i);
        if (close > summary.high) {
            summary.high = close;
            summary.highTime = times.at(i);
        }
        if (close < summary.low) {
            summary.low = close;
            summary.lowTime = times.at(i);
        }
        peak = std::max(peak, close);
        if (peak > 0.0) {
            drawdown = std::min(drawdown, (close - peak) / peak * kPercent);
        }
    }
    summary.maxDrawdownPercent = drawdown;

    // The returns between two points (simple returns).
    QVector<double> returns;
    returns.reserve(count);
    for (qsizetype i = 1; i < count; ++i) {
        if (closes.at(i - 1) > 0.0) {
            returns.append((closes.at(i) / closes.at(i - 1)) - 1.0);
        }
    }
    if (returns.size() >= kMinPointsForVolatility - 1 && count >= kMinPointsForVolatility) {
        double mean = 0.0;
        for (const double r : returns) {
            mean += r;
        }
        mean /= static_cast<double>(returns.size());
        double variance = 0.0;
        for (const double r : returns) {
            variance += (r - mean) * (r - mean);
        }
        variance /= static_cast<double>(returns.size() - 1);
        summary.volatilityPercent = std::sqrt(variance) * std::sqrt(pointsPerYear) * kPercent;
    }
    return summary;
}

} // namespace MarketStats
