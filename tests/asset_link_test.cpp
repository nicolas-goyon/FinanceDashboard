// asset_link_test — the online link of an investment asset, with no network.
//
// The test defines Market::provider(): a source that answers when the test
// says so. It checks the search (the indices are left out), the currency read
// before a link, a late answer that is ignored, the link and its removal in
// the database, the rows of the Investments page, the online prices,
// and the history of the value of a linked asset.

#include "AllocationController.h"
#include "AssetLinkController.h"
#include "AssetPriceController.h"
#include "AssetProfileController.h"
#include "EuroHistoryController.h"
#include "EuroRateController.h"
#include "ForecastController.h"
#include "OnlineHistoryController.h"
#include "RetrospectiveController.h"
#include "TradeAmountController.h"
#include "InvestmentsController.h"
#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "market/SavedRates.h"
#include "models/Account.h"
#include "utils/Formatter.h"

#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>

namespace {

class TestProvider : public Market::MarketDataProvider
{
public:
    [[nodiscard]] QString sourceName() const override { return QStringLiteral("Test source"); }
    [[nodiscard]] QVector<Market::ListInfo> lists(Market::AssetClass) const override { return {}; }
    int requestList(const QString&, int) override { return ++lastId; }
    int requestSearch(const QString& text) override
    {
        searches.append(text);
        return ++lastId;
    }
    int requestSearchOf(const QString& text, Market::AssetClass assetClass) override
    {
        searches.append(Market::assetClassKey(assetClass) + QLatin1Char(':') + text);
        return ++lastId;
    }
    [[nodiscard]] Market::PriceUnit priceUnit(const QString& symbol) const override
    {
        return symbol == QLatin1String("GOLD/g") ? Market::PriceUnit::Gram : Market::PriceUnit::One;
    }
    int requestHistory(const QString& symbol, Market::Range) override
    {
        histories.append(symbol);
        return ++lastId;
    }
    int requestPrices(const QVector<Market::Quote>&) override { return ++lastId; }
    int requestDayPrice(const QString& symbol, const QDate& date) override
    {
        days.append({++lastId, symbol, date});
        return lastId;
    }
    int requestDayPrices(const QString& symbol, const QDate& from, const QDate&) override
    {
        ranges.append({++lastId, symbol, from});
        return lastId;
    }
    [[nodiscard]] QString rateSymbol(const QString& currency) const override { return QStringLiteral("rate:") + currency; }
    [[nodiscard]] QUrl assetPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl historyPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl listPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl assetClassPageUrl(Market::AssetClass) const override { return {}; }
    [[nodiscard]] QUrl searchPageUrl(const QString&) const override { return {}; }

    // Answers the request of `symbol` that waits; false when there is none.
    bool answerDay(const QString& symbol, double price, const QString& currency, const QString& error = {})
    {
        for (qsizetype i = 0; i < days.size(); ++i) {
            if (days.at(i).symbol == symbol) {
                const Day day = days.takeAt(i);
                emit dayPriceReady(day.id, Market::DayPrice{symbol, currency, price, day.date}, error);
                return true;
            }
        }
        return false;
    }

    bool answerRange(const QString& symbol, const QVector<Data::DatedPrice>& prices, const QString& currency,
                     const QString& error = {})
    {
        for (qsizetype i = 0; i < ranges.size(); ++i) {
            if (ranges.at(i).symbol == symbol) {
                const Day range = ranges.takeAt(i);
                emit dayPricesReady(range.id, Market::DayPrices{symbol, currency, prices}, error);
                return true;
            }
        }
        return false;
    }

    struct Day {
        int id = 0;
        QString symbol;
        QDate date;
    };
    QVector<Day> days;
    QVector<Day> ranges; // requestDayPrices(): `date` is the first day
    int lastId = 0;
    QStringList searches;
    QStringList histories;
};

TestProvider& source()
{
    static TestProvider instance;
    return instance;
}

Market::Quote quote(const QString& symbol, Market::AssetClass assetClass, double price = Market::kNoValue)
{
    Market::Quote result;
    result.symbol = symbol;
    result.name = symbol + QStringLiteral(" name");
    result.assetClass = assetClass;
    result.price = price;
    return result;
}

Market::History history(const QString& symbol, const QString& currency)
{
    Market::History result;
    result.symbol = symbol;
    result.currency = currency;
    result.price = 673.99;
    return result;
}

} // namespace

namespace Market {
MarketDataProvider& provider()
{
    return source();
}
} // namespace Market

class AssetLinkTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();

    void assetIsLinkedAndUnlinked();
    void assetWithoutCurrencyIsNotLinked();
    void lateAnswersAreIgnored();
    void searchTakesOneKind();
    void searchPricesAreConverted();
    void onlinePricesAreConverted();
    void currenciesAreConverted();
    void euroRateIsShown();
    void euroHistoryIsShown();
    void linesAreClassified();
    void allocationShowsTheRiskOfTheEuro();
    void tradeAmountsAreConverted();
    void valueFollowsTheOnlineHistory();
    void farPriceStopsTheOnlineHistory();
    void priceOnlyIgnoresTheInvestment();
    void retrospectiveComparesWithTheIndex();
    void forecastStartsFromTheAccount();

private:
    QTemporaryDir m_dir;
    int m_account = -1;
};

void AssetLinkTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    // The exchange rates are in the settings: not in those of the computer.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.filePath(QStringLiteral("settings")));
    QVERIFY2(Database::instance().open(m_dir.filePath(QStringLiteral("test.db"))),
             qPrintable(Database::instance().lastError()));
}

void AssetLinkTest::init()
{
    Database& db = Database::instance();
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    m_account = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                              Data::AccountKind::Investment);
    QVERIFY(m_account >= 0);
}

void AssetLinkTest::cleanupTestCase()
{
    Database::instance().close();
}

void AssetLinkTest::assetIsLinkedAndUnlinked()
{
    InvestmentsController page;
    QVERIFY2(page.addAsset(QStringLiteral("World"), QStringLiteral("2026-01-10"), QStringLiteral("2"),
                           QStringLiteral("600"), QString(), QStringLiteral("ETF")),
             qPrintable(page.error()));
    QCOMPARE(page.currencyCode(), QStringLiteral("EUR"));
    const QVariantMap before = page.assets().first().toMap();
    QVERIFY(before.value(QStringLiteral("marketSymbol")).toString().isEmpty());
    const int assetId = before.value(QStringLiteral("id")).toInt();

    AssetLinkController links;
    QVERIFY(!links.link(assetId)); // nothing chosen
    links.search(QStringLiteral("  "), QString());
    QVERIFY(!links.searching());
    links.search(QStringLiteral(" msci "), QString());
    QCOMPARE(source().searches.last(), QStringLiteral("msci"));
    QVERIFY(links.searching());
    emit source().quotesReady(source().lastId, {quote(QStringLiteral("^MSCI"), Market::AssetClass::Index, 1.0),
                                                quote(QStringLiteral("CW8.PA"), Market::AssetClass::Etf, 673.99)}, 2, {});
    QVERIFY(!links.searching() && links.searched());
    QCOMPARE(links.results().size(), qsizetype(1)); // no index
    links.choose(5);
    QVERIFY(links.chosen().isEmpty());
    links.choose(0);
    QCOMPARE(source().histories.last(), QStringLiteral("CW8.PA"));
    QVERIFY(links.checking() && !links.ready());
    QVERIFY(!links.link(assetId)); // no currency yet
    emit source().historyReady(source().lastId, history(QStringLiteral("CW8.PA"), QStringLiteral("EUR")), {});
    QVERIFY(links.ready());
    QCOMPARE(links.chosen().value(QStringLiteral("currency")).toString(), QStringLiteral("EUR"));
    QVERIFY2(links.link(assetId), qPrintable(links.error()));

    page.reload();
    QVariantMap row = page.assets().first().toMap();
    QCOMPARE(row.value(QStringLiteral("marketSymbol")).toString(), QStringLiteral("CW8.PA"));
    QCOMPARE(row.value(QStringLiteral("marketName")).toString(), QStringLiteral("CW8.PA name"));
    QCOMPARE(row.value(QStringLiteral("marketCurrency")).toString(), QStringLiteral("EUR"));
    // The link changes neither the name, the category nor the value.
    for (const char* key : {"name", "category", "unitsText", "priceText", "valueText"}) {
        QCOMPARE(row.value(QLatin1String(key)), before.value(QLatin1String(key)));
    }
    QCOMPARE(page.priceRows().first().toMap().value(QStringLiteral("marketSymbol")).toString(), QStringLiteral("CW8.PA"));

    QVERIFY(links.unlink(assetId));
    const Data::InvestmentAsset asset = Database::instance().loadInvestmentAssets(m_account).first();
    QVERIFY(!asset.market.isSet());
    QVERIFY(asset.market.name.isEmpty() && asset.market.currency.isEmpty());
    QCOMPARE(asset.operations.size(), qsizetype(1));

    QVERIFY(!links.unlink(assetId + 1000)); // no such asset
    QVERIFY(!links.error().isEmpty());
}

