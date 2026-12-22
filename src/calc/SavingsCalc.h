#ifndef FINANCEDASHBOARD_CALC_SAVINGSCALC_H
#define FINANCEDASHBOARD_CALC_SAVINGSCALC_H

#include "calc/NetWorthCalc.h"
#include "models/Transaction.h"

#include <QDate>
#include <QHash>
#include <QString>
#include <QVector>

#include <optional>

// ── SavingsCalc ──────────────────────────────────────────────────────────────
//
// Rules of the Savings page (#211), with no database.
namespace SavingsCalc {

// The ceiling of a regulated savings account, from its type, in cents
// (Livret A 22 950 €, LDDS 12 000 €, LEP 10 000 €, PEL 61 200 €, CEL
// 15 300 €, Livret Jeune 1 600 €). 0: no ceiling. The interest can take the
// balance above it.
[[nodiscard]] qint64 ceilingCents(const QString& type);

// A row of interest: a credit whose category, name or description says
// "interest" (or "intérêt"/"interet", as the French banks write it).
[[nodiscard]] bool isInterest(const Data::Transaction& row);

// The interest booked from `from` to `to` (both included), in cents.
[[nodiscard]] qint64 interestCents(const QVector<Data::Transaction>& rows, const QDate& from, const QDate& to);

// The balance after each booked row, in cents, by the id of the row, with the
// rules of NetWorthCalc::valueCentsAt(): the rows after a valuation start from
// it.
[[nodiscard]] QHash<int, qint64> balancesAfter(const NetWorthCalc::AccountHistory& account);

// What the balance would be on the day of a valuation without it: the
// valuation before it and the rows since. The gap between the two is what no
// row explains (the interest of a year, a missing row). Nothing when there is
// no valuation and no row before it.
[[nodiscard]] std::optional<qint64> expectedCents(const NetWorthCalc::AccountHistory& account,
                                                  const Data::AccountBalanceCheckpoint& valuation);

// The points of the chart of the balance: each day it changes, and the day
// before with the old balance (so a deposit is a step, not a slope), from
// `from` (or the first data after it) to `to`.
struct BalancePoint {
    QDate date;
    qint64 cents = 0;
};
[[nodiscard]] QVector<BalancePoint> balancePoints(const NetWorthCalc::AccountHistory& account, const QDate& from,
                                                  const QDate& to);

} // namespace SavingsCalc

#endif // FINANCEDASHBOARD_CALC_SAVINGSCALC_H
