#ifndef FINANCEDASHBOARD_CALC_FORECAST_H
#define FINANCEDASHBOARD_CALC_FORECAST_H

#include <QVector>
#include <QtTypes>

// ── Forecast ─────────────────────────────────────────────────────────────────
//
// What a portfolio can become with an equal payment each month (Investments →
// Forecast). Not a prediction: orders of size, from what an index did before.
//
//   - replay(): the plan (the value of today and the payments) starts on each
//     past month of an index, and follows its real prices for as long as the
//     plan. The 10th and the 90th percentile of the results are "worse" and
//     "better": 8 past periods of 10 are between the two.
//   - The past periods overlap: 400 of them are not 400 separate proofs.
//   - sameAsNow(): the return a year of "the same". The return of the user is
//     never extended as it is. It is the one of the market over a long time,
//     and a part of the lead of the user on the index. The part grows with the
//     age of the money: all of the lead counts from kFullLeadDays.
//
// A payment comes at the end of each month: it has no return in its month.
// A rate is in percent a year, with the interest of each month kept in.
namespace Forecast {

inline constexpr int kMonthsPerYear = 12;
inline constexpr int kLongTermYears = 10;
inline constexpr int kFullLeadDays = 3650; // 10 years
inline constexpr double kWorseShare = 0.1;
inline constexpr double kBetterShare = 0.9;
// The limits of rateFor().
inline constexpr double kMinRate = -90.0;
inline constexpr double kMaxRate = 200.0;

// The value after `months`, with a constant return.
[[nodiscard]] double valueAfter(double startCents, double monthlyCents, double annualPercent, int months);

// The constant return a year that gives `endCents`, between kMinRate and
// kMaxRate. NaN with no month, or with no money.
[[nodiscard]] double rateFor(double startCents, double monthlyCents, int months, double endCents);

// The payment a month that gives `endCents`, 0 when no payment is necessary.
// NaN with no month.
[[nodiscard]] double paymentFor(double startCents, double annualPercent, int months, double endCents);

// The value of `sorted` (smallest first, not empty) under which there is
// `share` (0 to 1) of the values, with a line between two values.
[[nodiscard]] double percentile(const QVector<double>& sorted, double share);

struct Replay {
    int periods = 0;           // the past periods, 0 when the history is too short
    QVector<double> worse;     // for each month from today (0) to the end, in cents
    QVector<double> better;
    QVector<double> ends;      // the value at the end of each period, smallest first

    // The part of the periods (0 to 1) that end under `cents`.
    [[nodiscard]] double shareUnder(double cents) const;
};
// `monthlyPrices`: one price a month, oldest first, all above 0.
[[nodiscard]] Replay replay(double startCents, double monthlyCents, int months, const QVector<double>& monthlyPrices);

// The median return a year of the periods of kLongTermYears. NaN when the
// history is shorter.
[[nodiscard]] double longTermPercent(const QVector<double>& monthlyPrices);

struct SameAsNow {
    double marketPercent = 0; // longTermPercent()
    double leadPoints = 0;    // the user − the index at the same dates, or 0
    double leadShare = 0;     // the part of the lead that counts, 0 to 1

    [[nodiscard]] double keptPoints() const { return leadPoints * leadShare; }
    [[nodiscard]] double annualPercent() const { return marketPercent + keptPoints(); }
};
// NaN for `yourPercent` or `indexPercent` (a history too short): no lead.
[[nodiscard]] SameAsNow sameAsNow(double marketPercent, double yourPercent, double indexPercent, int ageDays);

} // namespace Forecast

#endif // FINANCEDASHBOARD_CALC_FORECAST_H
