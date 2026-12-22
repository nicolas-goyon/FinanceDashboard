#include "OnlineHistoryController.h"

#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "models/Account.h"
#include "utils/Formatter.h"

#include <algorithm>
#include <optional>
#include <utility>

OnlineHistoryController::OnlineHistoryController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this, &OnlineHistoryController::onDayPrices);
}

QString OnlineHistoryController::sourceName() const
{
    return Market::provider().sourceName();
}

void OnlineHistoryController::refresh()
{
    m_assets.clear();
    m_priceRequests.clear();
    m_rateRequests.clear();
    m_prices.clear();
    m_errors.clear();
    m_rates.clear();

    const Database& db = Database::instance();
    QHash<QString, QDate> firstDates; // by code: two accounts can hold one asset
    for (const Data::Account& account : db.loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        const QString currency = Fmt::currencyFromCode(account.currency) == Fmt::Currency::USD ? QStringLiteral("USD")
                                                                                               : QStringLiteral("EUR");
        for (const Data::InvestmentAsset& asset : db.loadInvestmentAssets(account.id)) {
            const QDate from = InvestmentCalc::firstDate({asset});
            if (!asset.market.isSet() || !from.isValid() || from > QDate::currentDate()) {
                continue;
            }
            m_assets.append({asset, currency, from});
            QDate& first = firstDates[asset.market.symbol];
            first = first.isValid() ? std::min(first, from) : from;
        }
    }
    if (m_assets.isEmpty()) {
        m_warnings.clear();
        emit changed();
        return;
    }
    for (auto it = firstDates.cbegin(); it != firstDates.cend(); ++it) {
        m_priceRequests.insert(Market::provider().requestDayPrices(it.key(), it.value(), QDate::currentDate()), it.key());
    }
    emit changed();
}

void OnlineHistoryController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (m_priceRequests.contains(requestId)) {
        const QString symbol = m_priceRequests.take(requestId);
        if (error.isEmpty()) {
            m_prices.insert(symbol, prices);
        } else {
            m_errors.insert(symbol, error);
        }
        if (m_priceRequests.isEmpty()) {
            requestRates();
        }
        return;
    }
    if (m_rateRequests.contains(requestId)) {
        const QString currency = m_rateRequests.take(requestId);
        if (error.isEmpty()) {
            m_rates.insert(currency, prices);
        }
        if (m_rateRequests.isEmpty()) {
            finish();
        }
    }
}

void OnlineHistoryController::requestRates()
{
    QHash<QString, QDate> needed; // currency → first date
    for (const LinkedAsset& linked : std::as_const(m_assets)) {
        const QString currency = m_prices.value(linked.asset.market.symbol).currency;
        if (currency.isEmpty()) {
            continue;
        }
        for (const QString& rate : CurrencyConversion::ratesNeeded(currency, linked.currency)) {
            QDate& first = needed[rate];
            first = first.isValid() ? std::min(first, linked.from) : linked.from;
        }
    }
    if (needed.isEmpty()) {
        finish();
        return;
    }
    for (auto it = needed.cbegin(); it != needed.cend(); ++it) {
        m_rateRequests.insert(Market::provider().requestDayPrices(Market::provider().rateSymbol(it.key()), it.value(),
                                                                  QDate::currentDate()),
                              it.key());
    }
    emit changed();
}

void OnlineHistoryController::finish()
{
    m_warnings.clear();
    bool saved = false;
    for (const LinkedAsset& linked : std::as_const(m_assets)) {
        saved = save(linked) || saved;
    }
    emit changed();
    if (saved) {
        emit updated();
    }
}

bool OnlineHistoryController::save(const LinkedAsset& linked)
{
    const Data::InvestmentAsset& asset = linked.asset;
    const QString symbol = asset.market.symbol;
    if (m_errors.contains(symbol)) {
        m_warnings.append(tr("%1: %2").arg(asset.name, m_errors.value(symbol)));
        return false;
    }
    const Market::DayPrices source = m_prices.value(symbol);
    const QStringList currencies = CurrencyConversion::ratesNeeded(source.currency, linked.currency);
    QVector<Data::DatedPrice> prices;
    for (const Data::DatedPrice& day : source.prices) {
        QHash<QString, double> perEuro;
        for (const QString& currency : currencies) {
            // The last rate on or before the day: the markets do not close on
            // the same days.
            if (const auto rate = InvestmentCalc::priceOn(m_rates.value(currency).prices, day.date)) {
                perEuro.insert(currency, rate->price);
            }
        }
        const double price = CurrencyConversion::convert(day.price, source.currency, linked.currency, perEuro);
        if (Market::hasValue(price) && InvestmentCalc::isValidPrice(price)) {
            prices.append({day.date, InvestmentCalc::roundPrice(price)});
        }
    }
    if (prices.isEmpty()) {
        m_warnings.append(tr("%1: no online price in the currency of the account.").arg(asset.name));
        return false;
    }
    if (const std::optional<InvestmentCalc::PriceGap> gap = InvestmentCalc::farFromOnline(asset.operations, prices)) {
        m_warnings.append(tr("%1: you entered a price of %2 on %3, but the online price was %4. Its online prices are not "
                             "used. Check the link, the date, or a split of the asset.")
                              .arg(asset.name, MarketFormat::price(gap->entered, linked.currency),
                                   Fmt::dateOrDash(gap->date), MarketFormat::price(gap->online, linked.currency)));
        prices.clear();
    }
    if (prices == asset.onlinePrices) {
        return false;
    }
    return Database::instance().setAssetOnlinePrices(asset.id, symbol, prices);
}
