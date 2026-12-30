// market_test — the market explorer with no network.
//
//   YahooFinance: the addresses that the app calls and the pages that it
//         opens, and the answers of Yahoo Finance saved in tests/data/market/
//         (search, screener, spark, chart, an unknown code). A field that is
//         missing is NaN, a day with no trade has no point.
//   MarketStats: the change over a range, the highest and the lowest close,
//         the largest fall from a peak and the yearly volatility.
//   Market keys: the texts of the kinds of asset and of the ranges.

#include "market/MarketStats.h"
#include "market/MarketTypes.h"
#include "market/YahooFinance.h"

#include <QFile>
#include <QTest>
#include <QUrlQuery>

#include <cmath>

class MarketTest : public QObject
{
    Q_OBJECT

private:
    static QByteArray readData(const char* name)
    {
        QFile file(QFINDTESTDATA(QStringLiteral("data/market/%1").arg(QLatin1String(name))));
        if (!file.open(QIODevice::ReadOnly)) {
            qFatal("tests/data/market/%s is missing", name);
        }
        return file.readAll();
    }

private slots:
    void keys()
    {
        for (const auto assetClass : {Market::AssetClass::Stock, Market::AssetClass::Etf, Market::AssetClass::Fund,
                                      Market::AssetClass::Index, Market::AssetClass::Crypto, Market::AssetClass::Other}) {
            Market::AssetClass back = Market::AssetClass::Other;
            QVERIFY(Market::assetClassFromKey(Market::assetClassKey(assetClass), back));
            QCOMPARE(back, assetClass);
        }
        Market::Range range = Market::Range::Max;
        QVERIFY(Market::rangeFromKey(QStringLiteral("6mo"), range));
        QCOMPARE(range, Market::Range::Month6);
        QVERIFY(!Market::rangeFromKey(QStringLiteral("2y"), range));
        QCOMPARE(Market::rangeKey(Market::Range::Year5), QStringLiteral("5y"));
        QCOMPARE(Market::rangeKey(Market::Range::YearToDate), QStringLiteral("ytd"));
        QCOMPARE(YahooFinance::intervalOf(Market::Range::YearToDate), QStringLiteral("1d"));
    }

    void urls()
    {
        const QUrl search = YahooFinance::searchUrl(QStringLiteral(" msci world "), 10);
        QCOMPARE(search.host(), QStringLiteral("query1.finance.yahoo.com"));
        QCOMPARE(search.path(), QStringLiteral("/v1/finance/search"));
        QCOMPARE(QUrlQuery(search).queryItemValue(QStringLiteral("q")), QStringLiteral("msci world"));
        QCOMPARE(QUrlQuery(search).queryItemValue(QStringLiteral("newsCount")), QStringLiteral("0"));

        const QUrl screener = YahooFinance::screenerUrl(QStringLiteral("most_actives_etfs"), 100, 100);
        QCOMPARE(QUrlQuery(screener).queryItemValue(QStringLiteral("scrIds")), QStringLiteral("most_actives_etfs"));
        QCOMPARE(QUrlQuery(screener).queryItemValue(QStringLiteral("start")), QStringLiteral("100"));

        // The code of an index starts with "^": one encoded segment of the path.
        const QUrl chart = YahooFinance::chartUrl(QStringLiteral("^FCHI"), Market::Range::Year5);
        QVERIFY(chart.toString(QUrl::FullyEncoded).contains(QStringLiteral("/v8/finance/chart/%5EFCHI?")));
        QCOMPARE(QUrlQuery(chart).queryItemValue(QStringLiteral("interval")), QStringLiteral("1wk"));
        QCOMPARE(QUrlQuery(chart).queryItemValue(QStringLiteral("range")), QStringLiteral("5y"));
        QCOMPARE(YahooFinance::intervalOf(Market::Range::Year1), QStringLiteral("1d"));
        QCOMPARE(YahooFinance::intervalOf(Market::Range::Max), QStringLiteral("1mo"));

        // At most 20 codes in one spark call.
        QStringList many;
        for (int i = 0; i < 25; ++i) {
            many.append(QStringLiteral("S%1").arg(i));
        }
        const QString symbols = QUrlQuery(YahooFinance::sparkUrl(many)).queryItemValue(QStringLiteral("symbols"));
        QCOMPARE(symbols.split(QLatin1Char(',')).size(), YahooFinance::kMaxSparkSymbols);

        QCOMPARE(YahooFinance::quotePageUrl(QStringLiteral("CW8.PA")).toString(),
                 QStringLiteral("https://finance.yahoo.com/quote/CW8.PA/"));
        QCOMPARE(YahooFinance::historyPageUrl(QStringLiteral("CW8.PA")).toString(),
                 QStringLiteral("https://finance.yahoo.com/quote/CW8.PA/history/"));
        QCOMPARE(YahooFinance::listPageUrl(QStringLiteral("day_gainers")).toString(),
                 QStringLiteral("https://finance.yahoo.com/markets/stocks/gainers/"));
        // A list with no page of its own opens the page of its kind of asset.
        QCOMPARE(YahooFinance::listPageUrl(QStringLiteral("eu_etfs")),
                 YahooFinance::assetClassPageUrl(Market::AssetClass::Etf));
    }

