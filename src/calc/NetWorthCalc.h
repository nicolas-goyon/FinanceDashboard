#ifndef FINANCEDASHBOARD_CALC_NETWORTHCALC_H
#define FINANCEDASHBOARD_CALC_NETWORTHCALC_H

#include "models/Account.h"
#include "models/Investment.h"
#include "models/Transaction.h"

#include <QDate>
#include <QVector>

// ── NetWorthCalc ─────────────────────────────────────────────────────────────
//
// The value of an account at a date, and the money added and the gains of a
// period (#208, #212).
// All amounts are whole cents (#33). No database: the controllers load the
// rows and give them here, so calc_test can check the figures.
//
// Value of an account at the end of day D:
//   - c = the latest balance checkpoint (a valuation for an investment
//     account) on or before D. Its balance is the value at the end of its day.
//     A checkpoint with the balance before the first row of its day (the start
//     of a bank statement) is the value before that day's rows instead.
//   - value = c + the rows booked after c.date (for the start of a statement,
//     also those of c.date) and on or before D.
//   - With no checkpoint before D: the balance before the first row (its
//     balanceAfter minus its own amount) + the rows on or before D. No row
//     before D either: 0.
// So between two valuations of an investment account, the value is the last
// valuation plus the deposits and withdrawals after it.
//
// An account with investment assets is the exception: its value is the value
// of its assets (InvestmentCalc::valueCentsAt()). Its rows and checkpoints do
// not count in its value.
//
// An account in another currency has a `rate`: the value of one unit of its
// currency in the main currency. The values and the gains are then in the main
// currency. One rate for every date: a change of the net worth is never a
// change of the exchange rate.
//
// Change of the net worth = value at the end - value before the start
//                         = money added + gains.
// The gains (or losses) come from the accounts: the interest and the gaps of the
// valuations of a savings account (SavingsCalc::gainCents()), the prices of the
// assets and their fees for an investment account. The money added is the rest:
// the deposits less the withdrawals, the buys less the sells, and the money that
// was already there when the data of an account begins. A move between two
// accounts is a withdrawal of one and a deposit of the other: it counts for 0.
namespace NetWorthCalc {

struct AccountHistory {
    int accountId = -1;
    QVector<Data::Transaction> rows;                       // any order
    QVector<Data::AccountBalanceCheckpoint> checkpoints;   // any order
    QVector<Data::InvestmentAsset> assets;                 // when not empty: the value
    double rate = 1.0;                                     // one unit of its currency in the main one
};

[[nodiscard]] qint64 valueCentsAt(const AccountHistory& account, const QDate& date);

// `cents` of the account in the main currency (its rate).
[[nodiscard]] qint64 converted(const AccountHistory& account, qint64 cents);

// Where the account starts, to say how much it changed from `from` to `to`:
// the value before `from`. When its data begins later, in the period, it is the
// balance before its first row, or its first valuation: money that was already
// there, not money that you added. An account with investment assets starts at
// its first buy, so at 0. 0 when the data begins after `to`.
[[nodiscard]] qint64 startCents(const AccountHistory& account, const QDate& from, const QDate& to);

// The balance before the first booked row (its balanceAfter minus its own
// amount): where an account with no checkpoint starts. 0 with no booked row.
[[nodiscard]] qint64 openingCents(const QVector<Data::Transaction>& rows);

// The first row in booking order (its date, then its id), or null.
[[nodiscard]] const Data::Transaction* firstBooked(const QVector<Data::Transaction>& rows);

// The first day with data of the accounts (a row, a checkpoint or an operation
// of an asset); not valid with no data.
[[nodiscard]] QDate firstDate(const QVector<AccountHistory>& accounts);

struct Period {
    qint64 startValueCents = 0; // at the end of the day before `from`
    qint64 endValueCents = 0;   // at the end of `to`
    qint64 gainsCents = 0;
    [[nodiscard]] qint64 changeCents() const { return endValueCents - startValueCents; }
    [[nodiscard]] qint64 addedCents() const { return changeCents() - gainsCents; }
};

// The gains of one account from `from` to `to` (both included).
[[nodiscard]] qint64 gainsCents(const AccountHistory& account, const QDate& from, const QDate& to);

[[nodiscard]] Period period(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to);

} // namespace NetWorthCalc

#endif // FINANCEDASHBOARD_CALC_NETWORTHCALC_H
