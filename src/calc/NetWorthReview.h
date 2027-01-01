#ifndef FINANCEDASHBOARD_CALC_NETWORTHREVIEW_H
#define FINANCEDASHBOARD_CALC_NETWORTHREVIEW_H

#include "calc/NetWorthCalc.h"

#include <QDate>
#include <QVector>
#include <QtTypes>

// ── NetWorthReview ───────────────────────────────────────────────────────────
//
// A period of the net worth in review (Home → Look back): for all the accounts
// together and for each one, what it was worth at the start, the money added,
// the gains, and what it was worth at the end.
//   start + money added + gains = end.
// The start is NetWorthCalc::startCents(): the money that an account already
// had when its data begins in the period is in the start, not in the money
// added. The gains are NetWorthCalc::gainsCents(). The money added is the rest.
// A period has both of its days.
namespace NetWorthReview {

struct Part {
    qint64 startCents = 0;
    qint64 addedCents = 0; // below 0: money taken out
    qint64 gainsCents = 0;

    [[nodiscard]] qint64 changeCents() const { return addedCents + gainsCents; }
    [[nodiscard]] qint64 endCents() const { return startCents + changeCents(); }
    // The gains for 100 of the money at work: the start, and the money added
    // when there is some. NaN with no money at work.
    [[nodiscard]] double returnPercent() const;
    // Nothing at the start, and nothing since.
    [[nodiscard]] bool empty() const { return startCents == 0 && addedCents == 0 && gainsCents == 0; }

    Part& operator+=(const Part& other);
};

[[nodiscard]] Part partOf(const NetWorthCalc::AccountHistory& account, const QDate& from, const QDate& to);
[[nodiscard]] Part totalOf(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from, const QDate& to);

// The evening of a date, for the chart.
struct Point {
    QDate  date;
    qint64 valueCents = 0;
    qint64 withoutGainsCents = 0; // the value less the gains since the start
};
// From the evening before `from` (or `from`, when it is the first day with
// data) to `to`.
[[nodiscard]] QVector<Point> points(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from,
                                    const QDate& to);

// A month or a calendar year, cut at the limits of the period.
struct Step {
    QDate from;
    QDate to;
    Part  part;
};
// More calendar months than this: a step is a year.
inline constexpr int kMaxMonthSteps = 24;
[[nodiscard]] bool stepsAreMonths(const QDate& from, const QDate& to);
// Oldest first.
[[nodiscard]] QVector<Step> steps(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from,
                                  const QDate& to);

} // namespace NetWorthReview

#endif // FINANCEDASHBOARD_CALC_NETWORTHREVIEW_H