void AssetLinkTest::assetWithoutCurrencyIsNotLinked()
{
    AssetLinkController links;
    links.search(QStringLiteral("a"), QString());
    emit source().quotesReady(source().lastId, {quote(QStringLiteral("A"), Market::AssetClass::Stock)}, 1, {});
    links.choose(0);
    emit source().historyReady(source().lastId, history(QStringLiteral("A"), QString()), {});
    QVERIFY(!links.ready());
    QVERIFY(!links.error().isEmpty());

    links.choose(0);
    QVERIFY(links.error().isEmpty());
    emit source().historyReady(source().lastId, {}, QStringLiteral("no answer"));
    QVERIFY(!links.ready());
    QCOMPARE(links.error(), QStringLiteral("no answer"));

    links.search(QStringLiteral("b"), QString());
    emit source().quotesReady(source().lastId, {}, 0, QStringLiteral("no network"));
    QVERIFY(!links.searched());
    QCOMPARE(links.error(), QStringLiteral("no network"));
}

void AssetLinkTest::lateAnswersAreIgnored()
{
    AssetLinkController links;
    links.search(QStringLiteral("ab"), QString());
    emit source().quotesReady(source().lastId, {quote(QStringLiteral("A"), Market::AssetClass::Stock),
                                                quote(QStringLiteral("B"), Market::AssetClass::Stock)}, 2, {});
    links.choose(0);
    const int first = source().lastId;
    links.choose(1);
    emit source().historyReady(first, history(QStringLiteral("A"), QStringLiteral("USD")), {});
    QVERIFY(!links.ready()); // the answer of A, and B is chosen
    emit source().historyReady(source().lastId, history(QStringLiteral("B"), QStringLiteral("EUR")), {});
    QVERIFY(links.ready());
    QCOMPARE(links.chosen().value(QStringLiteral("symbol")).toString(), QStringLiteral("B"));
    QCOMPARE(links.chosen().value(QStringLiteral("currency")).toString(), QStringLiteral("EUR"));

    links.search(QStringLiteral("c"), QString());
    const int search = source().lastId;
    links.reset();
    emit source().quotesReady(search, {quote(QStringLiteral("C"), Market::AssetClass::Stock)}, 1, {});
    QVERIFY(links.results().isEmpty());
}

void AssetLinkTest::searchTakesOneKind()
{
    AssetLinkController links;
    QCOMPARE(links.kinds().size(), qsizetype(6));
    QCOMPARE(links.kinds().first().toMap().value(QStringLiteral("value")).toString(), QString());
    links.search(QStringLiteral(" euro value "), QStringLiteral("etf"));
    QVERIFY(links.searching());
    QCOMPARE(source().searches.last(), QStringLiteral("etf:euro value"));
    links.search(QStringLiteral("euro value"), QString());
    QCOMPARE(source().searches.last(), QStringLiteral("euro value"));

    // The unit of a metal is in its row.
    links.search(QStringLiteral("gold"), QStringLiteral("metal"));
    QCOMPARE(source().searches.last(), QStringLiteral("metal:gold"));
    emit source().quotesReady(source().lastId,
                              {quote(QStringLiteral("GOLD/g"), Market::AssetClass::Metal, 115.0),
                               quote(QStringLiteral("B"), Market::AssetClass::Etf, 1.0)}, 2, QString());
    const auto unitOf = [&links](int row) {
        return links.results().at(row).toMap().value(QStringLiteral("unitText")).toString();
    };
    QVERIFY(!unitOf(0).isEmpty());
    QVERIFY(unitOf(1).isEmpty());
    links.search(QStringLiteral("euro value"), QString());

    // The full name comes with the price history.
    emit source().quotesReady(source().lastId, {quote(QStringLiteral("A"), Market::AssetClass::Etf)}, 1, QString());
    links.choose(0);
    Market::History answer = history(QStringLiteral("A"), QStringLiteral("EUR"));
    answer.name = QStringLiteral("The full name");
    emit source().historyReady(source().lastId, answer, QString());
    QCOMPARE(links.chosen().value(QStringLiteral("name")).toString(), answer.name);
}

void AssetLinkTest::searchPricesAreConverted()
{
    const QString eur = QStringLiteral("EUR");
    const QString usd = QStringLiteral("USD");
    source().days.clear();
    AssetLinkController links;
    const auto priced = [](const QString& symbol, double price, const QString& currency) {
        Market::Quote result = quote(symbol, Market::AssetClass::Stock, price);
        result.currency = currency;
        return result;
    };
    const auto textOf = [&links](int row, const char* key) {
        return links.results().at(row).toMap().value(QLatin1String(key)).toString();
    };
    links.search(QStringLiteral("x"), QString(), eur);
    emit source().quotesReady(source().lastId,
                              {priced(QStringLiteral("U"), 115.5, usd), priced(QStringLiteral("E"), 20.0, eur),
                               priced(QStringLiteral("V"), 231.0, usd), quote(QStringLiteral("N"), Market::AssetClass::Etf)},
                              4, QString());
    // Before the rate: the price of the source. One rate for the two prices.
    QCOMPARE(textOf(0, "priceText"), MarketFormat::price(115.5, usd));
    QVERIFY(textOf(0, "sourcePriceText").isEmpty());
    QCOMPARE(source().days.size(), qsizetype(1));
    QVERIFY(source().answerDay(QStringLiteral("rate:USD"), 1.05, usd));
    QCOMPARE(textOf(0, "priceText"), MarketFormat::price(110.0, eur));
    QCOMPARE(textOf(0, "sourcePriceText"), MarketFormat::price(115.5, usd));
    QCOMPARE(textOf(2, "priceText"), MarketFormat::price(220.0, eur));
    QCOMPARE(textOf(1, "priceText"), MarketFormat::price(20.0, eur));
    QVERIFY(textOf(1, "sourcePriceText").isEmpty());
    QCOMPARE(textOf(3, "priceText"), QStringLiteral("—"));

    // A result with no price: the choice gives it, and the rate is known.
    links.choose(3);
    emit source().historyReady(source().lastId, history(QStringLiteral("N"), usd), QString());
    QVERIFY(links.ready());
    QVERIFY(source().days.isEmpty());
    QCOMPARE(links.chosen().value(QStringLiteral("priceText")).toString(), MarketFormat::price(673.99 / 1.05, eur));
    QCOMPARE(links.chosen().value(QStringLiteral("sourcePriceText")).toString(), MarketFormat::price(673.99, usd));

    // Another currency: its rate comes after the choice. No rate: the price of the source.
    links.choose(3);
    emit source().historyReady(source().lastId, history(QStringLiteral("N"), QStringLiteral("CHF")), QString());
    QVERIFY(source().answerDay(QStringLiteral("rate:CHF"), Market::kNoValue, QString(), QStringLiteral("no rate")));
    QVERIFY(links.ready() && links.error().isEmpty());
    QCOMPARE(links.chosen().value(QStringLiteral("priceText")).toString(), MarketFormat::price(673.99, QStringLiteral("CHF")));
}

