#ifndef FINANCEDASHBOARD_MARKET_MARKETTYPES_H
#define FINANCEDASHBOARD_MARKET_MARKETTYPES_H

#include "models/Investment.h"

#include <QDate>
#include <QString>
#include <QVector>
#include <QtTypes>

#include <cmath>
#include <cstdint>
#include <limits>

// ── Market data types ────────────────────────────────────────────────────────
//
// The data of the market explorer (Investments → Explore the markets): the
// quotes of a list or of a search, and the price history of one asset. The
// provider (market/MarketDataProvider.h) fills them. The database of the user
// keeps only the link of an investment asset (Data::MarketLink).
//
// A number that the provider does not give is NaN (Market::kNoValue): the
// controllers show "—" for it, and a filter on it leaves the row out.

namespace Market {

inline constexpr double kNoValue = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] inline bool hasValue(double value)
{
    return std::isfinite(value);
}

// The kinds of assets of the explorer. The order is the order of the tabs.
enum class AssetClass : std::uint8_t {
    Stock,  // a share of a company (Yahoo: EQUITY)
    Etf,    // an exchange-traded fund (ETF)
    Fund,   // a mutual fund (MUTUALFUND)
    Index,  // a stock market index (INDEX): no unit to buy, a reference
    Crypto, // a cryptocurrency (CRYPTOCURRENCY)
    Metal,  // a precious metal, with a price for one gram
    Other,  // anything else (futures, currencies…)
};

// "stock", "etf", "fund", "index", "crypto", "metal", "other": the text of a class in
// QML and in the watchlist.
[[nodiscard]] QString assetClassKey(AssetClass assetClass);
// False when `key` is not one of the texts above.
[[nodiscard]] bool assetClassFromKey(const QString& key, AssetClass& assetClass);

// What one price buys: a unit of the asset (a share, a coin), or a weight of
// metal. A price for one ounce must not go on an asset held in grams.
enum class PriceUnit : std::uint8_t { One, Gram, Ounce };

// One asset in a list or in the results of a search.
struct Quote {
    QString symbol;        // the code of the provider, e.g. "CW8.PA"
    QString name;          // the long name, else the short name
    AssetClass assetClass = AssetClass::Other;
    QString exchange;      // the name of the market, e.g. "Paris", "XETRA"
    QString currency;      // e.g. "EUR"; empty when unknown
    // The keys of models/AssetProfile.h that the search of the source gives:
    // empty when unknown. The region comes from the market of the stock, so it
    // is a proposal: a company can have its shares in another country.
    QString region;
    QString sector;
    double price = kNoValue;           // the last price
    double changePercent = kNoValue;   // the change of the day, in %
    double volume = kNoValue;          // the units traded today
    double marketCap = kNoValue;       // in `currency`
    double fiftyTwoWeekChangePercent = kNoValue; // the change over 52 weeks, in %
    double fiftyTwoWeekLow = kNoValue;
    double fiftyTwoWeekHigh = kNoValue;
    double trailingPe = kNoValue;      // price / earnings (stocks)
    double dividendYield = kNoValue;   // in %
    double expenseRatio = kNoValue;    // the yearly fees of a fund or an ETF, in %
    double netAssets = kNoValue;       // the assets of a fund or an ETF, in `currency`
    double ytdReturn = kNoValue;       // the return since the 1st of January, in %
};

// The ranges of the price chart of an asset.
enum class Range : std::uint8_t { YearToDate, Month1, Month3, Month6, Year1, Year5, Max };

// "ytd", "1mo", "3mo", "6mo", "1y", "5y", "max": the text of a range in QML.
[[nodiscard]] QString rangeKey(Range range);
[[nodiscard]] bool rangeFromKey(const QString& key, Range& range);

// The price history of one asset.
struct History {
    QString symbol;
    QString name;
    QString exchange;
    QString currency;
    AssetClass assetClass = AssetClass::Other;
    double price = kNoValue;            // the last price
    double previousClose = kNoValue;    // the close before the first point of the range
    double fiftyTwoWeekLow = kNoValue;
    double fiftyTwoWeekHigh = kNoValue;
    QString interval;                   // "1d", "1wk" or "1mo": the time between two points
    QVector<qint64> times;              // the date of each point, in ms since 1970 (UTC)
    QVector<double> closes;             // the close of each point; same size as `times`
};

// The daily prices of an asset, or the rates of a currency, oldest first.
struct DayPrices {
    QString symbol;
    QString currency;
    QVector<Data::DatedPrice> prices;
};

// The price of an asset on a date, or the rate of a currency.
struct DayPrice {
    QString symbol;
    QString currency;        // as the source writes it ("EUR", "GBp")
    double price = kNoValue; // the last price of `date`
    // The day of the price: the date asked, or the last day before it with a
    // price (a weekend, a holiday). Not valid when there is no price.
    QDate date;
};

} // namespace Market

#endif // FINANCEDASHBOARD_MARKET_MARKETTYPES_H