    void lists()
    {
        // Every kind of asset of the tabs has a list, and every list of the app
        // has codes, at most one spark call.
        for (const auto assetClass : {Market::AssetClass::Stock, Market::AssetClass::Etf, Market::AssetClass::Fund,
                                      Market::AssetClass::Index, Market::AssetClass::Crypto}) {
            QVERIFY(!YahooFinance::listsOf(assetClass).isEmpty());
        }
        for (const YahooFinance::ListDefinition& list : YahooFinance::lists()) {
            if (!list.screener) {
                const auto symbols = YahooFinance::knownSymbols(list.id);
                QVERIFY2(!symbols.isEmpty(), qPrintable(list.id));
                QVERIFY(symbols.size() <= YahooFinance::kMaxSparkSymbols);
            }
        }
        QVERIFY(YahooFinance::findList(QStringLiteral("nothing")) == nullptr);
    }

    void parseSearch()
    {
        QVector<Market::Quote> quotes;
        QString error;
        QVERIFY(YahooFinance::parseSearch(readData("search_msci.json"), quotes, error));
        // The entry with no code is left out.
        QCOMPARE(quotes.size(), 3);
        QCOMPARE(quotes.at(0).symbol, QStringLiteral("IWDA.AS"));
        QCOMPARE(quotes.at(0).name, QStringLiteral("iShares Core MSCI World UCITS ETF USD (Acc)"));
        QCOMPARE(quotes.at(0).assetClass, Market::AssetClass::Etf);
        QCOMPARE(quotes.at(0).exchange, QStringLiteral("Amsterdam"));
        QCOMPARE(quotes.at(1).assetClass, Market::AssetClass::Index);
        // No long name: the short name.
        QCOMPARE(quotes.at(2).name, QStringLiteral("LVMH"));
        QCOMPARE(quotes.at(2).assetClass, Market::AssetClass::Stock);
        QVERIFY(!Market::hasValue(quotes.at(2).price));

        QVERIFY(!YahooFinance::parseSearch(QByteArray("<html>"), quotes, error));
        QVERIFY(!error.isEmpty());
    }

    void profileOfAStock()
    {
        QCOMPARE(YahooFinance::regionOfStock(QStringLiteral("AM.PA")), QStringLiteral("france"));
        QCOMPARE(YahooFinance::regionOfStock(QStringLiteral("NESN.SW")), QStringLiteral("europe"));
        QCOMPARE(YahooFinance::regionOfStock(QStringLiteral("PYPL")), QStringLiteral("united_states"));
        QVERIFY(YahooFinance::regionOfStock(QStringLiteral("AB.XX")).isEmpty());

        QVector<Market::Quote> quotes;
        QString error;
        QVERIFY(YahooFinance::parseSearch(
            R"({"quotes":[{"symbol":"AM.PA","quoteType":"EQUITY","sector":"Industrials"},)"
            R"({"symbol":"CW8.PA","quoteType":"ETF"},{"symbol":"X.PA","quoteType":"EQUITY","sector":"New"}]})",
            quotes, error));
        QCOMPARE(quotes.at(0).region, QStringLiteral("france"));
        QCOMPARE(quotes.at(0).sector, QStringLiteral("industrials"));
        // An ETF of Paris can hold American stocks: no region.
        QVERIFY(quotes.at(1).region.isEmpty() && quotes.at(1).sector.isEmpty());
        QVERIFY(quotes.at(2).sector.isEmpty()); // a sector that the app does not know
    }