void AssetLinkTest::onlinePricesAreConverted()
{
    const QString cw8 = QStringLiteral("CW8.PA");
    const QString urth = QStringLiteral("URTH");
    const QString vod = QStringLiteral("VOD.L");
    const QString eur = QStringLiteral("EUR");
    AssetLinkController links;
    QSignalSpy spy(&links, &AssetLinkController::pricesReady);

    links.fetchPrices({cw8, urth, vod, urth, QStringLiteral("GONE")}, QStringLiteral("2026-03-02"), eur);
    QVERIFY(links.fetching());
    QCOMPARE(source().days.size(), qsizetype(4)); // a code is read once
    QCOMPARE(source().days.first().date, QDate(2026, 3, 2));
    QVERIFY(source().answerDay(cw8, 673.99, eur));
    QVERIFY(source().answerDay(urth, 189.0, QStringLiteral("USD")));
    QVERIFY(source().answerDay(vod, 86.0, QStringLiteral("GBp")));
    QVERIFY(source().answerDay(QStringLiteral("GONE"), Market::kNoValue, QString(), QStringLiteral("no price")));
    // Then the rates of the same date.
    QVERIFY(links.fetching());
    QCOMPARE(spy.size(), qsizetype(0));
    QCOMPARE(source().days.size(), qsizetype(2));
    QCOMPARE(source().days.first().date, QDate(2026, 3, 2));
    QVERIFY(source().answerDay(QStringLiteral("rate:USD"), 1.08, QStringLiteral("USD")));
    QVERIFY(source().answerDay(QStringLiteral("rate:GBP"), 0.86, QStringLiteral("GBP")));
    QVERIFY(!links.fetching());
    QCOMPARE(spy.size(), qsizetype(1));
    QVariantMap prices = spy.first().first().toMap();
    const auto priceOf = [&prices](const QString& symbol) {
        return prices.value(symbol).toMap().value(QStringLiteral("price")).toDouble();
    };
    QCOMPARE(prices.size(), qsizetype(3));
    QCOMPARE(priceOf(cw8), 673.99);
    QCOMPARE(priceOf(urth), 175.0);
    QCOMPARE(priceOf(vod), 1.0); // 86 pence = 0.86 GBP
    QVERIFY(prices.value(urth).toMap().value(QStringLiteral("detail")).toString().contains(QStringLiteral("1 EUR = ")));
    QVERIFY(!prices.value(cw8).toMap().value(QStringLiteral("detail")).toString().contains(QStringLiteral("1 EUR = ")));
    QCOMPARE(links.error(), QStringLiteral("no price"));

    // No rate: no price, never the price in dollars as euros.
    spy.clear();
    links.fetchPrices({urth}, QStringLiteral("2026-03-02"), eur);
    QVERIFY(source().answerDay(urth, 189.0, QStringLiteral("USD")));
    QVERIFY(source().answerDay(QStringLiteral("rate:USD"), Market::kNoValue, QString(), QStringLiteral("no rate")));
    QCOMPARE(spy.size(), qsizetype(1));
    QVERIFY(spy.first().first().toMap().isEmpty());
    QCOMPARE(links.error(), QStringLiteral("no rate"));

    // A date that is not valid, or after today: no call.
    spy.clear();
    for (const QString& date : {QStringLiteral("2026-02-31"), QDate::currentDate().addDays(1).toString(Qt::ISODate)}) {
        links.fetchPrices({cw8}, date, eur);
        QVERIFY(!links.fetching());
        QVERIFY(!links.error().isEmpty());
        QVERIFY(source().days.isEmpty());
    }

    // The form was closed: the answer changes nothing.
    links.fetchPrices({cw8}, QStringLiteral("2026-03-02"), eur);
    links.reset();
    QVERIFY(source().answerDay(cw8, 1.0, eur));
    QCOMPARE(spy.size(), qsizetype(0));

    // The text of a price field: read back as the same number.
    const InvestmentsController page;
    double value = 0;
    QVERIFY(InvestmentsController::parseNumber(page.priceFieldText(1673.99), value));
    QCOMPARE(value, 1673.99);
    QVERIFY(page.priceFieldText(Market::kNoValue).isEmpty());
}

void AssetLinkTest::currenciesAreConverted()
{
    using namespace CurrencyConversion;
    const QString eur = QStringLiteral("EUR");
    const QString usd = QStringLiteral("USD");
    const QString gbp = QStringLiteral("GBP");
    const QString pence = QStringLiteral("GBp");
    const QHash<QString, double> rates{{usd, 1.25}, {gbp, 0.8}};
    QVERIFY(ratesNeeded(eur, eur).isEmpty());
    QVERIFY(ratesNeeded(pence, gbp).isEmpty());
    QCOMPARE(ratesNeeded(usd, eur), QStringList{usd});
    QCOMPARE(ratesNeeded(pence, usd), (QStringList{gbp, usd}));
    QCOMPARE(convert(100.0, usd, eur, rates), 80.0);
    QCOMPARE(convert(80.0, eur, usd, rates), 100.0);
    QCOMPARE(convert(8000.0, pence, usd, rates), 125.0);
    QCOMPARE(convert(250.0, pence, gbp, rates), 2.5);
    QVERIFY(!Market::hasValue(convert(1.0, QStringLiteral("CHF"), eur, rates)));
    QVERIFY(!Market::hasValue(convert(1.0, usd, eur, {{usd, 0.0}})));
}

void AssetLinkTest::euroRateIsShown()
{
    const QString symbol = QStringLiteral("rate:USD");
    EuroRateController rate;
    QVERIFY(rate.rateText().isEmpty() && !rate.failed());
    rate.refresh();
    QCOMPARE(source().days.last().date, QDate::currentDate());
    QVERIFY(source().answerDay(symbol, 1.0842, QStringLiteral("USD")));
    QVERIFY(rate.rateText().startsWith(QStringLiteral("1 EUR = 1")));
    QVERIFY(!rate.dateText().isEmpty());
    // Kept for the totals of the other pages.
    QCOMPARE(SavedRates::rate(QStringLiteral("USD")).perEuro, 1.0842);
    QCOMPARE(SavedRates::rate(QStringLiteral("USD")).date, QDate::currentDate());
    // A failure keeps the last rate.
    const QString before = rate.rateText();
    rate.refresh();
    QVERIFY(source().answerDay(symbol, Market::kNoValue, QString(), QStringLiteral("no network")));
    QVERIFY(rate.failed());
    QCOMPARE(rate.rateText(), before);
}

