#ifndef FINANCEDASHBOARD_CALC_LOOKBACKPERIOD_H
#define FINANCEDASHBOARD_CALC_LOOKBACKPERIOD_H

#include <QDate>
#include <QVector>

// ── LookBackPeriod ───────────────────────────────────────────────────────────
//
// The period of the two Look back pages (Home, Investments). Unlike a period
// of calc/Periods.h, it can end before today. It is a number of years up to
// today (1 to kLongest), or:
//   - kWhole:    since the first data.
//   - kOwn:      between two dates of the user.
//   - kThisYear: from 1 January to today.
//   - kLastYear: from 1 January to 31 December of the year before.
namespace LookBackPeriod {

inline constexpr int kWhole = 0;
inline constexpr int kOwn = -1;
inline constexpr int kThisYear = -2;
inline constexpr int kLastYear = -3;
inline constexpr int kLongest = 3; // years

// The first and the last day, both in the period. `from` is not valid for the
// whole history.
struct Range {
    QDate from;
    QDate to;
    [[nodiscard]] bool operator==(const Range& other) const { return from == other.from && to == other.to; }
};

// The days of a period. `own`: the dates of kOwn. Its end is not after today.
[[nodiscard]] Range rangeOf(int period, const Range& own, const QDate& today);

// The same period one year before (this year, last year), or the one of the same
// length just before (N years, two dates). Not valid for the whole history.
[[nodiscard]] Range before(int period, const Range& range);

// The periods to choose from, in the order of the page: the ones that the
// history fills. `first`: the first day with data.
[[nodiscard]] QVector<int> choices(const QDate& first, const QDate& today);

// The period that the page opens on: this year, or the last 12 months when the
// year is younger than `minDays`. Everything when the history is shorter.
[[nodiscard]] int usual(const QDate& first, const QDate& today, int minDays);

// The dates of the points of a chart: one a day for a short period, then one a
// week (or fewer for a long one), and one on `end`.
[[nodiscard]] QVector<QDate> pointDates(const QDate& first, const QDate& end);

} // namespace LookBackPeriod

#endif // FINANCEDASHBOARD_CALC_LOOKBACKPERIOD_H
