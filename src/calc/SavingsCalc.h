#ifndef FINANCEDASHBOARD_CALC_SAVINGSCALC_H
#define FINANCEDASHBOARD_CALC_SAVINGSCALC_H

#include "calc/InvestmentCalc.h"
#include "calc/NetWorthCalc.h"
#include "models/Account.h"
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
// The ceiling of an account: the one that the user set
// (Data::Account::ceilingCents), else the legal one of its type. 0: no ceiling.
[[nodiscard]] qint64 ceilingCents(const Data::Account& account);

// A row of interest: a credit whose category, name or description says
// "interest" (or "intérêt"/"interet", as the French banks write it). A
// starting balance (Data::kStartingBalance) is not interest.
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

// The money paid in an account, in its own currency (its `rate` does not
// count): what was already there when its data begins, then each deposit and
// each withdrawal. The interest is not money paid in, it is a gain.
struct PaidIn {
    QDate  firstDate; // of the data; invalid with no data
    qint64 openingCents = 0;
    QVector<InvestmentCalc::CashFlow> moves; // deposits (> 0), withdrawals (< 0), oldest first
    // The starting balances after the first day (Data::kStartingBalance). They
    // are money paid in, but not deposits of the period.
    QVector<InvestmentCalc::CashFlow> startingBalances;

    // The money paid in at the end of `date`.
    [[nodiscard]] qint64 centsAt(const QDate& date) const;
    // The deposits less the withdrawals from `from` to `to` (both included).
    // The money already there when the data begins is not in it.
    [[nodiscard]] qint64 addedCents(const QDate& from, const QDate& to) const;
    // The opening and the moves up to `to`, for
    // InvestmentCalc::annualizedReturnPercent().
    [[nodiscard]] QVector<InvestmentCalc::CashFlow> flows(const QDate& to) const;
};
[[nodiscard]] PaidIn paidIn(const NetWorthCalc::AccountHistory& account);

// What the account earned from `from` to `to` (both included), in its own
// currency: the change of (value - money paid in). It holds the rows of
// interest and the gaps of the valuations (expectedCents()): a valuation above
// the operations is a gain, one below is a loss. An invalid `from`: since the
// first data.
[[nodiscard]] qint64 gainCents(const NetWorthCalc::AccountHistory& account, const PaidIn& paid, const QDate& from,
                               const QDate& to);

// The return of a period, in percent: its gain against the money at work (the
// value at its start and the money added during it, when it is above 0). NaN when
// there was no money at work.
[[nodiscard]] double returnPercent(qint64 endValueCents, qint64 gainCents, qint64 addedCents);

} // namespace SavingsCalc

#endif // FINANCEDASHBOARD_CALC_SAVINGSCALC_H
