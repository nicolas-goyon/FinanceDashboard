#include "TransfersController.h"

#include "calc/InvestmentCalc.h"
#include "calc/RoundUps.h"
#include "db/Database.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QHash>
#include <QMap>

#include <algorithm>

namespace {

constexpr int kStatusClearDelayMs = 4000;

struct AccountInfo {
    QString name;
    Fmt::Currency unit = Fmt::Currency::EUR;
    bool savings = false;
};

} // namespace

TransfersController::TransfersController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{
}

void TransfersController::refresh()
{
    Database& db = Database::instance();
    QHash<int, AccountInfo> accounts;
    QSet<int> scope;
    const QVector<Data::Account> allAccounts = db.loadAccounts();
    for (const Data::Account& account : allAccounts) {
        accounts.insert(account.id, AccountInfo{account.name, Fmt::currencyFromCode(account.currency), Data::isSavings(account)});
        if (account.inNetWorth) {
            scope.insert(account.id);
        }
    }
    const QVector<Data::Transaction> rows = db.allTransactions();
    const QVector<Data::AssetTrade> trades = db.allAssetTrades();

    // One side as the page shows it.
    struct Side {
        QDate date;
        QString account;
        QString name;
        QString amountText;
        qint64 cents = 0;
        bool arrives = false;
        bool savings = false;
    };
    const auto sideOfRow = [&accounts](const Data::Transaction& row) {
        const AccountInfo info = accounts.value(row.accountId);
        const bool credit = row.credit > 0.0;
        const double amount = credit ? row.credit : row.debit;
        return Side{Data::bookingDate(row), info.name, row.name, Fmt::money(amount, info.unit),
                    Money::toCents(amount), credit, info.savings};
    };
    const auto sideOfTrade = [&accounts](const Data::AssetTrade& trade) {
        const AccountInfo info = accounts.value(trade.accountId);
        const bool buy = trade.operation.kind == Data::AssetOperationKind::Buy;
        const qint64 cents = InvestmentCalc::tradeCents(trade.operation);
        return Side{trade.operation.date, QStringLiteral("%1 · %2").arg(info.name, trade.assetName),
                    buy ? tr("Buy") : tr("Sell"), Fmt::money(Money::fromCents(cents), info.unit), cents, buy, false};
    };
    QHash<int, const Data::Transaction*> rowById;
    for (const Data::Transaction& row : rows) {
        rowById.insert(row.id, &row);
    }
    QHash<int, const Data::AssetTrade*> tradeById;
    for (const Data::AssetTrade& trade : trades) {
        tradeById.insert(trade.operation.id, &trade);
    }
    const auto sideOf = [&](const Data::TransferSide& side) {
        return side.isTransaction() ? sideOfRow(*rowById.value(side.id)) : sideOfTrade(*tradeById.value(side.id));
    };

    m_pairs = TransferMatcher::find(rows, trades, scope, db.loadTransferRefusals());
    if (m_lastTransactionId >= 0) {
        const auto isNew = [this](const Data::TransferSide& side) {
            return side.id > (side.isTransaction() ? m_lastTransactionId : m_lastOperationId);
        };
        m_pairs.removeIf([&isNew](const TransferMatcher::Pair& pair) { return !isNew(pair.from) && !isNew(pair.to); });
    }
    // The round-ups go together: their amounts are equal, and there are many.
    m_roundUpPairs.clear();
    m_pairs.removeIf([&](const TransferMatcher::Pair& pair) {
        if (!pair.from.isTransaction() || !pair.to.isTransaction()
            || (!Data::isRoundUp(*rowById.value(pair.from.id)) && !Data::isRoundUp(*rowById.value(pair.to.id)))) {
            return false;
        }
        m_roundUpPairs.append({pair.from.id, pair.to.id});
        return true;
    });
    m_suggestions.clear();
    for (const TransferMatcher::Pair& pair : std::as_const(m_pairs)) {
        const Side from = sideOf(pair.from);
        const Side to = sideOf(pair.to);
        m_suggestions.append(QVariantMap{
            {"dateText", Fmt::dateOrDash(from.date)},
            {"amountText", from.amountText},
            {"otherAmountText", pair.gapCents == 0 ? QString() : to.amountText},
            {"exact", pair.gapCents == 0},
            {"fromAccount", from.account},
            {"toAccount", to.account},
            {"fromName", from.name},
            {"toName", to.name},
            {"days", pair.days},
        });
    }

    // The confirmed transfers: the sides of each transfer id.
    QMap<int, QVector<Side>> groups;
    for (const Data::Transaction& row : rows) {
        if (Data::isInternalTransfer(row) && !Data::isRoundUp(row)) {
            groups[row.transferId].append(sideOfRow(row));
        }
    }
    for (const Data::AssetTrade& trade : trades) {
        // A link to a transaction that was removed does not count.
        if (groups.contains(trade.operation.transferId)) {
            groups[trade.operation.transferId].append(sideOfTrade(trade));
        }
    }
    QVector<QVariantMap> transfers;
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const auto fromIt = std::find_if(it->cbegin(), it->cend(), [](const Side& side) { return !side.arrives; });
        const auto toIt = std::find_if(it->cbegin(), it->cend(), [](const Side& side) { return side.arrives; });
        const bool hasFrom = fromIt != it->cend();
        const bool hasTo = toIt != it->cend();
        const Side& first = hasFrom ? *fromIt : it->constFirst();
        transfers.append(QVariantMap{
            {"transferId", it.key()},
            {"date", first.date},
            {"dateText", Fmt::dateOrDash(first.date)},
            {"amountText", first.amountText},
            {"fromAccount", hasFrom ? fromIt->account : QStringLiteral("—")},
            {"toAccount", hasTo ? toIt->account : QStringLiteral("—")},
            {"name", first.name},
            {"complete", hasFrom && hasTo},
            {"canStart", !hasFrom && first.savings},
        });
    }
    std::sort(transfers.begin(), transfers.end(), [](const QVariantMap& a, const QVariantMap& b) {
        return a.value(QStringLiteral("date")).toDate() > b.value(QStringLiteral("date")).toDate();
    });
    m_transfers.clear();
    for (const QVariantMap& transfer : std::as_const(transfers)) {
        m_transfers.append(transfer);
    }
    computeRoundUps(rows, allAccounts);
    emit changed();
}

