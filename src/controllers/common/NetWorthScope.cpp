#include "controllers/common/NetWorthScope.h"

#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketFormat.h"
#include "market/MarketTypes.h"
#include "market/SavedRates.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QCoreApplication>
#include <QHash>
#include <QStringList>

#include <algorithm>
#include <iterator>

namespace NetWorthScope {

namespace {

QString codeOf(Fmt::Currency currency)
{
    return currency == Fmt::Currency::USD ? QStringLiteral("USD") : QStringLiteral("EUR");
}

// One unit of `currency` in the main currency; NaN when a rate is missing.
double rateOf(Fmt::Currency currency)
{
    const QString from = codeOf(currency);
    const QString to = codeOf(Fmt::currency());
    return CurrencyConversion::convert(1.0, from, to,
                                       SavedRates::perEuro(CurrencyConversion::ratesNeeded(from, to)));
}

} // namespace

NetWorthCalc::AccountHistory ScopeAccount::ownHistory() const
{
    NetWorthCalc::AccountHistory own = history;
    own.rate = 1.0;
    return own;
}

Group groupOf(const Data::Account& account)
{
    if (Data::isInvestment(account)) {
        return Group::Investments;
    }
    return Data::isSavings(account) ? Group::Savings : Group::DayToDay;
}

QVector<ScopeAccount> load(bool all)
{
    Database& db = Database::instance();
    QVector<ScopeAccount> result;
    QHash<int, qsizetype> indexOf;
    QHash<int, double> rates; // by Fmt::Currency
    for (const Data::Account& account : db.loadAccounts()) {
        if (!all && !account.inNetWorth) {
            continue;
        }
        ScopeAccount scoped;
        scoped.account = account;
        scoped.group = groupOf(account);
        scoped.history.accountId = account.id;
        const Fmt::Currency currency = Fmt::currencyFromCode(account.currency);
        if (!rates.contains(static_cast<int>(currency))) {
            rates.insert(static_cast<int>(currency), rateOf(currency));
        }
        const double rate = rates.value(static_cast<int>(currency));
        scoped.hasRate = Market::hasValue(rate);
        scoped.history.rate = scoped.hasRate ? rate : 1.0;
        scoped.history.checkpoints = db.loadBalanceCheckpoints(account.id);
        scoped.history.assets = db.loadInvestmentAssets(account.id);
        indexOf.insert(account.id, result.size());
        result.append(scoped);
    }
    for (const Data::Transaction& row : db.allTransactions()) {
        const auto found = indexOf.constFind(row.accountId);
        if (found != indexOf.cend()) {
            result[*found].history.rows.append(row);
        }
    }
    return result;
}

QVector<ScopeAccount> counted(const QVector<ScopeAccount>& accounts)
{
    QVector<ScopeAccount> result;
    std::copy_if(accounts.cbegin(), accounts.cend(), std::back_inserter(result),
                 [](const ScopeAccount& account) { return account.hasRate; });
    return result;
}

QVector<Data::Transaction> convertedRows(const ScopeAccount& account)
{
    QVector<Data::Transaction> rows = account.history.rows;
    if (account.history.rate != 1.0) {
        for (Data::Transaction& row : rows) {
            row.credit = Money::roundToCents(row.credit * account.history.rate);
            row.debit = Money::roundToCents(row.debit * account.history.rate);
        }
    }
    return rows;
}

QVariantMap note(const QVector<ScopeAccount>& accounts)
{
    QStringList left;
    QStringList kept;
    for (const ScopeAccount& account : accounts) {
        if (!account.hasRate) {
            left.append(account.account.name);
        } else if (Fmt::currencyFromCode(account.account.currency) != Fmt::currency()) {
            kept.append(account.account.name);
        }
    }
    QString text;
    if (!left.isEmpty()) {
        text = QCoreApplication::translate("NetWorthScope",
                                           "Not counted in the totals: %1. The app has no exchange rate for this currency "
                                           "yet. Open the Investments page once to read it.")
                   .arg(left.join(QStringLiteral(", ")));
    } else if (!kept.isEmpty()) {
        const SavedRates::Rate usd = SavedRates::rate(QStringLiteral("USD"));
        text = QCoreApplication::translate("NetWorthScope", "Converted in the totals: %1. Rate: %2, of %3.")
                   .arg(kept.join(QStringLiteral(", ")), MarketFormat::euroRate(usd.perEuro, QStringLiteral("USD")),
                        Fmt::dateOrDash(usd.date));
    }
    return {{"text", text}, {"warning", !left.isEmpty()}};
}

QVector<NetWorthCalc::AccountHistory> histories(const QVector<ScopeAccount>& accounts)
{
    QVector<NetWorthCalc::AccountHistory> result;
    result.reserve(accounts.size());
    for (const ScopeAccount& account : accounts) {
        result.append(account.history);
    }
    return result;
}

} // namespace NetWorthScope
