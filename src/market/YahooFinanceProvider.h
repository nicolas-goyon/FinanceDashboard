#ifndef FINANCEDASHBOARD_MARKET_YAHOOFINANCEPROVIDER_H
#define FINANCEDASHBOARD_MARKET_YAHOOFINANCEPROVIDER_H

#include "market/MarketDataProvider.h"
#include "market/YahooFinance.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QUrl>

#include <functional>

class QNetworkReply;

// ── YahooFinanceProvider — MarketDataProvider for Yahoo Finance ─────────────
//
// The network calls of the market explorer (ARCHITECTURE.MD § Network rule):
// GET requests to query1.finance.yahoo.com only, with no cookie, no token
// and no data of the user. Yahoo sees the internet address of the computer,
// the texts that the user searches and the codes of the assets that the user
// opens or links to an investment asset. Nothing is sent before the user opens
// the explorer or the Investments page (it shows the euro rate). The codes of
// the linked assets are sent only on "Fill in the online prices".
//
// A cache in memory keeps each answer for kCacheSeconds: a return to a list
// or to an asset does not call Yahoo again. The cache is lost when the app
// closes.
class YahooFinanceProvider : public Market::MarketDataProvider
{
    Q_OBJECT

public:
    explicit YahooFinanceProvider(QObject* parent = nullptr);

    [[nodiscard]] QString sourceName() const override;
    [[nodiscard]] QVector<Market::ListInfo> lists(Market::AssetClass assetClass) const override;

    int requestList(const QString& listId, int start) override;
    int requestSearch(const QString& text) override;
    int requestSearchOf(const QString& text, Market::AssetClass assetClass) override;
    [[nodiscard]] Market::PriceUnit priceUnit(const QString& symbol) const override;
    int requestHistory(const QString& symbol, Market::Range range) override;
    int requestPrices(const QVector<Market::Quote>& quotes) override;
    int requestDayPrice(const QString& symbol, const QDate& date) override;
    int requestDayPrices(const QString& symbol, const QDate& from, const QDate& to) override;
    [[nodiscard]] QString rateSymbol(const QString& currency) const override;

    [[nodiscard]] QUrl assetPageUrl(const QString& symbol) const override;
    [[nodiscard]] QUrl historyPageUrl(const QString& symbol) const override;
    [[nodiscard]] QUrl listPageUrl(const QString& listId) const override;
    [[nodiscard]] QUrl assetClassPageUrl(Market::AssetClass assetClass) const override;
    [[nodiscard]] QUrl searchPageUrl(const QString& text) const override;

private:
    static constexpr int kCacheSeconds = 600;     // 10 minutes
    static constexpr int kMaxCacheEntries = 200;
    static constexpr int kTimeoutMs = 20000;      // 20 s with no data: the call fails
    static constexpr qint64 kMaxAnswerBytes = 8 * 1024 * 1024;
    static constexpr int kSearchCount = 10;
    static constexpr int kLookupCount = 25;

    // The answer of `url` (from the cache or from Yahoo): `done` gets the
    // body, or an empty body and a message for the user.
    using Done = std::function<void(const QByteArray& body, const QString& error)>;
    void get(const QUrl& url, Done done);
    void finish(QNetworkReply* reply, const QUrl& url, const Done& done);
    [[nodiscard]] QString errorText(QNetworkReply* reply, int status) const;
    // The prices of `quotes` (spark, kMaxSparkSymbols codes a call, from row
    // `from`), then quotesReady(). A failure of spark still gives the quotes,
    // without prices, when `keepWithoutPrices`.
    void addPricesThenEmit(int requestId, QVector<Market::Quote> quotes, int total, bool keepWithoutPrices,
                           qsizetype from = 0);

    // Puts the asset of Paris with the code `parisSymbol` first in the results
    // of a search, then addPricesThenEmit(). A failure still gives `quotes`.
    void addParisThenEmit(int requestId, const QVector<Market::Quote>& quotes, const QString& parisSymbol);

    // The rows of some metals, for one gram, with no price.
    [[nodiscard]] static QVector<Market::Quote> metalQuotes(const QVector<YahooFinance::MetalSymbol>& metals);
    [[nodiscard]] static QString metalName(YahooFinance::Metal metal);
    // The other markets of the asset of an ISIN, then addPricesThenEmit(). A
    // failure still gives `quotes`.
    void addMarketsThenEmit(int requestId, const QVector<Market::Quote>& quotes);
    // The full names of the rows of a lookup (a search of the same text), then
    // addPricesThenEmit() for their currency. A failure still gives `quotes`.
    void addNamesThenEmit(int requestId, const QVector<Market::Quote>& quotes, const QString& text);

    struct CacheEntry {
        QDateTime time;
        QByteArray body;
    };

    QNetworkAccessManager m_network;
    QHash<QString, CacheEntry> m_cache;
    int m_lastId = 0;
};

#endif // FINANCEDASHBOARD_MARKET_YAHOOFINANCEPROVIDER_H
