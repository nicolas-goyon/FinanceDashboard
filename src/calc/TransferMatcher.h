#ifndef FINANCEDASHBOARD_CALC_TRANSFERMATCHER_H
#define FINANCEDASHBOARD_CALC_TRANSFERMATCHER_H

#include "models/Investment.h"
#include "models/Transaction.h"
#include "models/Transfer.h"

#include <QSet>
#include <QVector>

// ── TransferMatcher ──────────────────────────────────────────────────────────
//
// Finds the internal transfers (#207): money that leaves an account of the
// net worth and arrives on another one, a few days apart. No bank identifier
// is needed: only the accounts, the amounts and the dates.
//
//   - Two transactions: a debit and a credit.
//   - A transaction and a buy or a sell of an investment account: the debit of
//     the checking account paid the buy, or the sell paid its credit.
//
// The amounts can differ a little: a value typed by hand, or a buy of whole
// shares that leaves some cash. The matcher only suggests. The user confirms
// or refuses each pair (the TransfersController).
//
// It looks at the moves that have no other side yet: not decided (transferId
// 0), or marked as a transfer by hand with one side only. When two pairs share
// a move, the same amount wins, then the smaller gap in days, then the smaller
// gap in the amount, then the older ids.
namespace TransferMatcher {

inline constexpr int kDefaultMaxDays = 2;
// The largest gap between the two amounts, in thousandths of the larger one.
inline constexpr qint64 kMaxGapPerMille = 10;      // two transactions: 1 %
inline constexpr qint64 kMaxTradeGapPerMille = 50; // a transaction and a trade: 5 %

struct Pair {
    Data::TransferSide from; // the money leaves: a debit or a sell
    Data::TransferSide to;   // the money arrives: a credit or a buy
    int days = 0;            // the gap between the two dates
    qint64 gapCents = 0;     // the gap between the two amounts, 0 or more
};

// `scope`: the ids of the accounts of the net worth. `refusals`: the pairs
// that the user refused.
[[nodiscard]] QVector<Pair> find(const QVector<Data::Transaction>& rows, const QVector<Data::AssetTrade>& trades,
                                 const QSet<int>& scope, const QVector<Data::TransferRefusal>& refusals = {},
                                 int maxDays = kDefaultMaxDays);

} // namespace TransferMatcher

#endif // FINANCEDASHBOARD_CALC_TRANSFERMATCHER_H
