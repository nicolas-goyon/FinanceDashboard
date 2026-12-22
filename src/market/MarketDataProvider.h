#ifndef FINANCEDASHBOARD_MARKET_MARKETDATAPROVIDER_H
#define FINANCEDASHBOARD_MARKET_MARKETDATAPROVIDER_H

#include "market/MarketTypes.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

// ── MarketDataProvider — the source of the market explorer ───────────────────
//
// The controllers of the explorer (src/controllers/market/) know only this
// interface. YahooFinanceProvider is the only implementation (decision of
// 2026-12-16). To change the source: write another implementation and return
// it from Market::provider().
//
// Each request returns an id at once. The answer comes later with a signal
// that has the same id, also when it comes from the cache. An id is never 0.

namespace Market {

// A list of the explorer ("most active", "European ETFs"…).
struct ListInfo {
    QString id;
    AssetClass assetClass = AssetClass::Other;
    // True when the source gives the list in pages (more rows on request).
    bool paged = false;
};

class MarketDataProvider : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // The name of the source, for the pages ("Yahoo Finance").
    [[nodiscard]] virtual QString sourceName() const = 0;
    // The lists of a kind of asset, in the order of the explorer.
    [[nodiscard]] virtual QVector<ListInfo> lists(AssetClass assetClass) const = 0;

    // The rows of a list from row `start` (0 for the first page).
    virtual int requestList(const QString& listId, int start) = 0;
    // The assets whose name or code matches `text`.
    virtual int requestSearch(const QString& text) = 0;
    // The same for one kind of asset. The answer can have more rows.
    virtual int requestSearchOf(const QString& text, AssetClass assetClass) = 0;
    // What one price of the asset `symbol` buys.
    [[nodiscard]] virtual PriceUnit priceUnit(const QString& symbol) const = 0;
    // The price history of an asset.
    virtual int requestHistory(const QString& symbol, Range range) = 0;
    // The last prices of assets that the app knows (the watchlist): the
    // answer is `quotes` with their price and change of the day.
    virtual int requestPrices(const QVector<Quote>& quotes) = 0;

    // The price of an asset on a date, or on the last day before it that has
    // one (some days at most). The answer is dayPriceReady().
    virtual int requestDayPrice(const QString& symbol, const QDate& date) = 0;
    // The daily prices from `from` to `to`, and the last one before `from`
    // when that day has none. The answer is dayPricesReady().
    virtual int requestDayPrices(const QString& symbol, const QDate& from, const QDate& to) = 0;
    // The code of an exchange rate, for requestDayPrice(): the units of
    // `currency` for 1 EUR.
    [[nodiscard]] virtual QString rateSymbol(const QString& currency) const = 0;

    // The pages of the source, for the browser of the user.
    [[nodiscard]] virtual QUrl assetPageUrl(const QString& symbol) const = 0;
    [[nodiscard]] virtual QUrl historyPageUrl(const QString& symbol) const = 0;
    [[nodiscard]] virtual QUrl listPageUrl(const QString& listId) const = 0;
    [[nodiscard]] virtual QUrl assetClassPageUrl(AssetClass assetClass) const = 0;
    [[nodiscard]] virtual QUrl searchPageUrl(const QString& text) const = 0;

signals:
    // `total`: the rows of the whole list (more than quotes.size() when the
    // list has more pages). `error`: empty, or a message for the user.
    void quotesReady(int requestId, const QVector<Market::Quote>& quotes, int total, const QString& error);
    void historyReady(int requestId, const Market::History& history, const QString& error);
    void dayPriceReady(int requestId, const Market::DayPrice& price, const QString& error);
    void dayPricesReady(int requestId, const Market::DayPrices& prices, const QString& error);
};

// The source of the app. Created at the first call, with the application as
// its parent.
[[nodiscard]] MarketDataProvider& provider();

} // namespace Market

#endif // FINANCEDASHBOARD_MARKET_MARKETDATAPROVIDER_H