    void brokerCodes()
    {
        const auto searched = [](const char* text) { return YahooFinance::searchText(QString::fromUtf8(text)); };
        QCOMPARE(searched("AM-FP"), QStringLiteral("AM.PA"));
        QCOMPARE(searched(" asml:na "), QStringLiteral("ASML.AS"));
        QCOMPARE(searched("AAPL-US"), QStringLiteral("AAPL"));
        // Codes of Yahoo, names and ISINs stay.
        for (const char* text : {"BTC-USD", "BRK-B", "ORA.PA", "ORA", "Saint-Gobain", "FR0000133308"}) {
            QCOMPARE(searched(text), QString::fromUtf8(text));
        }

        QCOMPARE(YahooFinance::parisSymbol(QStringLiteral(" ora ")), QStringLiteral("ORA.PA"));
        for (const char* text : {"", "AM-FP", "ORA.PA", "msci world", "FR0000133308"}) {
            QVERIFY(YahooFinance::parisSymbol(QString::fromUtf8(text)).isEmpty());
        }

        const auto quote = [](const char* symbol) {
            Market::Quote result;
            result.symbol = QString::fromUtf8(symbol);
            return result;
        };
        QVERIFY(YahooFinance::isIsin(QStringLiteral(" ie00bkwq0p07 ")));
        QVERIFY(!YahooFinance::isIsin(QStringLiteral("ORA.PA")));
        QVERIFY(!YahooFinance::isIsin(QStringLiteral("DASSAULT AVI")));
        // The other markets of an asset: the same name, each code once.
        const auto named = [&quote](const char* symbol, const char* name) {
            Market::Quote result = quote(symbol);
            result.name = QString::fromUtf8(name);
            return result;
        };
        QVector<Market::Quote> markets{named("STUX.SW", "Utilities")};
        YahooFinance::addSameName(markets, {named("STU.PA", "Utilities"), named("STUX.SW", "Utilities"), named("X", "Other")});
        QCOMPARE(markets.size(), 2);
        QCOMPARE(markets.at(1).symbol, QStringLiteral("STU.PA"));

        const QString paris = QStringLiteral("ORA.PA");
        QVector<Market::Quote> quotes{quote("ORA"), quote("ORA.PA")};
        YahooFinance::putFirst(quotes, {quote("X"), quote("ORA.PA")}, paris);
        QCOMPARE(quotes.size(), 2); // no double
        QCOMPARE(quotes.first().symbol, paris);
        YahooFinance::putFirst(quotes, {quote("X")}, QStringLiteral("Y.PA"));
        QCOMPARE(quotes.size(), 2);
    }

