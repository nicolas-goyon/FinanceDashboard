#include "calc/TransferMatcher.h"

#include "calc/InvestmentCalc.h"
#include "utils/Money.h"

#include <QDate>
#include <QHash>

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>

namespace TransferMatcher {

namespace {

struct Move {
    Data::TransferSide side;
    int accountId = -1;
    QDate date;
    qint64 cents = 0;
};

using Key = std::pair<int, int>; // the source and the id of a side

Key keyOf(const Data::TransferSide& side)
{
    return {static_cast<int>(side.source), side.id};
}

constexpr qint64 kPerMille = 1000;

} // namespace

QVector<Pair> find(const QVector<Data::Transaction>& rows, const QVector<Data::AssetTrade>& trades,
                   const QSet<int>& scope, const QVector<Data::TransferRefusal>& refusals, int maxDays)
{
    QHash<int, int> sidesOf; // the id of a transfer → its number of sides
    for (const Data::Transaction& row : rows) {
        ++sidesOf[row.transferId];
    }
    for (const Data::AssetTrade& trade : trades) {
        ++sidesOf[trade.operation.transferId];
    }
    const auto isOpen = [&sidesOf](int transferId) {
        return transferId == 0 || (transferId > 0 && sidesOf.value(transferId) == 1);
    };

    QVector<Move> out;
    QVector<Move> in;
    const auto add = [&](bool arrives, const Move& move) {
        if (move.cents > 0 && move.date.isValid() && scope.contains(move.accountId)) {
            (arrives ? in : out).append(move);
        }
    };
    for (const Data::Transaction& row : rows) {
        const bool credit = row.credit > 0.0;
        if (isOpen(row.transferId) && credit != (row.debit > 0.0)) {
            add(credit, Move{{Data::TransferSource::Transaction, row.id}, row.accountId, Data::bookingDate(row),
                             Money::toCents(credit ? row.credit : row.debit)});
        }
    }
    for (const Data::AssetTrade& trade : trades) {
        const Data::AssetOperation& operation = trade.operation;
        if (isOpen(operation.transferId) && operation.kind != Data::AssetOperationKind::Price) {
            add(operation.kind == Data::AssetOperationKind::Buy,
                Move{{Data::TransferSource::AssetOperation, operation.id}, trade.accountId, operation.date,
                     InvestmentCalc::tradeCents(operation)});
        }
    }

    QSet<std::pair<Key, Key>> refused;
    for (const Data::TransferRefusal& refusal : refusals) {
        refused.insert({keyOf(refusal.from), keyOf(refusal.to)});
    }

    // For each debit, the credits of the days around it.
    std::sort(in.begin(), in.end(), [](const Move& a, const Move& b) { return a.date < b.date; });
    QVector<Pair> candidates;
    for (const Move& from : std::as_const(out)) {
        const QDate last = from.date.addDays(maxDays);
        auto to = std::lower_bound(in.cbegin(), in.cend(), from.date.addDays(-maxDays),
                                   [](const Move& move, const QDate& date) { return move.date < date; });
        for (; to != in.cend() && to->date <= last; ++to) {
            const bool fromTransaction = from.side.isTransaction();
            const bool toTransaction = to->side.isTransaction();
            if (to->accountId == from.accountId || (!fromTransaction && !toTransaction)) {
                continue;
            }
            const qint64 gap = std::llabs(from.cents - to->cents);
            const qint64 allowed = fromTransaction && toTransaction ? kMaxGapPerMille : kMaxTradeGapPerMille;
            if (gap * kPerMille > std::max(from.cents, to->cents) * allowed
                || refused.contains({keyOf(from.side), keyOf(to->side)})) {
                continue;
            }
            candidates.append(Pair{from.side, to->side,
                                   static_cast<int>(std::llabs(from.date.daysTo(to->date))), gap});
        }
    }

    // The older ids last: the same moves give the same pairs.
    const auto rank = [](const Pair& pair) {
        return std::tuple(pair.gapCents != 0, pair.days, pair.gapCents, keyOf(pair.from), keyOf(pair.to));
    };
    std::sort(candidates.begin(), candidates.end(),
              [&rank](const Pair& a, const Pair& b) { return rank(a) < rank(b); });
    QSet<Key> used;
    QVector<Pair> result;
    for (const Pair& pair : std::as_const(candidates)) {
        if (used.contains(keyOf(pair.from)) || used.contains(keyOf(pair.to))) {
            continue;
        }
        used.insert(keyOf(pair.from));
        used.insert(keyOf(pair.to));
        result.append(pair);
    }
    return result;
}

} // namespace TransferMatcher
