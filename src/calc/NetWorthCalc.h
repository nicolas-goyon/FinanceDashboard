#ifndef FINANCEDASHBOARD_CALC_NETWORTHCALC_H
#define FINANCEDASHBOARD_CALC_NETWORTHCALC_H

#include "models/Account.h"
#include "models/Investment.h"
#include "models/Transaction.h"

#include <QDate>
#include <QHash>
#include <QVector>

// ── NetWorthCalc ─────────────────────────────────────────────────────────────
//
// The value of an account at a date, and the flows of a period (#208, #212).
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
// not count in its value. Its rows still count in the flows.
//
// An account in another currency has a `rate`: the value of one unit of its
// currency in the main currency. The values and the flows are then in the main
// currency. One rate for every date: a change of the net worth is never a
// change of the exchange rate.
//
// Flows of a period, for the accounts of the net worth: the rows that are not
// internal transfers (#207). Income = their credits, spending = their debits,
// savings = income - spending.
//
// Change of the net worth = value at the end - value before the start
//                         = savings + gains.
// The gains (or losses) are the rest: the valuations of the investments, the
// interest that is not in a row, a correction of a checkpoint, and a transfer
// whose other side is not imported.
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

// The balances after the change of a row from `before` to `after` (its amount or
// its booking date): the id of each row whose balanceAfter changes, and its new
// balance in cents. `rows` are the rows of the account before the change.
//   - The rows booked after the change move by the amount that changed. A jump
//     that the bank gives between two rows (a row that was not kept) stays.
//   - They move up to the next balance checkpoint only: after it, the value of
//     the account starts from the checkpoint (valueCentsAt()).
[[nodiscard]] QHash<int, qint64> balancesAfterChange(const QVector<Data::Transaction>& rows,
                                                     const QVector<Data::AccountBalanceCheckpoint>& checkpoints,
                                                     const Data::Transaction& before, const Data::Transaction& after);

// The first row in booking order (its date, then its id), or null.
[[nodiscard]] const Data::Transaction* firstBooked(const QVector<Data::Transaction>& rows);

struct Flows {
    qint64 incomeCents = 0;
    qint64 spendingCents = 0;
    [[nodiscard]] qint64 savingsCents() const { return incomeCents - spendingCents; }
};

// The rows of `accounts` booked from `from` to `to` (both included), without
// the internal transfers.
[[nodiscard]] Flows flows(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to);

struct Period {
    Flows flows;
    qint64 startValueCents = 0; // at the end of the day before `from`
    qint64 endValueCents = 0;   // at the end of `to`
    [[nodiscard]] qint64 changeCents() const { return endValueCents - startValueCents; }
    [[nodiscard]] qint64 gainsCents() const { return changeCents() - flows.savingsCents(); }
};

[[nodiscard]] Period period(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to);

} // namespace NetWorthCalc

#endif // FINANCEDASHBOARD_CALC_NETWORTHCALC_H