// The form of a buy: a price in dollars for an account in euros, converted
// with the rate of the date of the operation (TradeAmountController).
void AssetLinkTest::linesAreClassified()
{
    Database& db = Database::instance();
    const auto add = [this, &db](const QString& name, double price, const Data::MarketLink& link) {
        const int id = db.addInvestmentAsset(m_account, name,
                                             {-1, -1, QDate(2026, 1, 10), Data::AssetOperationKind::Buy, 1, price, 0});
        if (link.isSet()) {
            db.setInvestmentAssetMarketLink(id, link);
        }
        return id;
    };
    const int stock = add(QStringLiteral("BP"), 500, {QStringLiteral("BP.L"), QStringLiteral("BP"), QStringLiteral("GBp")});
    const int etf = add(QStringLiteral("World"), 400, {QStringLiteral("CW8.PA"), QStringLiteral("World"), QStringLiteral("EUR")});
    const int gold = add(QStringLiteral("Gold"), 300, {QStringLiteral("GOLD/g"), QStringLiteral("Gold"), QStringLiteral("USD")});
    add(QStringLiteral("Typed"), 200, {});

    AssetProfileController profiles;
    source().searches.clear();
    profiles.load();
    QCOMPARE(profiles.count(), 4);
    // Gold needs no request, and an asset with no link has no proposal.
    QCOMPARE(source().searches, QStringList({QStringLiteral("BP.L"), QStringLiteral("CW8.PA")}));
    QVERIFY(profiles.running());
    QCOMPARE(profiles.proposedCount(), 3);
    const auto value = [&profiles](int row, int role) { return profiles.data(profiles.index(row), role); };
    QCOMPARE(value(2, AssetProfileController::RegionRole).toString(), Data::kProfileNone);

    // The user chooses the sector before the answer: the proposal keeps it.
    profiles.setValue(0, AssetProfileController::Sector, QStringLiteral("materials"));
    Market::Quote bp = quote(QStringLiteral("BP.L"), Market::AssetClass::Stock);
    bp.region = QStringLiteral("europe");
    bp.sector = QStringLiteral("energy");
    emit source().quotesReady(source().lastId - 1, {quote(QStringLiteral("BP"), Market::AssetClass::Stock), bp}, 2, {});
    QCOMPARE(value(0, AssetProfileController::RegionRole).toString(), QStringLiteral("europe"));
    QVERIFY(value(0, AssetProfileController::RegionProposedRole).toBool());
    QCOMPARE(value(0, AssetProfileController::SectorRole).toString(), QStringLiteral("materials"));
    QVERIFY(!value(0, AssetProfileController::SectorProposedRole).toBool());
    QCOMPARE(value(0, AssetProfileController::CurrencyRole).toString(), QStringLiteral("GBP")); // not the pence
    // The source does not say what an ETF holds: its name does.
    Market::Quote world = quote(QStringLiteral("CW8.PA"), Market::AssetClass::Etf);
    world.name = QStringLiteral("Amundi MSCI World UCITS ETF");
    emit source().quotesReady(source().lastId, {world}, 1, {});
    QCOMPARE(value(1, AssetProfileController::SectorRole).toString(), QStringLiteral("diversified"));
    QVERIFY(value(1, AssetProfileController::SectorProposedRole).toBool());
    QVERIFY(!profiles.running() && !profiles.failed());
    QCOMPARE(profiles.missingCount(), 3); // "Typed" says nothing

    // Nothing is written before save().
    const auto saved = [this, &db](int id) {
        for (const Data::InvestmentAsset& asset : db.loadInvestmentAssets(m_account)) {
            if (asset.id == id) {
                return asset.profile;
            }
        }
        return Data::AssetProfile{};
    };
    QVERIFY(saved(stock) == Data::AssetProfile{});
    QVERIFY2(profiles.save(), qPrintable(profiles.error()));
    QVERIFY(saved(stock) == (Data::AssetProfile{QStringLiteral("europe"), QStringLiteral("materials"), QStringLiteral("GBP")}));
    QVERIFY(saved(gold) == (Data::AssetProfile{Data::kProfileNone, Data::kProfileNone, Data::kProfileNone}));
    QVERIFY(saved(etf) == (Data::AssetProfile{QStringLiteral("world"), QStringLiteral("diversified"), Data::kCurrencySeveral}));

    // One line, and no request for a line that is complete.
    source().searches.clear();
    profiles.load(stock);
    QCOMPARE(profiles.count(), 1);
    QVERIFY(source().searches.isEmpty() && !profiles.running());
}

void AssetLinkTest::allocationShowsTheRiskOfTheEuro()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const auto add = [&db, &today](int account, const QString& name, double price, const Data::AssetProfile& profile) {
        const int id = db.addInvestmentAsset(account, name,
                                             {-1, -1, today.addDays(-200), Data::AssetOperationKind::Buy, 1, price, 0},
                                             QStringLiteral("Stocks"));
        db.setAssetProfiles({{id, profile}});
    };
    const int second = db.addAccount(QStringLiteral("CTO"), QStringLiteral("CTO"), QString(), QStringLiteral("EUR"),
                                     QString(), Data::AccountKind::Investment);
    add(m_account, QStringLiteral("Orange"), 700, {QStringLiteral("france"), QStringLiteral("communication"), QStringLiteral("EUR")});
    add(second, QStringLiteral("PayPal"), 220, {QStringLiteral("united_states"), QStringLiteral("financial"), QStringLiteral("USD")});
    add(second, QStringLiteral("Gold"), 80, {Data::kProfileNone, Data::kProfileNone, Data::kProfileNone});

    source().ranges.clear();
    AllocationController page;
    // Every account at first.
    QCOMPARE(page.accountIndex(), 2);
    QCOMPARE(page.rows().size(), qsizetype(3));
    QCOMPARE(page.unclassifiedCount(), 0);
    QCOMPARE(page.regionGroups().last().toMap().value(QStringLiteral("key")).toString(), Data::kProfileNone);
    QVERIFY(page.hasExposure() && page.fxSeries().isEmpty()); // no rate yet

    QCOMPARE(page.fxDays(), -1); // this year (Periods::kThisYear)
    page.setFxDays(91);
    page.refreshRates();
    QCOMPARE(source().ranges.size(), qsizetype(1)); // the dollar only
    QVERIFY(page.fxRunning());
    QVERIFY(source().answerRange(QStringLiteral("rate:USD"),
                                 {{today.addDays(-300), 1.30}, {today.addDays(-90), 1.10}, {today, 0.99}},
                                 QStringLiteral("USD")));
    QVERIFY(!page.fxRunning());
    const auto row = [&page](const char* role) { return page.fxRows().first().toMap().value(QLatin1String(role)).toString(); };
    // 220 € of dollars: 220 ÷ 1.1 − 220, and a tenth of 220 on 91 days.
    QCOMPARE(row("upText"), Fmt::money(-20.0).remove(QStringLiteral(",00")));
    QCOMPARE(row("pastText"), Fmt::money(22.0, true).remove(QStringLiteral(",00")));
    QCOMPARE(page.fxPoints(0).size(), qsizetype(2));
    QCOMPARE(page.fxPoints(0).last().toMap().value(QStringLiteral("index")).toDouble(), 90.0);
    page.setFxDays(365);
    QCOMPARE(page.fxPoints(0).size(), qsizetype(3));
    page.setMovePercent(100);
    QCOMPARE(page.movePercent(), AllocationController::kMaxMove);
    QVERIFY(page.fxNotes().join(QLatin1Char(' ')).contains(QStringLiteral("Gold")));

    // One account with no other currency.
    page.setAccountIndex(0);
    QVERIFY(!page.hasExposure() && page.fxKpis().isEmpty());
}

void AssetLinkTest::tradeAmountsAreConverted()
{
    const QString symbol = QStringLiteral("rate:USD");
    const QDate date(2026, 3, 13);
    TradeAmountController amounts;
    amounts.setAccountCurrency(QStringLiteral("EUR"));
    amounts.setDate(date.toString(Qt::ISODate));
    QCOMPARE(amounts.otherCurrency(), QStringLiteral("USD"));
    QVERIFY(!amounts.converts() && amounts.canSave());
    // In euros: the total, and the amounts as they are.
    QCOMPARE(amounts.totalText(QStringLiteral("12"), QStringLiteral("12"), QStringLiteral("5"), false),
             Fmt::money(149.0, Fmt::Currency::EUR));
    QCOMPARE(amounts.totalText(QStringLiteral("12"), QStringLiteral("12"), QStringLiteral("5"), true),
             Fmt::money(139.0, Fmt::Currency::EUR));
    QVERIFY(amounts.totalText(QString(), QStringLiteral("12"), QString(), false).isEmpty());
    QCOMPARE(amounts.inAccount(QStringLiteral("98,5")), QStringLiteral("98,5"));

    // In dollars: the rate of the date is read; no save before it comes.
    const qsizetype before = source().days.size();
    amounts.setPriceCurrency(QStringLiteral("USD"));
    QVERIFY(amounts.converts() && amounts.running() && !amounts.canSave());
    QCOMPARE(source().days.size(), before + 1);
    QCOMPARE(source().days.last().date, date);
    QVERIFY(amounts.totalText(QStringLiteral("10"), QStringLiteral("100"), QString(), false).isEmpty());
    QVERIFY(source().answerDay(symbol, 1.25, QStringLiteral("USD")));
    QVERIFY(amounts.canSave() && !amounts.failed());
    // 10 × 100 $ + 5 $ = 1005 $ = 804 € at 1.25 $ for 1 €.
    QCOMPARE(amounts.totalText(QStringLiteral("10"), QStringLiteral("100"), QStringLiteral("5"), false),
             QStringLiteral("%1 (%2)").arg(Fmt::money(804.0, Fmt::Currency::EUR), Fmt::money(1005.0, Fmt::Currency::USD)));
    QCOMPARE(amounts.inAccount(QStringLiteral("100")), QStringLiteral("80.000000"));
    QCOMPARE(amounts.inAccount(QString()), QString());
    QVERIFY(amounts.inAccount(QStringLiteral("abc")).isEmpty());
    QVERIFY(amounts.rateText().contains(QStringLiteral("USD")));

    // A new date reads its rate again. With no rate (no network), no save.
    amounts.setDate(date.addDays(-1).toString(Qt::ISODate));
    QVERIFY(amounts.running() && !amounts.canSave());
    QVERIFY(source().answerDay(symbol, Market::kNoValue, QString(), QStringLiteral("no network")));
    QVERIFY(amounts.failed() && !amounts.canSave());
    QVERIFY(amounts.inAccount(QStringLiteral("100")).isEmpty());
    // Back to euros: the form saves again.
    amounts.setPriceCurrency(QStringLiteral("EUR"));
    QVERIFY(!amounts.converts() && amounts.canSave() && !amounts.failed());

    // An account in dollars: the other currency is the euro.
    amounts.setAccountCurrency(QStringLiteral("USD"));
    QCOMPARE(amounts.otherCurrency(), QStringLiteral("EUR"));
    QCOMPARE(amounts.priceCurrency(), QStringLiteral("USD"));
}