void TransfersController::computeRoundUps(const QVector<Data::Transaction>& rows, const QVector<Data::Account>& accounts)
{
    m_roundUps.clear();
    m_foundRoundUps.clear();
    for (const Data::Account& account : accounts) {
        if (!account.inNetWorth) {
            continue;
        }
        QVector<RoundUps::Row> debits;
        QVector<const Data::Transaction*> own;
        int savedCount = 0;
        qint64 savedCents = 0;
        for (const Data::Transaction& row : rows) {
            if (row.accountId != account.id || row.debit <= 0.0) {
                continue;
            }
            if (Data::isRoundUp(row)) {
                ++savedCount;
                savedCents += Money::toCents(row.debit);
            }
            debits.append({Data::bookingDate(row), Money::toCents(row.debit), row.name});
            own.append(&row);
        }
        QVector<int> found;
        qint64 foundCents = 0;
        for (const int index : RoundUps::find(debits)) {
            if (own.at(index)->transferId == 0) {
                found.append(own.at(index)->id);
                foundCents += debits.at(index).debitCents;
            }
        }
        if (savedCount == 0 && found.size() < kMinFoundRoundUps) {
            continue;
        }
        const Fmt::Currency unit = Fmt::currencyFromCode(account.currency);
        m_roundUps.append(QVariantMap{
            {"accountId", account.id},
            {"accountName", account.name},
            {"savedCount", savedCount},
            {"savedText", Fmt::money(Money::fromCents(savedCents), unit)},
            {"foundCount", found.size()},
            {"foundText", Fmt::money(Money::fromCents(foundCents), unit)},
        });
        m_foundRoundUps.insert(account.id, found);
    }
}

bool TransfersController::linkRoundUps()
{
    const auto count = m_roundUpPairs.size();
    if (count == 0 || !Database::instance().linkRoundUps(m_roundUpPairs)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not save the transfer"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  %1 round-up(s) linked").arg(count));
    return true;
}

bool TransfersController::markRoundUps(int accountId)
{
    const QVector<int> found = m_foundRoundUps.value(accountId);
    if (found.isEmpty() || !Database::instance().markRoundUps(found)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not change the transaction"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  %1 round-up(s) marked").arg(found.size()));
    return true;
}

int TransfersController::exactCount() const
{
    return static_cast<int>(std::count_if(m_pairs.cbegin(), m_pairs.cend(),
                                          [](const TransferMatcher::Pair& pair) { return pair.gapCents == 0; }));
}

void TransfersController::begin()
{
    m_lastTransactionId = 0;
    m_lastOperationId = 0;
    for (const Data::Transaction& row : Database::instance().allTransactions()) {
        m_lastTransactionId = std::max(m_lastTransactionId, row.id);
    }
    for (const Data::AssetTrade& trade : Database::instance().allAssetTrades()) {
        m_lastOperationId = std::max(m_lastOperationId, trade.operation.id);
    }
}

bool TransfersController::propose()
{
    refresh();
    return !m_pairs.isEmpty() || !m_roundUpPairs.isEmpty();
}

bool TransfersController::confirmPair(const TransferMatcher::Pair& pair)
{
    return Database::instance().confirmTransfer(pair.from, pair.to);
}

bool TransfersController::confirm(int index)
{
    if (index < 0 || index >= m_pairs.size()) {
        return false;
    }
    if (!confirmPair(m_pairs.at(index))) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not save the transfer"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  Transfer confirmed"));
    return true;
}

bool TransfersController::refuse(int index)
{
    if (index < 0 || index >= m_pairs.size()) {
        return false;
    }
    const TransferMatcher::Pair pair = m_pairs.at(index);
    if (!Database::instance().refuseTransfer(pair.from, pair.to)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not save the answer"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  Not a transfer"));
    return true;
}

int TransfersController::confirmAll()
{
    int confirmed = 0;
    for (const TransferMatcher::Pair& pair : std::as_const(m_pairs)) {
        if (pair.gapCents == 0 && confirmPair(pair)) {
            ++confirmed;
        }
    }
    refresh();
    m_status.show(confirmed > 0 ? StatusMessage::Level::Success : StatusMessage::Level::Warning,
                  tr("%1  %2 transfer(s) confirmed").arg(confirmed > 0 ? QStringLiteral("✓") : QStringLiteral("⚠"))
                      .arg(confirmed));
    return confirmed;
}

bool TransfersController::markStartingBalance(int transferId)
{
    // A transfer with one side only has the id of its transaction.
    if (transferId <= 0 || !Database::instance().setStartingBalance(transferId, true)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not change the transaction"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  Starting balance"));
    return true;
}

bool TransfersController::cancelTransfer(int transferId)
{
    if (transferId <= 0) {
        return false;
    }
    const auto rows = Database::instance().allTransactions();
    const auto row = std::find_if(rows.cbegin(), rows.cend(),
                                  [transferId](const Data::Transaction& r) { return r.transferId == transferId; });
    if (row == rows.cend() || !Database::instance().setInternalTransfer(row->id, false)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not cancel the transfer"));
        return false;
    }
    refresh();
    m_status.show(StatusMessage::Level::Success, tr("✓  Transfer cancelled"));
    return true;
}
