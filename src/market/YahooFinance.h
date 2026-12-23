#ifndef FINANCEDASHBOARD_MARKET_YAHOOFINANCE_H
#define FINANCEDASHBOARD_MARKET_YAHOOFINANCE_H

#include "market/MarketTypes.h"

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

#include <cstdint>

// ── YahooFinance — the addresses and the answers of Yahoo Finance ────────────
//
// The market explorer reads Yahoo Finance (decision of the maintainer,
// 2026-12-16): it covers Euronext (Paris, Amsterdam), XETRA and the US
// markets, with no key. Its API is not official: it can change without
// notice. This file has no network, so tests/market_test.cpp checks it with
// saved answers (tests/data/market/).
//
// The five addresses that the app reads (query1.finance.yahoo.com):
//   - v1/finance/search: the assets whose name or code matches a text (seven
//     at most, every market). No price.
//   - v1/finance/lookup: the assets of one kind whose name or code matches a
//     text, with prices. As many as asked, but the names are short.
//   - v1/finance/screener/predefined/saved: a list of Yahoo ("most active",
//     "day gainers"…), with prices and figures. Mostly US markets.
//   - v7/finance/spark: the last prices of up to 20 codes, with their
//     currency. The app uses it for its own lists (European ETFs, French
//     stocks, world indices) and for the prices of the results of a search.
//   - v8/finance/chart: the price history of one asset, and the price of an
//     asset or the rate of a currency ("EURUSD=X") on a date.
//
// The pages that the app opens in the browser of the user (finance.yahoo.com):
// the page of an asset, its history, and the page of a list or of a kind of
// asset.