void AssetLinkTest::euroHistoryIsShown()
{
    const QString symbol = QStringLiteral("rate:USD");
    const QDate today = QDate::currentDate();
    EuroHistoryController history;
    QVERIFY(!history.hasData() && !history.failed());
    history.refresh();
    QVERIFY(history.running());
    QCOMPARE(source().ranges.last().date, today.addDays(-7));
    // The source sends some days before the period, and the days with no
    // value are left out.
    const QVector<Data::DatedPrice> prices{
        {today.addDays(-12), 1.20}, {today.addDays(-6), 1.10}, {today.addDays(-5), Market::kNoValue},
        {today.addDays(-3), 1.12}, {today, 1.155}};
    QVERIFY(source().answerRange(symbol, prices, QStringLiteral("USD")));
    QVERIFY(!history.running() && history.hasData());
    QCOMPARE(SavedRates::rate(QStringLiteral("USD")).perEuro, 1.155);
    QCOMPARE(history.values(), QVariantList({1.10, 1.12, 1.155}));
    QCOMPARE(history.changeTone(), 1);
    QVERIFY(history.changeText().startsWith(QLatin1Char('+')));
    QVERIFY(history.lastText().startsWith(QStringLiteral("1 EUR = 1")));
    QVERIFY(history.minValue() < 1.10 && history.maxValue() > 1.155);

    // A new period asks again; an answer to the old request is ignored.
    history.setDays(30);
    QCOMPARE(source().ranges.last().date, today.addDays(-30));
    const int newId = source().ranges.last().id;
    emit source().dayPricesReady(newId - 1, Market::DayPrices{symbol, QStringLiteral("USD"), {{today, 2.0}}}, QString());
    QCOMPARE(history.values().size(), qsizetype(3));
    // A failure keeps the last points.
    QVERIFY(source().answerRange(symbol, {}, QString(), QStringLiteral("no network")));
    QVERIFY(history.failed());
    QCOMPARE(history.values().size(), qsizetype(3));
}

void AssetLinkTest::valueFollowsTheOnlineHistory()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const QDate buy = today.addDays(-100);
    const QString usd = QStringLiteral("USD");
    // 2 units at 100 €, then a price that the user typed.
    const int asset = db.addInvestmentAsset(m_account, QStringLiteral("World"),
                                            {0, 0, buy, Data::AssetOperationKind::Buy, 2, 100.0, 0});
    QVERIFY2(asset >= 0, qPrintable(db.lastError()));
    QVERIFY(db.setAssetPrices(today.addDays(-50), {{asset, 500.0}}));
    QVERIFY(db.setInvestmentAssetMarketLink(asset, {QStringLiteral("URTH"), QStringLiteral("World"), usd}));
    const auto stored = [&db, this]() { return db.loadInvestmentAssets(m_account).first(); };

    OnlineHistoryController history;
    QSignalSpy updated(&history, &OnlineHistoryController::updated);
    const QVector<Data::DatedPrice> prices = {
        {buy.addDays(-1), 108.0}, {buy, 110.0}, {today.addDays(-60), 121.0}, {today, 132.0}};
    // No rate on the day -60: the last rate before it.
    const QVector<Data::DatedPrice> rates = {{buy.addDays(-2), 1.0}, {buy, 1.1}, {today.addDays(-1), 1.2}};
    const auto answer = [&]() {
        history.refresh();
        QVERIFY(history.running());
        QCOMPARE(source().ranges.size(), qsizetype(1));
        QCOMPARE(source().ranges.first().date, buy);
        QVERIFY(source().answerRange(QStringLiteral("URTH"), prices, usd));
        QVERIFY(source().answerRange(QStringLiteral("rate:USD"), rates, usd));
        QVERIFY(!history.running());
    };
    answer();
    QVERIFY(!QTest::currentTestFailed());
    QCOMPARE(updated.size(), qsizetype(1));
    QVERIFY(history.warnings().isEmpty());
    const QVector<Data::DatedPrice> converted = {
        {buy.addDays(-1), 108.0}, {buy, 100.0}, {today.addDays(-60), 110.0}, {today, 110.0}};
    QCOMPARE(stored().onlinePrices, converted);
    // The price typed by the user does not count, but it is still there.
    QCOMPARE(InvestmentCalc::positionAt(stored(), today.addDays(-40)).valueCents, qint64(22000));
    QCOMPARE(stored().operations.size(), qsizetype(2));

    // The chart: one point a week, from the first buy to today.
    const InvestmentsController page;
    QCOMPARE(page.portfolioValues().size(), qsizetype(16));
    QCOMPARE(page.portfolioValues().first().toDouble(), 200.0);
    QCOMPARE(page.portfolioValues().last().toDouble(), 220.0);
    QVERIFY(page.priceRows().isEmpty());
    QCOMPARE(page.onlinePriceCount(), 1);

    // The same prices again: nothing changes.
    answer();
    QVERIFY(!QTest::currentTestFailed());
    QCOMPARE(updated.size(), qsizetype(1));

    // No answer, or no rate: the saved prices stay.
    history.refresh();
    QVERIFY(source().answerRange(QStringLiteral("URTH"), {}, QString(), QStringLiteral("offline")));
    QCOMPARE(history.warnings(), QStringList{QStringLiteral("World: offline")});
    history.refresh();
    QVERIFY(source().answerRange(QStringLiteral("URTH"), prices, usd));
    QVERIFY(source().answerRange(QStringLiteral("rate:USD"), {}, QString(), QStringLiteral("offline")));
    QCOMPARE(history.warnings().size(), qsizetype(1));
    QCOMPARE(stored().onlinePrices, converted);

    // The link is removed while the source answers: the prices of the user count again.
    history.refresh();
    QVERIFY(db.setInvestmentAssetMarketLink(asset, {}));
    QVERIFY(source().answerRange(QStringLiteral("URTH"), {{buy, 100.0}}, QStringLiteral("EUR")));
    QVERIFY(stored().onlinePrices.isEmpty());
    QCOMPARE(InvestmentCalc::positionAt(stored(), today).valueCents, qint64(100000));
    history.refresh();
    QVERIFY(!history.running());
    QVERIFY(history.warnings().isEmpty());
}

