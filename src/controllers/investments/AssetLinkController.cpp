#include "AssetLinkController.h"

#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "models/Investment.h"
#include "utils/Formatter.h"

#include <QDesktopServices>

#include <utility>

AssetLinkController::AssetLinkController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::quotesReady, this, &AssetLinkController::onQuotes);
    connect(&Market::provider(), &Market::MarketDataProvider::historyReady, this, &AssetLinkController::onHistory);
    connect(&Market::provider(), &Market::MarketDataProvider::dayPriceReady, this, &AssetLinkController::onDayPrice);
}

QString AssetLinkController::sourceName() const
{
    return Market::provider().sourceName();
}

void AssetLinkController::reset()
{
    m_searchId = 0;
    m_checkId = 0;
    m_priceRequests.clear();
    m_rateRequests.clear();
    m_searchRateRequests.clear();
    m_searchPerEuro.clear();
    m_quotes.clear();
    m_searched = false;
    m_ready = false;
    m_results.clear();
    m_chosen.clear();
    m_error.clear();
    emit changed();
}

QVariantList AssetLinkController::kinds() const
{
    using Market::AssetClass;
    QVariantList result{QVariantMap{{"value", QString()}, {"label", tr("All")}}};
    for (const AssetClass kind : {AssetClass::Etf, AssetClass::Stock, AssetClass::Fund, AssetClass::Crypto,
                                  AssetClass::Metal}) {
        result.append(QVariantMap{{"value", Market::assetClassKey(kind)}, {"label", MarketFormat::assetClassLabel(kind)}});
    }
    return result;
}

void AssetLinkController::search(const QString& text, const QString& kind, const QString& currency)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    reset();
    m_searchCurrency = currency;
    Market::AssetClass assetClass{};
    m_searchId = Market::assetClassFromKey(kind, assetClass)
        ? Market::provider().requestSearchOf(text.trimmed(), assetClass)
        : Market::provider().requestSearch(text.trimmed());
    emit changed();
}

void AssetLinkController::choose(int resultIndex)
{
    if (resultIndex < 0 || resultIndex >= m_results.size()) {
        return;
    }
    const QVariantMap result = m_results.at(resultIndex).toMap();
    m_error.clear();
    m_ready = false;
    m_chosen = {
        {"symbol", result.value(QStringLiteral("symbol"))},
        {"name", result.value(QStringLiteral("name"))},
        {"exchange", result.value(QStringLiteral("exchange"))},
        {"currency", QString()},
        {"priceText", QString()},
        {"sourcePriceText", QString()},
    };
    m_checkId = Market::provider().requestHistory(m_chosen.value(QStringLiteral("symbol")).toString(),
                                                  Market::Range::Month1);
    emit changed();
}

bool AssetLinkController::link(int assetId)
{
    if (!m_ready) {
        return false;
    }
    const Data::MarketLink link{m_chosen.value(QStringLiteral("symbol")).toString(),
                                m_chosen.value(QStringLiteral("name")).toString(),
                                m_chosen.value(QStringLiteral("currency")).toString()};
    const bool ok = Database::instance().setInvestmentAssetMarketLink(assetId, link);
    m_error = ok ? QString() : Database::instance().lastError();
    emit changed();
    return ok;
}

bool AssetLinkController::unlink(int assetId)
{
    const bool ok = Database::instance().setInvestmentAssetMarketLink(assetId, {});
    m_error = ok ? QString() : Database::instance().lastError();
    emit changed();
    return ok;
}

void AssetLinkController::fetchPrices(const QStringList& symbols, const QString& dateIso, const QString& currency)
{
    m_priceRequests.clear();
    m_rateRequests.clear();
    m_dayPrices.clear();
    m_perEuro.clear();
    m_error.clear();
    m_priceDate = QDate::fromString(dateIso.trimmed(), Qt::ISODate);
    m_priceCurrency = currency;
    if (!m_priceDate.isValid() || m_priceDate > QDate::currentDate()) {
        m_error = tr("Choose a valid date, today or before, to read the online prices.");
        emit changed();
        return;
    }
    QStringList unique = symbols;
    unique.removeDuplicates();
    for (const QString& symbol : std::as_const(unique)) {
        m_priceRequests.insert(Market::provider().requestDayPrice(symbol, m_priceDate), symbol);
    }
    emit changed();
}

void AssetLinkController::onDayPrice(int requestId, const Market::DayPrice& price, const QString& error)
{
    if (m_searchRateRequests.contains(requestId)) {
        const QString currency = m_searchRateRequests.take(requestId);
        // With no rate, the price stays in the currency of the source.
        if (error.isEmpty() && Market::hasValue(price.price)) {
            m_searchPerEuro.insert(currency, price.price);
            showSearchPrices();
            emit changed();
        }
        return;
    }
    if (m_priceRequests.contains(requestId)) {
        const QString symbol = m_priceRequests.take(requestId);
        if (error.isEmpty() && Market::hasValue(price.price) && !price.currency.isEmpty()) {
            m_dayPrices.insert(symbol, price);
        } else if (!error.isEmpty()) {
            m_error = error;
        }
        if (m_priceRequests.isEmpty()) {
            requestRates();
        }
        return;
    }
    if (m_rateRequests.contains(requestId)) {
        const QString currency = m_rateRequests.take(requestId);
        if (error.isEmpty() && Market::hasValue(price.price)) {
            m_perEuro.insert(currency, price.price);
        } else if (!error.isEmpty()) {
            m_error = error;
        }
        if (m_rateRequests.isEmpty()) {
            finishPrices();
        }
    }
}

