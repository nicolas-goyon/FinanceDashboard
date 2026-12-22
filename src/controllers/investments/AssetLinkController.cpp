#include "AssetLinkController.h"

#include "db/Database.h"
#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "models/Investment.h"

#include <QDesktopServices>

AssetLinkController::AssetLinkController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::quotesReady, this, &AssetLinkController::onQuotes);
    connect(&Market::provider(), &Market::MarketDataProvider::historyReady, this, &AssetLinkController::onHistory);
}

QString AssetLinkController::sourceName() const
{
    return Market::provider().sourceName();
}

void AssetLinkController::reset()
{
    m_searchId = 0;
    m_checkId = 0;
    m_pricesId = 0;
    m_searched = false;
    m_ready = false;
    m_results.clear();
    m_chosen.clear();
    m_error.clear();
    emit changed();
}

void AssetLinkController::search(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    reset();
    m_searchId = Market::provider().requestSearch(text.trimmed());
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

void AssetLinkController::fetchPrices(const QStringList& symbols)
{
    QVector<Market::Quote> quotes;
    for (const QString& symbol : symbols) {
        Market::Quote quote;
        quote.symbol = symbol;
        quotes.append(quote);
    }
    m_pricesId = Market::provider().requestPrices(quotes);
    emit changed();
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
    if (requestId == m_pricesId) {
        m_pricesId = 0;
        QVariantMap prices;
        for (const Market::Quote& quote : quotes) {
            if (Market::hasValue(quote.price)) {
                prices.insert(quote.symbol, quote.price);
            }
        }
        emit changed();
        emit pricesReady(prices);
        return;
    }
    if (requestId != m_searchId) {
        return;
    }
    m_searchId = 0;
    m_error = error;
    m_searched = error.isEmpty();
    for (const Market::Quote& quote : quotes) {
        if (quote.assetClass == Market::AssetClass::Index) {
            continue;
        }
        m_results.append(QVariantMap{
            {"symbol", quote.symbol},
            {"name", quote.name},
            {"kindLabel", MarketFormat::assetClassLabel(quote.assetClass)},
            {"exchange", quote.exchange},
            {"priceText", MarketFormat::price(quote.price, quote.currency)},
        });
    }
    emit changed();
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
        m_chosen.insert(QStringLiteral("currency"), history.currency);
        m_chosen.insert(QStringLiteral("priceText"), MarketFormat::price(history.price, history.currency));
        m_ready = true;
    }
    emit changed();
}