void AssetLinkTest::farPriceStopsTheOnlineHistory()
{
    Database& db = Database::instance();
    const QDate buy = QDate::currentDate().addDays(-30);
    // Bought at 1000 € before a split in 10: the source gives 100 €.
    const int asset = db.addInvestmentAsset(m_account, QStringLiteral("Split"),
                                            {0, 0, buy, Data::AssetOperationKind::Buy, 1, 1000.0, 0});
    QVERIFY2(asset >= 0, qPrintable(db.lastError()));
    QVERIFY(db.setInvestmentAssetMarketLink(asset, {QStringLiteral("SPL"), QStringLiteral("Split"), QStringLiteral("EUR")}));
    OnlineHistoryController history;
    QSignalSpy updated(&history, &OnlineHistoryController::updated);
    history.refresh();
    QVERIFY(source().answerRange(QStringLiteral("SPL"), {{buy, 100.0}}, QStringLiteral("EUR")));
    QCOMPARE(history.warnings().size(), qsizetype(1));
    QVERIFY(updated.isEmpty());
    QVERIFY(db.loadInvestmentAssets(m_account).first().onlinePrices.isEmpty());
    QCOMPARE(InvestmentsController().priceRows().size(), qsizetype(1));
}

void AssetLinkTest::priceOnlyIgnoresTheInvestment()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const QDate buy = today.addDays(-30);
    const QDate start = today.addMonths(-12);
    const QString usd = QStringLiteral("USD");
    const int asset = db.addInvestmentAsset(m_account, QStringLiteral("World"),
                                            {0, 0, buy, Data::AssetOperationKind::Buy, 2, 100.0, 0});
    QVERIFY2(asset >= 0, qPrintable(db.lastError()));
    QVERIFY(db.setAssetPrices(today.addDays(-10), {{asset, 120.0}}));
    const auto priceAt = [](const AssetPriceController& page, qsizetype i) {
        return page.points().at(i).toMap().value(QStringLiteral("price")).toDouble();
    };

    // Nothing is read before the mode is chosen.
    AssetPriceController page;
    page.setAssetId(asset);
    page.setCompare(false); // the period before is at the end
    page.setMonths(12);
    QVERIFY(page.points().isEmpty() && page.maxTimeMs() > page.minTimeMs());

    // No link: the buy, the typed price and today, with a note.
    page.setActive(true);
    QVERIFY(source().ranges.isEmpty() && !page.running() && !page.note().isEmpty());
    QCOMPARE(page.points().size(), qsizetype(3));
    QCOMPARE(priceAt(page, 0), 100.0);
    QCOMPARE(priceAt(page, 2), 120.0);

    // Linked: the whole period, before the first buy too, in euros.
    QVERIFY(db.setInvestmentAssetMarketLink(asset, {QStringLiteral("URTH"), QStringLiteral("World"), usd}));
    page.refresh();
    QVERIFY(page.running());
    QCOMPARE(source().ranges.size(), qsizetype(1));
    QCOMPARE(source().ranges.first().date, start);
    const QVector<Data::DatedPrice> prices = {
        {start.addDays(-2), 55.0}, {start.addDays(1), 66.0}, {today.addDays(-1), 132.0}};
    const QVector<Data::DatedPrice> rates = {{start.addDays(-3), 1.1}};
    QVERIFY(source().answerRange(QStringLiteral("URTH"), prices, usd));
    QVERIFY(page.running());
    QVERIFY(source().answerRange(QStringLiteral("rate:USD"), rates, usd));
    QVERIFY(!page.running() && page.note().isEmpty());
    QCOMPARE(page.points().size(), qsizetype(3));
    QVERIFY(qFuzzyCompare(priceAt(page, 0), 50.0)); // the last price before the start
    QCOMPARE(page.points().first().toMap().value(QStringLiteral("t")).toDouble(), page.minTimeMs());
    QVERIFY(qFuzzyCompare(priceAt(page, 2), 120.0));
    QVERIFY(page.changeText().startsWith(QStringLiteral("+140")));
    QCOMPARE(page.changeTone(), 1);
    QVERIFY(qFuzzyCompare(page.priceMin(), 43.0) && qFuzzyCompare(page.priceMax(), 127.0));
    // Nothing is saved: the value of the line does not change.
    QVERIFY(db.loadInvestmentAssets(m_account).first().onlinePrices.isEmpty());

    // Another period: the late answer of the first one is ignored. 0 is since the first buy.
    page.setMonths(6);
    page.setMonths(0);
    QCOMPARE(source().ranges.last().date, buy);
    QVERIFY(source().answerRange(QStringLiteral("URTH"), {{buy, 1.0}}, QStringLiteral("EUR")));
    QVERIFY(page.running());
    QCOMPARE(page.points().size(), qsizetype(3));

    // A long history is thinned, with its first and last prices.
    QVector<Data::DatedPrice> daily;
    for (int i = 1000; i >= 0; --i) {
        daily.append({today.addDays(-i), 1000.0 - i + 1.0});
    }
    source().ranges.clear();
    page.setMonths(36);
    QVERIFY(source().answerRange(QStringLiteral("URTH"), daily, QStringLiteral("EUR")));
    QVERIFY(page.points().size() <= AssetPriceController::kMaxPoints + 1 && page.points().size() > 200);
    QCOMPARE(priceAt(page, 0), 1.0);
    QCOMPARE(priceAt(page, page.points().size() - 1), 1001.0);

    // A failure: the prices of the app, with the reason.
    page.setMonths(12);
    QVERIFY(source().answerRange(QStringLiteral("URTH"), {}, QString(), QStringLiteral("offline")));
    QVERIFY(!page.running() && page.note().contains(QStringLiteral("offline")));
    QCOMPARE(page.points().size(), qsizetype(3));
    QCOMPARE(priceAt(page, 2), 120.0);

    // With the 12 months before: read in the same request, and shown at the
    // place of the days one year after.
    page.setCompare(true);
    QCOMPARE(source().ranges.last().date, start.addMonths(-12));
    QVERIFY(source().answerRange(QStringLiteral("URTH"),
                                 {{start.addMonths(-12), 40.0}, {start, 50.0}, {today, 100.0}}, QStringLiteral("EUR")));
    QCOMPARE(page.points().size(), qsizetype(2));
    QVERIFY(page.changeText().startsWith(QStringLiteral("+100")));
    QCOMPARE(page.comparedPoints().size(), qsizetype(2));
    QCOMPARE(page.comparedPoints().last().toMap().value(QStringLiteral("t")).toDouble(), page.maxTimeMs());
    QCOMPARE(page.comparedPoints().last().toMap().value(QStringLiteral("price")).toDouble(), 50.0);
    QVERIFY(page.comparedChangeText().contains(QStringLiteral("+25")));
}