void AssetLinkController::requestRates()
{
    QStringList needed;
    for (const Market::DayPrice& price : std::as_const(m_dayPrices)) {
        needed.append(CurrencyConversion::ratesNeeded(price.currency, m_priceCurrency));
    }
    needed.removeDuplicates();
    if (needed.isEmpty()) {
        finishPrices();
        return;
    }
    for (const QString& currency : std::as_const(needed)) {
        m_rateRequests.insert(
            Market::provider().requestDayPrice(Market::provider().rateSymbol(currency), m_priceDate), currency);
    }
    emit changed();
}

void AssetLinkController::finishPrices()
{
    QVariantMap prices;
    for (auto it = m_dayPrices.cbegin(); it != m_dayPrices.cend(); ++it) {
        const Market::DayPrice& day = it.value();
        const double converted = CurrencyConversion::convert(day.price, day.currency, m_priceCurrency, m_perEuro);
        if (!Market::hasValue(converted)) {
            continue;
        }
        QStringList detail{MarketFormat::price(day.price, day.currency)};
        const QString unit = MarketFormat::priceUnit(Market::provider().priceUnit(it.key()));
        if (!unit.isEmpty()) {
            detail.first() += QLatin1Char(' ') + unit;
        }
        for (const QString& currency : CurrencyConversion::ratesNeeded(day.currency, m_priceCurrency)) {
            detail.append(MarketFormat::euroRate(m_perEuro.value(currency), currency));
        }
        detail.append(Fmt::dateOrDash(day.date));
        prices.insert(it.key(), QVariantMap{{"price", converted}, {"detail", detail.join(QStringLiteral(" · "))}});
    }
    emit changed();
    emit pricesReady(prices);
}

void AssetLinkController::openAssetPage(const QString& symbol) const
{
    if (!symbol.isEmpty()) {
        QDesktopServices::openUrl(Market::provider().assetPageUrl(symbol));
    }
}

void AssetLinkController::onQuotes(int requestId, const QVector<Market::Quote>& quotes, int /*total*/,
                                   const QString& error)
{
    if (requestId != m_searchId) {
        return;
    }
    m_searchId = 0;
    m_error = error;
    m_searched = error.isEmpty();
    QStringList currencies;
    for (const Market::Quote& quote : quotes) {
        if (quote.assetClass == Market::AssetClass::Index) {
            continue;
        }
        m_quotes.append(quote);
        if (Market::hasValue(quote.price)) {
            currencies.append(quote.currency);
        }
    }
    showSearchPrices();
    requestSearchRates(currencies);
    emit changed();
}

void AssetLinkController::requestSearchRates(const QStringList& currencies)
{
    if (m_searchCurrency.isEmpty()) {
        return;
    }
    QStringList needed;
    for (const QString& currency : currencies) {
        if (!currency.isEmpty()) {
            needed.append(CurrencyConversion::ratesNeeded(currency, m_searchCurrency));
        }
    }
    needed.removeDuplicates();
    const QStringList asked = m_searchRateRequests.values();
    for (const QString& currency : std::as_const(needed)) {
        if (!m_searchPerEuro.contains(currency) && !asked.contains(currency)) {
            m_searchRateRequests.insert(Market::provider().requestDayPrice(Market::provider().rateSymbol(currency),
                                                                           QDate::currentDate()),
                                        currency);
        }
    }
}

void AssetLinkController::showSearchPrices()
{
    m_results.clear();
    for (const Market::Quote& quote : std::as_const(m_quotes)) {
        QVariantMap row{
            {"symbol", quote.symbol},
            {"name", quote.name},
            {"kindLabel", MarketFormat::assetClassLabel(quote.assetClass)},
            {"exchange", quote.exchange},
            {"unitText", MarketFormat::priceUnit(Market::provider().priceUnit(quote.symbol))},
        };
        setPrice(row, quote.price, quote.currency);
        m_results.append(row);
    }
    if (m_ready) {
        setPrice(m_chosen, m_chosenPrice, m_chosen.value(QStringLiteral("currency")).toString());
    }
}

void AssetLinkController::setPrice(QVariantMap& row, double price, const QString& currency) const
{
    const QString source = MarketFormat::price(price, currency);
    const double converted = m_searchCurrency.isEmpty() || currency.isEmpty() || currency == m_searchCurrency
        ? Market::kNoValue
        : CurrencyConversion::convert(price, currency, m_searchCurrency, m_searchPerEuro);
    const bool other = Market::hasValue(converted);
    row.insert(QStringLiteral("priceText"), other ? MarketFormat::price(converted, m_searchCurrency) : source);
    row.insert(QStringLiteral("sourcePriceText"), other ? source : QString());
}

void AssetLinkController::onHistory(int requestId, const Market::History& history, const QString& error)
{
    if (requestId != m_checkId) {
        return;
    }
    m_checkId = 0;
    m_error = error;
    if (error.isEmpty() && history.currency.isEmpty()) {
        m_error = tr("The source gives no currency for this asset, so it cannot be linked.");
    }
    if (m_error.isEmpty()) {
        // The name of a search can be cut.
        if (!history.name.isEmpty()) {
            m_chosen.insert(QStringLiteral("name"), history.name);
        }
        m_chosen.insert(QStringLiteral("currency"), history.currency);
        m_chosenPrice = history.price;
        m_ready = true;
        showSearchPrices();
        requestSearchRates({history.currency});
    }
    emit changed();
}