namespace YahooFinance {

// The name of the source, as the pages show it.
inline constexpr const char* kSourceName = "Yahoo Finance";
// The most codes in one spark address.
inline constexpr int kMaxSparkSymbols = 20;
// The most rows of one screener answer.
inline constexpr int kScreenerPageSize = 100;

// A list of the explorer: a predefined screener of Yahoo, or a list of codes
// of the app (read with spark).
struct ListDefinition {
    QString id;                  // e.g. "most_actives", "eu_etfs"
    Market::AssetClass assetClass = Market::AssetClass::Other;
    bool screener = false;       // true: a Yahoo screener whose id is `id`
    QString pagePath;            // the page of the list on finance.yahoo.com, or empty
};

// One asset of a list of the app: its code, its name and its currency (spark
// gives neither the name nor the currency).
struct KnownSymbol {
    QString symbol;
    QString name;
    QString currency;
    QString exchange;
};

// Every list, in the order of the explorer.
[[nodiscard]] const QVector<ListDefinition>& lists();
// The lists of one kind of asset.
[[nodiscard]] QVector<ListDefinition> listsOf(Market::AssetClass assetClass);
// The list `id`; nullptr when there is none.
[[nodiscard]] const ListDefinition* findList(const QString& id);
// The codes of a list of the app (empty for a screener).
[[nodiscard]] QVector<KnownSymbol> knownSymbols(const QString& listId);

// ── Metals ───────────────────────────────────────────────────────────────────
// Yahoo gives the metals for one troy ounce, but brokers sell them by the gram.
// The app has its own codes for the price of one gram: the code of Yahoo with
// "/g" at the end ("PAXG-USD/g"). The addresses take the code of Yahoo, and
// the prices are divided by the grams of an ounce.
//
// Yahoo has no price of the metal itself for gold ("XAUEUR=X" does not exist):
//   - PAXG-USD: a token for one ounce of gold, near the price of the metal.
//   - GC=F, SI=F, PL=F, PA=F: futures, a little above the price of the metal.
enum class Metal : std::uint8_t { Gold, GoldFuture, Silver, Platinum, Palladium };
struct MetalSymbol {
    Metal metal;
    QString symbol;    // "PAXG-USD/g"
    QStringList words; // the searches that find it, in small letters
};
[[nodiscard]] const QVector<MetalSymbol>& metals();
// The metals that a search names ("Gold", "Or", "XAU", "silver bar"): a text of
// two words at most, so that "gold miners etf" stays a search of ETFs.
[[nodiscard]] QVector<MetalSymbol> metalsOf(const QString& text);
[[nodiscard]] Market::PriceUnit priceUnit(const QString& symbol);
// The code of Yahoo for a code of the app: "PAXG-USD" for "PAXG-USD/g".
[[nodiscard]] QString sourceSymbol(const QString& symbol);
// `price` of Yahoo for the unit of `symbol`.
[[nodiscard]] double unitPrice(double price, const QString& symbol);
// The same for each price of a history.
void toUnit(Market::History& history, const QString& symbol);

// ── Addresses ────────────────────────────────────────────────────────────────
[[nodiscard]] QUrl searchUrl(const QString& text, int count);
// A search of one kind of asset.
[[nodiscard]] QUrl lookupUrl(const QString& text, Market::AssetClass assetClass, int count);
// The text to search for `text`. The code of a broker with its market becomes
// the code of Yahoo: "AM-FP" gives "AM.PA". Every other text stays.
[[nodiscard]] QString searchText(const QString& text);
// "ORA.PA" for "ORA": a code with no market can be a code of Paris, and the
// search can leave it out (other markets have the same code). Empty when
// `text` is not a code with no market.
[[nodiscard]] QString parisSymbol(const QString& text);
// True for an ISIN ("IE00BKWQ0P07"). The search gives only one or two markets
// for an ISIN: a search of the name gives the others.
[[nodiscard]] bool isIsin(const QString& text);
// Adds to `quotes` the quotes of `found` that have the same name as the first
// one: the same asset on other markets.
void addSameName(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& found);
// Puts the quote `symbol` of `found` first in `quotes`. No change when `found`
// does not have it.
void putFirst(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& found, const QString& symbol);
[[nodiscard]] QUrl screenerUrl(const QString& screenerId, int start, int count);
[[nodiscard]] QUrl sparkUrl(const QStringList& symbols);
[[nodiscard]] QUrl chartUrl(const QString& symbol, Market::Range range);
// "1d", "1wk" or "1mo": the time between two points of a range (about 20 to
// 260 points, so that every point can have a tool tip).
[[nodiscard]] QString intervalOf(Market::Range range);

// The daily prices of the days before `date` and of `date` (kDayPriceSpan days),
// for parseDayPrice().
inline constexpr int kDayPriceSpan = 10;
[[nodiscard]] QUrl dayChartUrl(const QString& symbol, const QDate& date);
// The same for every day from `from` to `to`.
[[nodiscard]] QUrl daysChartUrl(const QString& symbol, const QDate& from, const QDate& to);
// "EURUSD=X": the units of a currency for 1 EUR.
[[nodiscard]] QString rateSymbol(const QString& currency);

// The pages for the browser of the user.
[[nodiscard]] QUrl quotePageUrl(const QString& symbol);
[[nodiscard]] QUrl historyPageUrl(const QString& symbol);
[[nodiscard]] QUrl listPageUrl(const QString& listId);
[[nodiscard]] QUrl assetClassPageUrl(Market::AssetClass assetClass);
// The search page of Yahoo for a text.
[[nodiscard]] QUrl searchPageUrl(const QString& text);

// ── Answers ──────────────────────────────────────────────────────────────────
// Each parser returns false and sets `error` when the answer is not the JSON
// that it expects. A field that is missing is NaN or empty, not an error.

// The class of a Yahoo "quoteType" (EQUITY, ETF, MUTUALFUND, INDEX,
// CRYPTOCURRENCY…).
[[nodiscard]] Market::AssetClass assetClassFromQuoteType(const QString& quoteType);

// The region of the market of a stock (models/AssetProfile.h), from the end of
// its code: ".PA" is France, no end is the United States. Empty for a market
// that the app does not know.
[[nodiscard]] QString regionOfStock(const QString& symbol);
// The key of models/AssetProfile.h for a sector of Yahoo ("Industrials"), or
// empty.
[[nodiscard]] QString sectorKey(const QString& sector);
[[nodiscard]] bool parseSearch(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error);
[[nodiscard]] bool parseLookup(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error);
// Gives to `quotes` the names and the markets of `named`, for the same codes:
// the names of parseLookup() are cut, those of parseSearch() are not.
void takeNames(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& named);
// `total`: the number of rows of the whole list (the answer has one page).
[[nodiscard]] bool parseScreener(const QByteArray& json, QVector<Market::Quote>& quotes, int& total, QString& error);
// Sets the price and the change of the day of the quotes whose code is in
// the answer. The other fields of the quotes stay.
[[nodiscard]] bool parseSpark(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error);
[[nodiscard]] bool parseChart(const QByteArray& json, Market::History& history, QString& error);
// The last price on or before `date`, in the days of the market of the asset
// (meta.gmtoffset). The price of the moment (meta.regularMarketPrice) counts for
// its own day. False when the answer has no such price.
[[nodiscard]] bool parseDayPrice(const QByteArray& json, const QDate& date, Market::DayPrice& price, QString& error);
// The daily prices up to `to`, for the unit of the code of Yahoo.
[[nodiscard]] bool parseDayPrices(const QByteArray& json, const QDate& to, Market::DayPrices& prices, QString& error);

} // namespace YahooFinance

#endif // FINANCEDASHBOARD_MARKET_YAHOOFINANCE_H