void AssetLinkTest::retrospectiveComparesWithTheIndex()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const QDate buy = today.addDays(-800);
    RetrospectiveController page;
    page.reload();
    QVERIFY(!page.hasBuys() && !page.running() && !page.hasResult());
    QVERIFY(source().ranges.isEmpty());
    // The date axis of the chart always has a length (Qt Graphs divides by it).
    QVERIFY(page.maxTimeMs() - page.minTimeMs() >= 6 * 86'400'000.0);

    const int asset = db.addInvestmentAsset(m_account, QStringLiteral("World"),
                                            {0, 0, buy, Data::AssetOperationKind::Buy, 2, 100.0, 0});
    QVERIFY2(asset >= 0, qPrintable(db.lastError()));
    page.reload();
    QVERIFY(page.hasBuys() && page.running());
    QCOMPARE(source().ranges.size(), qsizetype(1));
    QCOMPARE(source().ranges.first().date, buy);

    // The page opens on this year, or on the last 12 months early in the year.
    QVERIFY(page.period() == RetrospectiveController::kThisYear || page.period() == 1);
    page.setPeriod(RetrospectiveController::kWholePeriod);
    QCOMPARE(page.startText(), buy.toString(Qt::ISODate));
    // Another index is chosen: the late answer of the first one is ignored.
    page.setIndexIndex(1);
    const QString eur = QStringLiteral("EUR");
    QVERIFY(source().answerRange(QStringLiteral("EUNL.DE"), {{buy, 50.0}, {today, 500.0}}, eur));
    QVERIFY(page.running() && !page.hasResult());
    QVERIFY(source().answerRange(QStringLiteral("SXR8.DE"), {{buy, 50.0}, {today, 100.0}}, eur));
    QVERIFY(!page.running() && page.hasResult() && !page.tooEarly());
    QCOMPARE(page.ways().size(), qsizetype(3));
    QCOMPARE(page.points().last().toMap().value(QStringLiteral("index")).toDouble(), 400.0);
    QCOMPARE(page.lineRows().first().toMap().value(QStringLiteral("gap")).toDouble(), -200.0);
    QVERIFY(page.gapPosition() < 0.2);
    // The bars of the years: one for each row of the table, with its year.
    for (const QVariant& row : page.yearRows()) {
        const QVariantMap year = row.toMap();
        QVERIFY(year.value(QStringLiteral("periodText")).toString().startsWith(year.value(QStringLiteral("year")).toString()));
        QVERIFY(std::isfinite(year.value(QStringLiteral("yourPercent")).toDouble()));
        QVERIFY(year.contains(QStringLiteral("indexPercent")) && year.contains(QStringLiteral("regularPercent")));
    }
    // 200 € for the user, 400 € for the index: more than the user, and the one buy.
    const QVariantMap reference = page.ways().at(1).toMap();
    QVERIFY(reference.value(QStringLiteral("gapText")).toString().contains(QStringLiteral("more than you")));
    QCOMPARE(reference.value(QStringLiteral("kpis")).toList().size(), qsizetype(6));
    QCOMPARE(reference.value(QStringLiteral("stepRows")).toList().size(), qsizetype(1));
    QVERIFY(!page.ways().first().toMap().contains(QStringLiteral("gapText")));
    // The index doubles on the last day: the user was never ahead of it.
    QVERIFY(reference.value(QStringLiteral("kpis")).toList().at(2).toMap().value(QStringLiteral("value")).toString().startsWith(QLatin1Char('0')));
    // The regular investor put in the same money at the end.
    QCOMPARE(page.points().last().toMap().value(QStringLiteral("regularInvested")).toDouble(), 200.0);
    // The price of the line is the one of the buy: a warning.
    QVERIFY(page.oldPricesText().contains(QStringLiteral("World")));

    // Another period: no new request, and the value of the start is new money.
    const qsizetype asked = source().ranges.size();
    page.setPeriod(1);
    QCOMPARE(source().ranges.size(), asked);
    QVERIFY(page.hasResult());
    QCOMPARE(page.startText(), today.addYears(-1).toString(Qt::ISODate));
    QCOMPARE(page.points().first().toMap().value(QStringLiteral("invested")).toDouble(), 200.0);
    QCOMPARE(page.points().first().toMap().value(QStringLiteral("time")).toDouble(), page.minTimeMs());
    page.setPeriod(RetrospectiveController::kOwnPeriod);
    page.setStartText(QStringLiteral("2024-1"));
    QCOMPARE(page.startText(), today.addYears(-1).toString(Qt::ISODate));
    page.setStartText(today.addDays(-3).toString(Qt::ISODate));
    QVERIFY(page.hasResult() && page.tooEarly() && !page.hasAnnualReturns());
    QVERIFY(page.maxTimeMs() - page.returnMinTimeMs() >= 6 * 86'400'000.0);
    // Last year: it ends on 31 December, and the page speaks in the past.
    const QDate yearEnd(today.year() - 1, 12, 31);
    page.setPeriod(RetrospectiveController::kLastYear);
    QVERIFY(page.hasResult() && page.ended());
    QCOMPARE(page.startText(), QDate(today.year() - 1, 1, 1).toString(Qt::ISODate));
    QCOMPARE(page.endText(), yearEnd.toString(Qt::ISODate));
    QCOMPARE(page.maxTimeMs(), static_cast<double>(yearEnd.startOfDay().toMSecsSinceEpoch()));
    // Two dates of the user start from the ones on the page. No new request.
    page.setPeriod(RetrospectiveController::kOwnPeriod);
    QCOMPARE(page.endText(), yearEnd.toString(Qt::ISODate));
    page.setEndText(QStringLiteral("2026-"));
    QCOMPARE(page.endText(), yearEnd.toString(Qt::ISODate));
    page.setEndText(buy.addDays(200).toString(Qt::ISODate));
    page.setStartText(buy.addDays(100).toString(Qt::ISODate));
    QVERIFY(page.hasResult() && page.ended() && page.errorText().isEmpty());
    QCOMPARE(page.startText(), buy.addDays(100).toString(Qt::ISODate));
    page.setStartText(buy.addDays(300).toString(Qt::ISODate)); // after the last date
    QVERIFY(!page.hasResult() && !page.errorText().isEmpty());
    page.setEndText(buy.addDays(400).toString(Qt::ISODate));
    QVERIFY(page.hasResult() && page.errorText().isEmpty());
    page.setStartText(buy.addDays(-20).toString(Qt::ISODate));
    page.setEndText(buy.addDays(-10).toString(Qt::ISODate)); // before the first buy
    QVERIFY(!page.hasResult() && !page.errorText().isEmpty());
    QCOMPARE(source().ranges.size(), asked);
    page.setPeriod(RetrospectiveController::kWholePeriod);
    // The market alone doubled. The return a year is the second view.
    QVERIFY(page.market().value(QStringLiteral("value")).toString().contains(QStringLiteral("100")));
    QVERIFY(!page.annualReturns());
    page.setAnnualReturns(true);
    QVERIFY(page.annualReturns());
    QVERIFY(page.returnMinTimeMs() > page.minTimeMs());
    const QVariantMap last = page.returnPoints().last().toMap();
    QCOMPARE(last.value(QStringLiteral("you")).toDouble(), 0.0);
    QVERIFY(last.value(QStringLiteral("market")).toDouble() > 30.0 && page.returnMax() > 30.0);
    page.setAnnualReturns(false);
    QCOMPARE(page.returnPoints().last().toMap().value(QStringLiteral("market")).toDouble(), 100.0);
    QCOMPARE(page.returnPoints().size(), page.points().size());

    // An index in dollars: with the rate of each day.
    const QString usd = QStringLiteral("USD");
    page.refresh();
    QVERIFY(source().answerRange(QStringLiteral("SXR8.DE"), {{buy, 50.0}, {today, 100.0}}, usd));
    QVERIFY(page.running() && !page.hasResult());
    QVERIFY(source().answerRange(QStringLiteral("rate:USD"), {{buy, 1.0}, {today, 2.0}}, usd));
    QVERIFY(page.hasResult());
    QCOMPARE(page.points().last().toMap().value(QStringLiteral("index")).toDouble(), 200.0);

    // No answer, or an index younger than the first buy: a message.
    page.refresh();
    QVERIFY(source().answerRange(QStringLiteral("SXR8.DE"), {}, QString(), QStringLiteral("offline")));
    QVERIFY(!page.hasResult() && page.errorText().contains(QStringLiteral("offline")));
    page.refresh();
    QVERIFY(page.errorText().isEmpty());
    QVERIFY(source().answerRange(QStringLiteral("SXR8.DE"), {{today, 100.0}}, eur));
    QVERIFY(!page.hasResult() && !page.errorText().isEmpty());
}

