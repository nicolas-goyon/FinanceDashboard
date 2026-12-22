// asset_link_test — the online link of an investment asset, with no network.
//
// The test defines Market::provider(): a source that answers when the test
// says so. It checks the search (the indices are left out), the currency read
// before a link, a late answer that is ignored, the link and its removal in
// the database, the rows of the Investments page, and the online prices.

#include "AssetLinkController.h"
#include "InvestmentsController.h"
#include "db/Database.h"
#include "market/MarketDataProvider.h"
#include "models/Account.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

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
    int requestHistory(const QString& symbol, Market::Range) override
    {
        histories.append(symbol);
        return ++lastId;
    }
    int requestPrices(const QVector<Market::Quote>& quotes) override
    {
        priced = quotes;
        return ++lastId;
    }
    [[nodiscard]] QUrl assetPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl historyPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl listPageUrl(const QString&) const override { return {}; }
    [[nodiscard]] QUrl assetClassPageUrl(Market::AssetClass) const override { return {}; }
    [[nodiscard]] QUrl searchPageUrl(const QString&) const override { return {}; }

    int lastId = 0;
    QStringList searches;
    QStringList histories;
    QVector<Market::Quote> priced;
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
    void onlinePricesAreRead();

private:
    QTemporaryDir m_dir;
    int m_account = -1;
};

void AssetLinkTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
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
    links.search(QStringLiteral("  "));
    QVERIFY(!links.searching());
    links.search(QStringLiteral(" msci "));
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
    links.search(QStringLiteral("a"));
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

    links.search(QStringLiteral("b"));
    emit source().quotesReady(source().lastId, {}, 0, QStringLiteral("no network"));
    QVERIFY(!links.searched());
    QCOMPARE(links.error(), QStringLiteral("no network"));
}

void AssetLinkTest::lateAnswersAreIgnored()
{
    AssetLinkController links;
    links.search(QStringLiteral("ab"));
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

    links.search(QStringLiteral("c"));
    const int search = source().lastId;
    links.reset();
    emit source().quotesReady(search, {quote(QStringLiteral("C"), Market::AssetClass::Stock)}, 1, {});
    QVERIFY(links.results().isEmpty());
}

void AssetLinkTest::onlinePricesAreRead()
{
    AssetLinkController links;
    QSignalSpy spy(&links, &AssetLinkController::pricesReady);
    links.fetchPrices({QStringLiteral("CW8.PA"), QStringLiteral("GONE")});
    QVERIFY(links.fetching());
    QCOMPARE(source().priced.size(), qsizetype(2));
    emit source().quotesReady(source().lastId, {quote(QStringLiteral("CW8.PA"), Market::AssetClass::Etf, 673.99),
                                                quote(QStringLiteral("GONE"), Market::AssetClass::Etf)}, 2, {});
    QVERIFY(!links.fetching());
    QCOMPARE(spy.size(), qsizetype(1));
    const QVariantMap prices = spy.first().first().toMap();
    QCOMPARE(prices.size(), qsizetype(1)); // no price: not in the map
    QCOMPARE(prices.value(QStringLiteral("CW8.PA")).toDouble(), 673.99);

    // The form was closed: the answer changes nothing.
    links.fetchPrices({QStringLiteral("CW8.PA")});
    const int late = source().lastId;
    links.reset();
    emit source().quotesReady(late, {quote(QStringLiteral("CW8.PA"), Market::AssetClass::Etf, 1.0)}, 1, {});
    QCOMPARE(spy.size(), qsizetype(1));

    // The text of a price field: read back as the same number.
    const InvestmentsController page;
    double value = 0;
    QVERIFY(InvestmentsController::parseNumber(page.priceFieldText(1673.99), value));
    QCOMPARE(value, 1673.99);
    QVERIFY(page.priceFieldText(Market::kNoValue).isEmpty());
}

QTEST_GUILESS_MAIN(AssetLinkTest)
#include "asset_link_test.moc"
