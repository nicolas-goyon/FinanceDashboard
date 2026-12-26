#ifndef FINANCEDASHBOARD_CALC_SAVINGSFORECAST_H
#define FINANCEDASHBOARD_CALC_SAVINGSFORECAST_H

#include "calc/NetWorthCalc.h"
#include "models/SavingsRate.h"

#include <QDate>
#include <QVector>
#include <QtTypes>

#include <optional>

// ── SavingsForecast ──────────────────────────────────────────────────────────
//
// What a savings account can become, with the rules of the French regulated
// accounts (livrets):
//
//   - The interest counts by fortnight: from the 1st to the 15th, and from the
//     16th to the end of the month. A fortnight pays 1/24 of the rate of a year
//     on the money that stays in the account for all of it. So a deposit counts
//     from the next fortnight, and a withdrawal removes the one it is in.
//   - The bank adds the interest to the balance on 31 December.
//   - No deposit goes in when the balance is at the ceiling. The interest can
//     take the balance above it.
//
// Sources: lesclesdelabanque.com (calcul des intérêts de l'épargne),
// lafinancepourtous.com (le Livret A), justice.fr (livret jeune).
namespace SavingsForecast {

inline constexpr int kFortnightsPerYear = 24;
inline constexpr int kMonthsPerYear = 12;

// The rate of a day: the last one of `rates` that starts on or before it (any
// order). No value before the first rate.
[[nodiscard]] std::optional<double> percentAt(const QVector<Data::SavingsRate>& rates, const QDate& date);

// The first day of the fortnight of `date`: the 1st or the 16th.
[[nodiscard]] QDate fortnightStart(const QDate& date);

// The money that earns interest in the fortnight of `date`: the lowest balance
// from the day before it to `date`, in cents, in the currency of the account.
[[nodiscard]] qint64 earningCents(const NetWorthCalc::AccountHistory& account, const QDate& date);

// The interest since 1 January that the bank did not pay yet, in cents: the
// fortnights that ended before `today`, less the interest booked this year. The
// interest booked in January is the one of last year. 0 before the first rate.
[[nodiscard]] double pendingInterestCents(const NetWorthCalc::AccountHistory& account,
                                          const QVector<Data::SavingsRate>& rates, const QDate& today);

struct Plan {
    QDate today;
    double startCents = 0;   // the balance of today
    double earningCents = 0; // see earningCents()
    double pendingCents = 0; // see pendingInterestCents()
    double monthlyCents = 0; // the payment at the end of each month
    // False: the payment of the current month is already in the balance.
    bool payThisMonth = true;
    std::optional<double> ceilingCents;
    QVector<Data::SavingsRate> rates;
    // The rate of every day from today on, in place of `rates`.
    std::optional<double> percent;
};

// The plan of an account with its own figures, and no payment. `ceilingCents`:
// 0 for no ceiling.
[[nodiscard]] Plan planOf(const NetWorthCalc::AccountHistory& account, const QVector<Data::SavingsRate>& rates,
                          qint64 ceilingCents, const QDate& today);

// The deposits less the withdrawals of the last 12 months, divided by 12. Never
// below 0.
[[nodiscard]] double usualMonthlyCents(const NetWorthCalc::AccountHistory& account, const QDate& today);

struct Point {
    QDate date;
    double valueCents = 0;
    // Since today:
    double paidCents = 0;     // the payments that went in
    double refusedCents = 0;  // the payments that the ceiling kept out
    double interestCents = 0; // the interest that the bank paid
};

// Today, then the end of each of `months` months; the first one is the current
// month.
[[nodiscard]] QVector<Point> project(const Plan& plan, int months);

// The months of project() to the end of `year`.
[[nodiscard]] int monthsToEndOf(int year, const QDate& today);

} // namespace SavingsForecast

#endif // FINANCEDASHBOARD_CALC_SAVINGSFORECAST_H