void AssetLinkTest::forecastStartsFromTheAccount()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const QDate buy = today.addDays(-800);
    const QString eur = QStringLiteral("EUR");
    ForecastController page;
    page.reload();
    QVERIFY(!page.hasBuys() && !page.running() && !page.hasForecast() && page.recap().isEmpty());

    // 200 € long ago, 1200 € less than a year ago, and a price of 150 €.
    const int asset = db.addInvestmentAsset(m_account, QStringLiteral("World"),
                                            {0, 0, buy, Data::AssetOperationKind::Buy, 2, 100.0, 0});
    QVERIFY2(asset >= 0, qPrintable(db.lastError()));
    QVERIFY(db.addAssetTrade({0, asset, today.addDays(-100), Data::AssetOperationKind::Buy, 12, 100.0, 0}) >= 0);
    QVERIFY(db.setAssetPrices(today, {{asset, 150.0}}));
    page.reload();
    QVERIFY(page.hasBuys() && page.running() && !page.hasForecast());

    // The index: +6 % each year since 1985.
    const QString world = QStringLiteral("^990100-USD-STRD");
    // A price before a month without a price is not used.
    QVector<Data::DatedPrice> prices{{QDate(1984, 10, 1), 5000.0}};
    for (int month = 0; month < 500; ++month) {
        prices.append({QDate(1985, 1, 1).addMonths(month), 100 * std::pow(1.06, month / 12.0)});
    }
    // A second price in the last month: not one more month.
    prices.append({prices.last().date.addDays(5), prices.last().price});
    QVERIFY(source().answerRange(world, prices, QStringLiteral("USD")));
    QVERIFY(page.running());
    QVERIFY(source().answerRange(QStringLiteral("EUNL.DE"), {{buy, 50.0}, {today, 50.0}}, eur));
    QVERIFY(page.hasForecast() && page.errorText().isEmpty());

    // The last 12 months: 200 € + 1200 € + 700 € = 2100 €.
    QCOMPARE(page.period(), ForecastController::kThisYear);
    QVERIFY(page.comparedText().contains(QString::number(today.year() - 1)));
    page.setPeriod(12);
    QCOMPARE(page.period(), 12);
    QCOMPARE(page.recap().size(), qsizetype(4));
    const auto recapValue = [&](int i) { return page.recap().at(i).toMap().value(QStringLiteral("value")).toString().remove(QRegularExpression(QStringLiteral("\\D"))); };
    QCOMPARE(recapValue(0), QStringLiteral("200"));
    QCOMPARE(recapValue(1), QStringLiteral("1200"));
    QCOMPARE(recapValue(2), QStringLiteral("700"));
    QCOMPARE(recapValue(3), QStringLiteral("2100"));
    page.setPeriod(ForecastController::kWholePeriod);
    QCOMPARE(recapValue(0), QStringLiteral("0"));
    QCOMPARE(recapValue(1), QStringLiteral("1400"));

    // 1200 € in 12 months: 100 € a month. The index did not move and the user
    // gained: the same is above the market, but far under the past return.
    QCOMPARE(page.monthly(), 100.0);
    QCOMPARE(page.yearlyText().remove(QRegularExpression(QStringLiteral("\\D"))), QStringLiteral("1200"));
    QCOMPARE(page.scenario(), QStringLiteral("same"));
    QVERIFY(page.annualPercent() > 6.0 && page.annualPercent() < 20.0);
    QVERIFY(std::abs(page.worsePercent() - 6) < 0.01 && std::abs(page.betterPercent() - 6) < 0.01);
    QCOMPARE(page.sameRows().size(), qsizetype(5));
    // Since the first buy, not since the 1st of January: 200 days on average,
    // so 5 % of 10 years.
    QVERIFY(page.sameRows().last().toMap().value(QStringLiteral("label")).toString().startsWith(QStringLiteral("5 %")));
    const QVariantList points = page.forecastPoints();
    QCOMPARE(points.size(), qsizetype((12 - today.month()) + 60 + 1));
    QCOMPARE(points.first().toMap().value(QStringLiteral("value")).toDouble(), 2100.0);
    QCOMPARE(page.pastPoints().last().toMap().value(QStringLiteral("value")).toDouble(), 2100.0);
    QVERIFY(page.valueMax() > points.last().toMap().value(QStringLiteral("value")).toDouble());
    // The years of the past, this one, its rest except in December, and 5 more.
    const auto nextRows = [&]() {
        const QVariantList rows = page.yearRows();
        return std::count_if(rows.cbegin(), rows.cend(), [](const QVariant& row) { return row.toMap().value(QStringLiteral("next")).toBool(); });
    };
    QCOMPARE(nextRows(), 1);

    // A return of the user is not a scenario; the amounts of today are smaller.
    page.setAnnualPercent(12);
    QVERIFY(page.scenario().isEmpty() && !page.rareText().isEmpty());
    const double plain = page.forecastPoints().last().toMap().value(QStringLiteral("value")).toDouble();
    page.setInflation(true);
    QVERIFY(page.forecastPoints().last().toMap().value(QStringLiteral("value")).toDouble() < plain);
    QCOMPARE(page.forecastPoints().first().toMap().value(QStringLiteral("value")).toDouble(), 2100.0);
    page.setInflation(false);
    page.setMonthly(300);
    page.setYears(10);
    page.setYears(99);
    QCOMPARE(page.years(), 10);
    QCOMPARE(page.annualPercent(), 12.0);
    // A reload keeps the settings and the prices; reset() does not keep the settings.
    page.reload();
    QVERIFY(!source().answerRange(world, prices, QStringLiteral("USD")));
    QVERIFY(source().answerRange(QStringLiteral("EUNL.DE"), {{buy, 50.0}, {today, 50.0}}, eur));
    QCOMPARE(page.monthly(), 300.0);
    QCOMPARE(page.annualPercent(), 12.0);
    page.reset();
    QCOMPARE(page.monthly(), 100.0);
    QCOMPARE(page.scenario(), QStringLiteral("same"));
    QCOMPARE(page.years(), 5);

    // The goals: each kind once, or once a year. The amounts follow the settings.
    const auto goalAt = [&](int i) { return page.goals().at(i).toMap(); };
    const QString nextYear = QString::number(today.year() + 1);
    QVERIFY(page.goalsShown() && page.goals().isEmpty() && page.goalPoints().isEmpty());
    QVERIFY(!page.saveGoal(-1, QStringLiteral("value"), QStringLiteral("abc"), nextYear) && !page.goalError().isEmpty());
    QVERIFY(!page.saveGoal(-1, QStringLiteral("value"), QStringLiteral("5000"), QString::number(today.year() + 99)));
    QVERIFY(page.saveGoal(-1, QStringLiteral("value"), QStringLiteral("10 000,00"), nextYear) && page.goalError().isEmpty());
    QVERIFY(!page.saveGoal(-1, QStringLiteral("value"), QStringLiteral("5000"), nextYear));
    QVERIFY(page.saveGoal(-1, QStringLiteral("payment"), QStringLiteral("100"), QString()));
    QVERIFY(page.saveGoal(-1, QStringLiteral("index"), QString(), QString()));
    QCOMPARE(page.goals().size(), qsizetype(3));
    QCOMPARE(goalAt(1).value(QStringLiteral("amountField")).toString(), QStringLiteral("10000"));
    QCOMPARE(goalAt(2).value(QStringLiteral("variant")).toString(), QStringLiteral("success"));
    QCOMPARE(page.goalPoints().first().toMap().value(QStringLiteral("value")).toDouble(), 10000.0);
    // The proposed payment reaches the goal.
    const double needed = goalAt(1).value(QStringLiteral("monthly")).toDouble();
    QVERIFY(needed > page.monthly() && goalAt(1).value(QStringLiteral("share")).toDouble() < 1);
    const double rate = page.annualPercent();
    page.setMonthly(needed);
    page.setAnnualPercent(rate);
    QCOMPARE(goalAt(1).value(QStringLiteral("share")).toDouble(), 1.0);
    QVERIFY(page.removeGoal(goalAt(1).value(QStringLiteral("id")).toInt()));
    QCOMPARE(page.goals().size(), qsizetype(2));
    page.reset();

    // No comparison: the market only. No history: a message, and the recap stays.
    page.refresh();
    QVERIFY(source().answerRange(world, prices, QStringLiteral("USD")));
    QVERIFY(source().answerRange(QStringLiteral("EUNL.DE"), {}, QString(), QStringLiteral("offline")));
    QVERIFY(page.hasForecast());
    QVERIFY(std::abs(page.annualPercent() - 6) < 0.01);
    page.refresh();
    QVERIFY(source().answerRange(world, {}, QString(), QStringLiteral("offline")));
    QVERIFY(source().answerRange(QStringLiteral("EUNL.DE"), {{buy, 50.0}, {today, 50.0}}, eur));
    QVERIFY(!page.running() && !page.hasForecast() && page.errorText().contains(QStringLiteral("offline")));
    QCOMPARE(page.recap().size(), qsizetype(4));
}

QTEST_GUILESS_MAIN(AssetLinkTest)
#include "asset_link_test.moc"
