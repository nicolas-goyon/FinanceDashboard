#ifndef FINANCEDASHBOARD_MARKET_MARKETSTATS_H
#define FINANCEDASHBOARD_MARKET_MARKETSTATS_H

#include "market/MarketTypes.h"

#include <QVector>

// ── MarketStats — the figures of a price history ─────────────────────────────
//
// The figures under the chart of an asset (Explore the markets → an asset):
// the change over the range, the highest and the lowest close, the largest
// fall from a peak, and the volatility. No network and no Qt type of the UI,
// so tests/market_test.cpp checks them.

namespace MarketStats {

struct Summary {
    double first = Market::kNoValue;         // the first close of the range
    double last = Market::kNoValue;          // the last close of the range
    double changePercent = Market::kNoValue; // last against first, in %
    double high = Market::kNoValue;          // the highest close
    double low = Market::kNoValue;           // the lowest close
    qint64 highTime = 0;                     // its date, ms since 1970
    qint64 lowTime = 0;
    // The largest fall from a peak to a later low, in % (0 or less).
    double maxDrawdownPercent = Market::kNoValue;
    // The standard deviation of the returns between two points, made yearly
    // (× √ points a year), in %. NaN with fewer than 3 points.
    double volatilityPercent = Market::kNoValue;
};

// `pointsPerYear`: about 252 for daily points, 52 for weekly, 12 for monthly.
[[nodiscard]] Summary summarize(const QVector<qint64>& times, const QVector<double>& closes, double pointsPerYear);

// The number of points in a year for an interval of Yahoo ("1d", "1wk",
// "1mo"); 252 for anything else.
[[nodiscard]] double pointsPerYear(const QString& interval);

// The change from `from` to `to`, in %; NaN when `from` is 0 or not a number.
[[nodiscard]] double changePercent(double from, double to);

} // namespace MarketStats

#endif // FINANCEDASHBOARD_MARKET_MARKETSTATS_H