    void metals()
    {
        const auto found = [](const char* text) {
            QStringList symbols;
            for (const YahooFinance::MetalSymbol& metal : YahooFinance::metalsOf(QString::fromUtf8(text))) {
                symbols.append(metal.symbol);
            }
            return symbols;
        };
        const QString gold = QStringLiteral("PAXG-USD/g");
        const QStringList both{gold, QStringLiteral("GC=F/g")};
        for (const char* text : {"Gold", " Or ", "xau", "XAU/EUR", "Or physique"}) {
            QCOMPARE(found(text), both);
        }
        QCOMPARE(found("Argent"), QStringList{QStringLiteral("SI=F/g")});
        for (const char* text : {"", "Orange", "gold miners etf", "Goldman Sachs", "ORA"}) {
            QVERIFY(found(text).isEmpty());
        }

        QCOMPARE(YahooFinance::priceUnit(gold), Market::PriceUnit::Gram);
        QCOMPARE(YahooFinance::priceUnit(QStringLiteral("GC=F")), Market::PriceUnit::Ounce);
        QCOMPARE(YahooFinance::priceUnit(QStringLiteral("CW8.PA")), Market::PriceUnit::One);

        // The addresses take the code of Yahoo.
        QVERIFY(YahooFinance::chartUrl(gold, Market::Range::Month1).path().endsWith(QStringLiteral("/chart/PAXG-USD")));
        QVERIFY(YahooFinance::dayChartUrl(gold, QDate(2026, 12, 11)).path().endsWith(QStringLiteral("/chart/PAXG-USD")));
        QCOMPARE(YahooFinance::quotePageUrl(gold).path(), QStringLiteral("/quote/PAXG-USD/"));
        QCOMPARE(QUrlQuery(YahooFinance::sparkUrl({gold, QStringLiteral("PAXG-USD")})).queryItemValue(QStringLiteral("symbols")),
                 QStringLiteral("PAXG-USD"));

        // One gram, and one ounce for the code of Yahoo.
        QVector<Market::Quote> quotes(2);
        quotes[0].symbol = gold;
        quotes[1].symbol = QStringLiteral("PAXG-USD");
        QString error;
        QVERIFY(YahooFinance::parseSpark(R"({"spark":{"result":[{"symbol":"PAXG-USD","response":[{"meta":{"currency":"USD"},
            "indicators":{"quote":[{"close":[3110.34768]}]}}]}]}})", quotes, error));
        QCOMPARE(quotes.at(0).price, 100.0);
        QCOMPARE(quotes.at(1).price, 3110.34768);

        Market::History history;
        history.price = 3110.34768;
        history.closes = {3110.34768, 6220.69536};
        YahooFinance::toUnit(history, QStringLiteral("PAXG-USD"));
        QCOMPARE(history.price, 3110.34768);
        YahooFinance::toUnit(history, gold);
        QCOMPARE(history.price, 100.0);
        QCOMPARE(history.closes, (QVector<double>{100.0, 200.0}));
        QCOMPARE(history.symbol, gold);
    }

    void lookup()
    {
        const QUrl url = YahooFinance::lookupUrl(QStringLiteral(" cw8 "), Market::AssetClass::Etf, 25);
        QCOMPARE(url.path(), QStringLiteral("/v1/finance/lookup"));
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("query")), QStringLiteral("cw8"));
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("type")), QStringLiteral("etf"));
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("count")), QStringLiteral("25"));

        QVector<Market::Quote> quotes;
        QString error;
        QVERIFY(YahooFinance::parseLookup(readData("lookup_cw8.json"), quotes, error));
        QCOMPARE(quotes.size(), 2);
        QCOMPARE(quotes.at(0).symbol, QStringLiteral("CW8.PA"));
        QCOMPARE(quotes.at(0).assetClass, Market::AssetClass::Etf);
        QCOMPARE(quotes.at(0).exchange, QStringLiteral("Paris"));
        QCOMPARE(quotes.at(0).price, 707.5399780273438);
        QCOMPARE(quotes.at(1).exchange, QStringLiteral("London"));

        Market::Quote named;
        named.symbol = QStringLiteral("CW8G.L");
        named.name = QStringLiteral("A full name");
        named.exchange = QStringLiteral("LSE");
        YahooFinance::takeNames(quotes, {named});
        QCOMPARE(quotes.at(0).name, QStringLiteral("Amundi MSCI World Swap UCITS ET"));
        QCOMPARE(quotes.at(1).name, named.name);
        QCOMPARE(quotes.at(1).price, 57660.0);

        QVERIFY(YahooFinance::parseLookup(R"({"finance":{"result":[{"documents":[]}],"error":null}})", quotes, error));
        QVERIFY(quotes.isEmpty());
        QVERIFY(!YahooFinance::parseLookup(R"({"finance":{"result":null,"error":{"description":"no"}}})", quotes, error));
        QCOMPARE(error, QStringLiteral("no"));
    }

    void parseScreener()
    {
        QVector<Market::Quote> quotes;
        int total = 0;
        QString error;
        QVERIFY(YahooFinance::parseScreener(readData("screener_etfs.json"), quotes, total, error));
        QCOMPARE(total, 2974);
        QCOMPARE(quotes.size(), 2);
        const Market::Quote& etf = quotes.at(0);
        QCOMPARE(etf.symbol, QStringLiteral("SOXL"));
        QCOMPARE(etf.assetClass, Market::AssetClass::Etf);
        QCOMPARE(etf.currency, QStringLiteral("USD"));
        QCOMPARE(etf.exchange, QStringLiteral("NYSEArca"));
        QCOMPARE(etf.price, 36.685);
        QCOMPARE(etf.expenseRatio, 0.75);
        QCOMPARE(etf.netAssets, 16772744200.0);
        QCOMPARE(etf.ytdReturn, -5.4244);
        // A stock has no fees: NaN, not 0.
        QVERIFY(!Market::hasValue(quotes.at(1).expenseRatio));
        QCOMPARE(quotes.at(1).marketCap, 2957039894528.0);
        QCOMPARE(quotes.at(1).name, QStringLiteral("NVIDIA Corporation"));

        QVERIFY(!YahooFinance::parseScreener(QByteArray(R"({"finance":{"result":[],"error":null}})"), quotes, total, error));
    }

    void parseSpark()
    {
        QVector<Market::Quote> quotes(3);
        quotes[0].symbol = QStringLiteral("^FCHI");
        quotes[1].symbol = QStringLiteral("CW8.PA");
        quotes[2].symbol = QStringLiteral("NOT.THERE");
        quotes[2].name = QStringLiteral("kept");
        QString error;
        QVERIFY(YahooFinance::parseSpark(readData("spark_two.json"), quotes, error));
        QCOMPARE(quotes.at(0).price, 8012.95);
        QCOMPARE(quotes.at(0).changePercent, -1.367);
        QCOMPARE(quotes.at(0).currency, QStringLiteral("EUR"));
        // No change of the day in the answer: from the last two closes.
        QCOMPARE(quotes.at(1).price, 693.0);
        QVERIFY(std::abs(quotes.at(1).changePercent - (-1.0)) < 1e-9);
        QVERIFY(!Market::hasValue(quotes.at(2).price));
        QCOMPARE(quotes.at(2).name, QStringLiteral("kept"));
    }

    void parseChart()
    {
        Market::History history;
        QString error;
        QVERIFY(YahooFinance::parseChart(readData("chart_cw8.json"), history, error));
        QCOMPARE(history.symbol, QStringLiteral("CW8.PA"));
        QCOMPARE(history.currency, QStringLiteral("EUR"));
        QCOMPARE(history.exchange, QStringLiteral("Paris"));
        QCOMPARE(history.assetClass, Market::AssetClass::Etf);
        QCOMPARE(history.price, 673.99);
        QCOMPARE(history.previousClose, 689.66);
        QCOMPARE(history.fiftyTwoWeekHigh, 719.95);
        QCOMPARE(history.interval, QStringLiteral("1d"));
        // 6 dates, the last one with a null close: 5 points, in ms.
        QCOMPARE(history.times.size(), 5);
        QCOMPARE(history.closes.size(), 5);
        QCOMPARE(history.times.first(), Q_INT64_C(1796889600000));

        QVERIFY(!YahooFinance::parseChart(readData("chart_notfound.json"), history, error));
        QCOMPARE(error, QStringLiteral("No data found, symbol may be delisted"));
    }

    void dayPrice()
    {
        const QUrl url = YahooFinance::dayChartUrl(YahooFinance::rateSymbol(QStringLiteral("USD")), QDate(2026, 12, 11));
        QVERIFY(url.toString(QUrl::FullyEncoded).contains(QStringLiteral("/v8/finance/chart/EURUSD=X?")));
        // 2026-12-01 and 2026-12-13, at midnight UTC.
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("period1")), QStringLiteral("1796083200"));
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("period2")), QStringLiteral("1797120000"));
        QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("interval")), QStringLiteral("1d"));

        // The points are 10, 11, 14, 15 and 16 December 2026, and the 17 has
        // no close: the price of a day, or of the last day before it.
        const QByteArray json = readData("chart_cw8.json");
        Market::DayPrice price;
        QString error;
        QVERIFY(YahooFinance::parseDayPrice(json, QDate(2026, 12, 11), price, error));
        QCOMPARE(price.date, QDate(2026, 12, 11));
        QCOMPARE(price.price, 687.83); // 687.8300170898438 in the answer
        QCOMPARE(price.currency, QStringLiteral("EUR"));
        QVERIFY(YahooFinance::parseDayPrice(json, QDate(2026, 12, 13), price, error)); // a Sunday
        QCOMPARE(price.date, QDate(2026, 12, 11));
        QVERIFY(YahooFinance::parseDayPrice(json, QDate(2026, 12, 17), price, error));
        QCOMPARE(price.date, QDate(2026, 12, 16));
        QVERIFY(!YahooFinance::parseDayPrice(json, QDate(2026, 12, 1), price, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!YahooFinance::parseDayPrice(readData("chart_notfound.json"), QDate(2026, 12, 17), price, error));

        // Every day, oldest first, up to the last date asked.
        Market::DayPrices days;
        QVERIFY(YahooFinance::parseDayPrices(json, QDate(2026, 12, 13), days, error));
        QCOMPARE(days.currency, QStringLiteral("EUR"));
        QCOMPARE(days.prices.last(), (Data::DatedPrice{QDate(2026, 12, 11), 687.83}));
        for (qsizetype i = 1; i < days.prices.size(); ++i) {
            QVERIFY(days.prices.at(i - 1).date < days.prices.at(i).date);
        }
        const QUrlQuery range(YahooFinance::daysChartUrl(QStringLiteral("PAXG-USD/g"), QDate(2026, 1, 11), QDate(2026, 2, 1)));
        QCOMPARE(range.queryItemValue(QStringLiteral("period1")), QStringLiteral("1767225600")); // 2026-01-01
        QCOMPARE(range.queryItemValue(QStringLiteral("period2")), QStringLiteral("1770076800")); // 2026-02-03

        // The price of the moment counts for its day only, and the day is the
        // one of the market: 23:00 UTC is the next day in London in summer.
        const QByteArray open(R"({"chart":{"result":[{"meta":{"currency":"USD","symbol":"EURUSD=X","gmtoffset":3600,
            "regularMarketPrice":1.09,"regularMarketTime":1783078200},"timestamp":[1782946800,1783033200],
            "indicators":{"quote":[{"close":[1.08,null]}]}}],"error":null}})");
        QVERIFY(YahooFinance::parseDayPrice(open, QDate(2026, 7, 3), price, error));
        QCOMPARE(price.date, QDate(2026, 7, 3));
        QCOMPARE(price.price, 1.09);
        QVERIFY(YahooFinance::parseDayPrice(open, QDate(2026, 7, 2), price, error));
        QCOMPARE(price.date, QDate(2026, 7, 2));
        QCOMPARE(price.price, 1.08);
    }

    void stats()
    {
        const QVector<qint64> times = {1, 2, 3, 4, 5};
        const QVector<double> closes = {100.0, 120.0, 90.0, 110.0, 105.0};
        const MarketStats::Summary summary = MarketStats::summarize(times, closes, 252.0);
        QCOMPARE(summary.first, 100.0);
        QCOMPARE(summary.last, 105.0);
        QVERIFY(std::abs(summary.changePercent - 5.0) < 1e-9);
        QCOMPARE(summary.high, 120.0);
        QCOMPARE(summary.highTime, Q_INT64_C(2));
        QCOMPARE(summary.low, 90.0);
        QCOMPARE(summary.lowTime, Q_INT64_C(3));
        // From the peak 120 to 90: -25 %.
        QVERIFY(std::abs(summary.maxDrawdownPercent - (-25.0)) < 1e-9);
        QVERIFY(Market::hasValue(summary.volatilityPercent));
        QVERIFY(summary.volatilityPercent > 0.0);

        // A price that only rises: no fall.
        const MarketStats::Summary up = MarketStats::summarize({1, 2, 3}, {1.0, 2.0, 3.0}, 12.0);
        QCOMPARE(up.maxDrawdownPercent, 0.0);
        // Two points: no volatility.
        QVERIFY(!Market::hasValue(MarketStats::summarize({1, 2}, {1.0, 2.0}, 12.0).volatilityPercent));
        // No point: nothing.
        QVERIFY(!Market::hasValue(MarketStats::summarize({}, {}, 12.0).changePercent));

        QVERIFY(!Market::hasValue(MarketStats::changePercent(0.0, 5.0)));
        QCOMPARE(MarketStats::pointsPerYear(QStringLiteral("1wk")), 52.0);
        QCOMPARE(MarketStats::pointsPerYear(QStringLiteral("1d")), 252.0);
    }
};

QTEST_GUILESS_MAIN(MarketTest)
#include "market_test.moc"
