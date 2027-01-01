#ifndef FINANCEDASHBOARD_CALC_PERIODS_H
#define FINANCEDASHBOARD_CALC_PERIODS_H

#include <QDate>

// ── Periods ──────────────────────────────────────────────────────────────────
//
// The period that a page shows, and the period to compare it with. A period
// ends today. It is a number of months, or:
//   - kThisYear:  from 1 January. The default of the pages.
//   - kThisMonth: from the first day of the month.
//   - kAll:       since the first data. Nothing to compare it with.
//
// Compared with: the same dates one year before (this year), one month before
// (this month), or the same number of months just before. So each day of the
// period has its day in the period before: before().
namespace Periods {

inline constexpr int kThisMonth = -2;
inline constexpr int kThisYear = -1;
inline constexpr int kAll = 0;

// `months` as a value of a period: kThisMonth or more, `highest` at most.
[[nodiscard]] int bounded(int months, int highest);

// The first day of the period; not valid for kAll.
[[nodiscard]] QDate firstDay(int months, const QDate& today);

// The evening that the figures of the period start from: the day before the
// first day for this year and this month, `months` months ago else. Not valid
// for kAll. The moves of the period are those after it, so each deposit of the
// first of a month counts once a month.
[[nodiscard]] QDate eve(int months, const QDate& today);

// The day of the period before that `day` is compared with; not valid for
// kAll. 31 March → 28 February; 29 February → 28 February.
[[nodiscard]] QDate before(int months, const QDate& day);

// The other way: where a day of the period before shows on the axis of the period.
[[nodiscard]] QDate after(int months, const QDate& day);

} // namespace Periods

#endif // FINANCEDASHBOARD_CALC_PERIODS_H
