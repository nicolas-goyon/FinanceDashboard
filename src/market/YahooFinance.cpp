#include "market/YahooFinance.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QMap>
#include <QRegularExpression>
#include <QTime>
#include <QTimeZone>
#include <QUrlQuery>

#include <algorithm>

namespace YahooFinance {

namespace {

const QString kApiHost = QStringLiteral("https://query1.finance.yahoo.com");
// The end of the codes of the app for one gram of a metal (metals()).
const QString kGramSuffix = QStringLiteral("/g");
const QString kSiteHost = QStringLiteral("https://finance.yahoo.com");
constexpr qint64 kMsPerSecond = 1000;

// A number of the answer, or NaN when the field is missing or not a number.
double numberOf(const QJsonObject& object, const QString& key)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toDouble() : Market::kNoValue;
}

QString textOf(const QJsonObject& object, const QString& key)
{
    const QJsonValue value = object.value(key);
    return value.isString() ? value.toString().trimmed() : QString();
}

// The first text that is not empty.
QString firstText(const QJsonObject& object, std::initializer_list<const char*> keys)
{
    for (const char* key : keys) {
        const QString text = textOf(object, QLatin1String(key));
        if (!text.isEmpty()) {
            return text;
        }
    }
    return {};
}

bool readObject(const QByteArray& json, QJsonObject& root, QString& error)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        error = parseError.error != QJsonParseError::NoError ? parseError.errorString()
                                                             : QStringLiteral("not a JSON object");
        return false;
    }
    root = document.object();
    return true;
}

QUrl apiUrl(const QString& path, const QUrlQuery& query)
{
    QUrl url(kApiHost + path);
    url.setQuery(query);
    return url;
}

// Yahoo gives the prices as 32-bit numbers: 184.84 comes as 184.8399963. Such a
// number has 7 correct digits.
double withoutNoise(double price)
{
    constexpr int kDigits = 7;
    return QString::number(price, 'g', kDigits).toDouble();
}

// The "type" of a lookup.
QString lookupType(Market::AssetClass assetClass)
{
    using Market::AssetClass;
    switch (assetClass) {
    case AssetClass::Stock: return QStringLiteral("equity");
    case AssetClass::Etf: return QStringLiteral("etf");
    case AssetClass::Fund: return QStringLiteral("mutualfund");
    case AssetClass::Index: return QStringLiteral("index");
    case AssetClass::Crypto: return QStringLiteral("cryptocurrency");
    case AssetClass::Metal:
    case AssetClass::Other: break;
    }
    return QStringLiteral("all");
}

// The name of a market for its code: a lookup gives only the code. An unknown
// code stays.
QString exchangeName(const QString& code)
{
    static const QHash<QString, QString> kNames = {
        {QStringLiteral("PAR"), QStringLiteral("Paris")},     {QStringLiteral("AMS"), QStringLiteral("Amsterdam")},
        {QStringLiteral("BRU"), QStringLiteral("Brussels")},  {QStringLiteral("LIS"), QStringLiteral("Lisbon")},
        {QStringLiteral("GER"), QStringLiteral("XETRA")},     {QStringLiteral("FRA"), QStringLiteral("Frankfurt")},
        {QStringLiteral("MUN"), QStringLiteral("Munich")},    {QStringLiteral("HAM"), QStringLiteral("Hamburg")},
        {QStringLiteral("DUS"), QStringLiteral("Dusseldorf")}, {QStringLiteral("HAN"), QStringLiteral("Hanover")},
        {QStringLiteral("STU"), QStringLiteral("Stuttgart")}, {QStringLiteral("BER"), QStringLiteral("Berlin")},
        {QStringLiteral("LSE"), QStringLiteral("London")},    {QStringLiteral("MIL"), QStringLiteral("Milan")},
        {QStringLiteral("EBS"), QStringLiteral("Swiss")},     {QStringLiteral("MCE"), QStringLiteral("Madrid")},
        {QStringLiteral("VIE"), QStringLiteral("Vienna")},    {QStringLiteral("NYQ"), QStringLiteral("NYSE")},
        {QStringLiteral("PCX"), QStringLiteral("NYSEArca")},  {QStringLiteral("NMS"), QStringLiteral("NASDAQ")},
        {QStringLiteral("NGM"), QStringLiteral("NASDAQ")},    {QStringLiteral("NCM"), QStringLiteral("NASDAQ")},
        {QStringLiteral("PNK"), QStringLiteral("OTC Markets")},
    };
    return kNames.value(code, code);
}

KnownSymbol known(const char* symbol, const char* name, const char* currency, const char* exchange)
{
    return KnownSymbol{QString::fromUtf8(symbol), QString::fromUtf8(name), QString::fromUtf8(currency),
                       QString::fromUtf8(exchange)};
}

} // namespace

const QVector<ListDefinition>& lists()
{
    using Market::AssetClass;
    // The pages of the lists were checked on finance.yahoo.com on 2026-12-16.
    static const QVector<ListDefinition> all = {
        {QStringLiteral("eu_stocks"), AssetClass::Stock, false, QString()},
        {QStringLiteral("most_actives"), AssetClass::Stock, true, QStringLiteral("/markets/stocks/most-active/")},
        {QStringLiteral("day_gainers"), AssetClass::Stock, true, QStringLiteral("/markets/stocks/gainers/")},
        {QStringLiteral("day_losers"), AssetClass::Stock, true, QStringLiteral("/markets/stocks/losers/")},
        {QStringLiteral("undervalued_large_caps"), AssetClass::Stock, true, QString()},
        {QStringLiteral("growth_technology_stocks"), AssetClass::Stock, true, QString()},
        {QStringLiteral("eu_etfs"), AssetClass::Etf, false, QString()},
        {QStringLiteral("most_actives_etfs"), AssetClass::Etf, true, QStringLiteral("/markets/etfs/most-active/")},
        {QStringLiteral("top_etfs_us"), AssetClass::Etf, true, QStringLiteral("/markets/etfs/top/")},
        {QStringLiteral("day_gainers_etfs"), AssetClass::Etf, true, QStringLiteral("/markets/etfs/gainers/")},
        {QStringLiteral("top_mutual_funds"), AssetClass::Fund, true, QStringLiteral("/markets/mutualfunds/top/")},
        {QStringLiteral("solid_large_growth_funds"), AssetClass::Fund, true, QString()},
        {QStringLiteral("world_indices"), AssetClass::Index, false, QStringLiteral("/markets/world-indices/")},
        {QStringLiteral("all_cryptocurrencies_us"), AssetClass::Crypto, true, QStringLiteral("/markets/crypto/all/")},
    };
    return all;
}

QVector<ListDefinition> listsOf(Market::AssetClass assetClass)
{
    QVector<ListDefinition> result;
    for (const ListDefinition& list : lists()) {
        if (list.assetClass == assetClass) {
            result.append(list);
        }
    }
    return result;
}

const ListDefinition* findList(const QString& id)
{
    for (const ListDefinition& list : lists()) {
        if (list.id == id) {
            return &list;
        }
    }
    return nullptr;
}

QVector<KnownSymbol> knownSymbols(const QString& listId)
{
    // The names and the markets are those of Yahoo Finance on 2026-12-16
    // (v8/finance/chart, meta.longName), shortened. At most kMaxSparkSymbols
    // codes in a list: one spark call reads the whole list.
    if (listId == QLatin1String("eu_etfs")) {
        return {
            known("CW8.PA", "Amundi MSCI World Swap UCITS ETF EUR Acc", "EUR", "Paris"),
            known("EWLD.PA", "Amundi MSCI World Swap UCITS ETF EUR Dist", "EUR", "Paris"),
            known("WPEA.PA", "iShares MSCI World Swap PEA UCITS ETF", "EUR", "Paris"),
            known("PSP5.PA", "Amundi PEA S&P 500 UCITS ETF Acc", "EUR", "Paris"),
            known("ESE.PA", "BNP Paribas Easy S&P 500 UCITS ETF EUR C", "EUR", "Paris"),
            known("PUST.PA", "Amundi PEA Nasdaq-100 UCITS ETF Acc", "EUR", "Paris"),
            known("PAEEM.PA", "Amundi PEA Émergent (MSCI Emerging) ESG Transition UCITS ETF Acc", "EUR", "Paris"),
            known("AEEM.PA", "Amundi MSCI Emerging Markets Swap UCITS ETF EUR Acc", "EUR", "Paris"),
            known("PCEU.PA", "Amundi PEA MSCI Europe UCITS ETF Acc", "EUR", "Paris"),
            known("MEUD.PA", "Amundi Core Stoxx Europe 600 UCITS ETF Acc", "EUR", "Paris"),
            known("C40.PA", "Amundi CAC 40 ESG UCITS ETF DR - EUR (C)", "EUR", "Paris"),
            known("PTPXE.PA", "Amundi PEA Japon (TOPIX) UCITS ETF EUR Acc", "EUR", "Paris"),
            known("RS2K.PA", "Amundi Russell 2000 ETF-C EUR", "EUR", "Paris"),
            known("IWDA.AS", "iShares Core MSCI World UCITS ETF USD (Acc)", "EUR", "Amsterdam"),
            known("EUNL.DE", "iShares Core MSCI World UCITS ETF USD (Acc)", "EUR", "XETRA"),
            known("VWCE.DE", "Vanguard FTSE All-World UCITS ETF USD Accumulation", "EUR", "XETRA"),
            known("SXR8.DE", "iShares Core S&P 500 UCITS ETF USD (Acc)", "EUR", "XETRA"),
            known("EQQQ.DE", "Invesco EQQQ NASDAQ-100 UCITS ETF", "EUR", "XETRA"),
            known("IS3N.DE", "iShares Core MSCI EM IMI UCITS ETF USD (Acc)", "EUR", "XETRA"),
            known("EIMI.L", "iShares Core MSCI EM IMI UCITS ETF USD (Acc)", "USD", "LSE"),
        };
    }
    if (listId == QLatin1String("eu_stocks")) {
        return {
            known("MC.PA", "LVMH Moët Hennessy - Louis Vuitton", "EUR", "Paris"),
            known("TTE.PA", "TotalEnergies SE", "EUR", "Paris"),
            known("OR.PA", "L'Oréal S.A.", "EUR", "Paris"),
            known("SAN.PA", "Sanofi", "EUR", "Paris"),
            known("AIR.PA", "Airbus SE", "EUR", "Paris"),
            known("SU.PA", "Schneider Electric S.E.", "EUR", "Paris"),
            known("BNP.PA", "BNP Paribas SA", "EUR", "Paris"),
            known("AI.PA", "L'Air Liquide S.A.", "EUR", "Paris"),
            known("RMS.PA", "Hermès International", "EUR", "Paris"),
            known("EL.PA", "EssilorLuxottica", "EUR", "Paris"),
            known("SAF.PA", "Safran SA", "EUR", "Paris"),
            known("CS.PA", "AXA SA", "EUR", "Paris"),
            known("DG.PA", "Vinci SA", "EUR", "Paris"),
            known("BN.PA", "Danone S.A.", "EUR", "Paris"),
            known("KER.PA", "Kering SA", "EUR", "Paris"),
            known("ASML.AS", "ASML Holding N.V.", "EUR", "Amsterdam"),
            known("SAP.DE", "SAP SE", "EUR", "XETRA"),
            known("SIE.DE", "Siemens AG", "EUR", "XETRA"),
            known("ALV.DE", "Allianz SE", "EUR", "XETRA"),
            known("NESN.SW", "Nestlé S.A.", "CHF", "Swiss"),
        };
    }
    if (listId == QLatin1String("world_indices")) {
        return {
            known("^FCHI", "CAC 40", "EUR", "Paris"),
            known("^STOXX50E", "Euro Stoxx 50", "EUR", "Zurich"),
            known("^GDAXI", "DAX", "EUR", "XETRA"),
            known("^AEX", "AEX", "EUR", "Amsterdam"),
            known("^SSMI", "SMI", "CHF", "Swiss"),
            known("^FTSE", "FTSE 100", "GBP", "FTSE Index"),
            known("^GSPC", "S&P 500", "USD", "SNP"),
            known("^IXIC", "Nasdaq Composite", "USD", "Nasdaq GIDS"),
            known("^DJI", "Dow Jones Industrial Average", "USD", "DJI"),
            known("^N225", "Nikkei 225", "JPY", "Osaka"),
            known("^HSI", "Hang Seng Index", "HKD", "HKSE"),
            known("^990100-USD-STRD", "MSCI World", "USD", "MSCI"),
        };
    }
    return {};
}

// ── Metals ───────────────────────────────────────────────────────────────────

const QVector<MetalSymbol>& metals()
{
    static const QStringList kGold{QStringLiteral("gold"), QStringLiteral("or"), QStringLiteral("xau")};
    static const QVector<MetalSymbol> all = {
        {Metal::Gold, QStringLiteral("PAXG-USD/g"), kGold},
        {Metal::GoldFuture, QStringLiteral("GC=F/g"), kGold},
        {Metal::Silver, QStringLiteral("SI=F/g"),
         {QStringLiteral("silver"), QStringLiteral("argent"), QStringLiteral("xag")}},
        {Metal::Platinum, QStringLiteral("PL=F/g"),
         {QStringLiteral("platinum"), QStringLiteral("platine"), QStringLiteral("xpt")}},
        {Metal::Palladium, QStringLiteral("PA=F/g"), {QStringLiteral("palladium"), QStringLiteral("xpd")}},
    };
    return all;
}

QVector<MetalSymbol> metalsOf(const QString& text)
{
    constexpr qsizetype kMaxWords = 2;
    static const QRegularExpression kNoLetter(QStringLiteral("[^\\p{L}\\p{N}]+"));
    const QStringList words = text.toLower().split(kNoLetter, Qt::SkipEmptyParts);
    QVector<MetalSymbol> result;
    if (words.size() > kMaxWords) {
        return result;
    }
    for (const MetalSymbol& metal : metals()) {
        if (std::any_of(words.cbegin(), words.cend(),
                        [&metal](const QString& word) { return metal.words.contains(word); })) {
            result.append(metal);
        }
    }
    return result;
}

Market::PriceUnit priceUnit(const QString& symbol)
{
    // The codes of Yahoo for one ounce of a metal.
    static const QStringList kOunces{
        QStringLiteral("PAXG-USD"), QStringLiteral("XAUT-USD"), QStringLiteral("GC=F"), QStringLiteral("MGC=F"),
        QStringLiteral("1OZ=F"), QStringLiteral("QO=F"), QStringLiteral("SI=F"), QStringLiteral("SIL=F"),
        QStringLiteral("QI=F"), QStringLiteral("PL=F"), QStringLiteral("PA=F"),
    };
    if (symbol.endsWith(kGramSuffix)) {
        return Market::PriceUnit::Gram;
    }
    return kOunces.contains(symbol) ? Market::PriceUnit::Ounce : Market::PriceUnit::One;
}

QString sourceSymbol(const QString& symbol)
{
    const QString code = symbol.trimmed();
    return code.endsWith(kGramSuffix) ? code.chopped(kGramSuffix.size()) : code;
}

double unitPrice(double price, const QString& symbol)
{
    constexpr double kGramsPerOunce = 31.1034768; // the troy ounce
    return priceUnit(symbol) == Market::PriceUnit::Gram ? price / kGramsPerOunce : price;
}

void toUnit(Market::History& history, const QString& symbol)
{
    if (priceUnit(symbol) != Market::PriceUnit::Gram) {
        return;
    }
    history.symbol = symbol;
    history.assetClass = Market::AssetClass::Metal;
    for (double* price : {&history.price, &history.previousClose, &history.fiftyTwoWeekLow, &history.fiftyTwoWeekHigh}) {
        *price = unitPrice(*price, symbol);
    }
    for (double& close : history.closes) {
        close = unitPrice(close, symbol);
    }
}

// ── Addresses ────────────────────────────────────────────────────────────────

QUrl searchUrl(const QString& text, int count)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), text.trimmed());
    query.addQueryItem(QStringLiteral("quotesCount"), QString::number(count));
    query.addQueryItem(QStringLiteral("newsCount"), QStringLiteral("0"));
    query.addQueryItem(QStringLiteral("listsCount"), QStringLiteral("0"));
    return apiUrl(QStringLiteral("/v1/finance/search"), query);
}

QUrl lookupUrl(const QString& text, Market::AssetClass assetClass, int count)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("query"), text.trimmed());
    query.addQueryItem(QStringLiteral("type"), lookupType(assetClass));
    query.addQueryItem(QStringLiteral("start"), QStringLiteral("0"));
    query.addQueryItem(QStringLiteral("count"), QString::number(count));
    // Plain numbers, not { raw, fmt }.
    query.addQueryItem(QStringLiteral("formatted"), QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("fetchPricingData"), QStringLiteral("true"));
    return apiUrl(QStringLiteral("/v1/finance/lookup"), query);
}

QString searchText(const QString& text)
{
    // The two letters of a market in the codes of the brokers and of the data
    // terminals, and the end of the codes of Yahoo for this market.
    static const QHash<QString, QString> kSuffixes = {
        {QStringLiteral("FP"), QStringLiteral(".PA")}, {QStringLiteral("NA"), QStringLiteral(".AS")},
        {QStringLiteral("BB"), QStringLiteral(".BR")}, {QStringLiteral("GY"), QStringLiteral(".DE")},
        {QStringLiteral("GR"), QStringLiteral(".DE")}, {QStringLiteral("IM"), QStringLiteral(".MI")},
        {QStringLiteral("SM"), QStringLiteral(".MC")}, {QStringLiteral("PL"), QStringLiteral(".LS")},
        {QStringLiteral("SW"), QStringLiteral(".SW")}, {QStringLiteral("SE"), QStringLiteral(".SW")},
        {QStringLiteral("LN"), QStringLiteral(".L")},  {QStringLiteral("US"), QString()},
    };
    static const QRegularExpression kCode(QStringLiteral("^([A-Z0-9]{1,6})[-:]([A-Z]{2})$"));
    const QRegularExpressionMatch match = kCode.match(text.trimmed().toUpper());
    if (!match.hasMatch() || !kSuffixes.contains(match.captured(2))) {
        return text.trimmed();
    }
    return match.captured(1) + kSuffixes.value(match.captured(2));
}

QString parisSymbol(const QString& text)
{
    static const QRegularExpression kCode(QStringLiteral("^[A-Z0-9]{1,5}$"));
    const QString code = text.trimmed().toUpper();
    return kCode.match(code).hasMatch() ? code + QStringLiteral(".PA") : QString();
}

bool isIsin(const QString& text)
{
    static const QRegularExpression kIsin(QStringLiteral("^[A-Z]{2}[A-Z0-9]{9}[0-9]$"));
    return kIsin.match(text.trimmed().toUpper()).hasMatch();
}

QUrl screenerUrl(const QString& screenerId, int start, int count)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("scrIds"), screenerId);
    query.addQueryItem(QStringLiteral("start"), QString::number(start));
    query.addQueryItem(QStringLiteral("count"), QString::number(count));
    return apiUrl(QStringLiteral("/v1/finance/screener/predefined/saved"), query);
}

QUrl sparkUrl(const QStringList& symbols)
{
    QStringList codes;
    for (const QString& symbol : symbols.mid(0, kMaxSparkSymbols)) {
        codes.append(sourceSymbol(symbol));
    }
    codes.removeDuplicates();
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("symbols"), codes.join(QLatin1Char(',')));
    query.addQueryItem(QStringLiteral("range"), QStringLiteral("5d"));
    query.addQueryItem(QStringLiteral("interval"), QStringLiteral("1d"));
    // v7, not v8: it also gives the currency of each price.
    return apiUrl(QStringLiteral("/v7/finance/spark"), query);
}

QString intervalOf(Market::Range range)
{
    switch (range) {
    case Market::Range::YearToDate:
    case Market::Range::Month1:
    case Market::Range::Month3:
    case Market::Range::Month6:
    case Market::Range::Year1: return QStringLiteral("1d");
    case Market::Range::Year5: return QStringLiteral("1wk");
    case Market::Range::Max: return QStringLiteral("1mo");
    }
    return QStringLiteral("1d");
}

QUrl chartUrl(const QString& symbol, Market::Range range)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("range"), Market::rangeKey(range));
    query.addQueryItem(QStringLiteral("interval"), intervalOf(range));
    QUrl url(kApiHost);
    // The code is one segment of the path: "^FCHI" → "%5EFCHI".
    url.setPath(QStringLiteral("/v8/finance/chart/") + sourceSymbol(symbol));
    url.setQuery(query);
    return url;
}

QUrl dayChartUrl(const QString& symbol, const QDate& date)
{
    return daysChartUrl(symbol, date, date);
}

QUrl daysChartUrl(const QString& symbol, const QDate& from, const QDate& to)
{
    const auto seconds = [](const QDate& day) {
        return QString::number(QDateTime(day, QTime(0, 0), QTimeZone::UTC).toSecsSinceEpoch());
    };
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("period1"), seconds(from.addDays(-kDayPriceSpan)));
    // Two days after: the day of a market can end after the day in UTC.
    // parseDayPrices() leaves out the prices after `to`.
    query.addQueryItem(QStringLiteral("period2"), seconds(to.addDays(2)));
    query.addQueryItem(QStringLiteral("interval"), QStringLiteral("1d"));
    QUrl url(kApiHost);
    url.setPath(QStringLiteral("/v8/finance/chart/") + sourceSymbol(symbol));
    url.setQuery(query);
    return url;
}

QString rateSymbol(const QString& currency)
{
    return QStringLiteral("EUR%1=X").arg(currency);
}

QUrl quotePageUrl(const QString& symbol)
{
    QUrl url(kSiteHost);
    url.setPath(QStringLiteral("/quote/%1/").arg(sourceSymbol(symbol)));
    return url;
}

QUrl historyPageUrl(const QString& symbol)
{
    QUrl url(kSiteHost);
    url.setPath(QStringLiteral("/quote/%1/history/").arg(sourceSymbol(symbol)));
    return url;
}

QUrl listPageUrl(const QString& listId)
{
    const ListDefinition* list = findList(listId);
    if (list == nullptr) {
        return QUrl(kSiteHost);
    }
    return list->pagePath.isEmpty() ? assetClassPageUrl(list->assetClass) : QUrl(kSiteHost + list->pagePath);
}

QUrl assetClassPageUrl(Market::AssetClass assetClass)
{
    switch (assetClass) {
    case Market::AssetClass::Stock: return QUrl(kSiteHost + QStringLiteral("/markets/stocks/most-active/"));
    case Market::AssetClass::Etf: return QUrl(kSiteHost + QStringLiteral("/markets/etfs/most-active/"));
    case Market::AssetClass::Fund: return QUrl(kSiteHost + QStringLiteral("/markets/mutualfunds/top/"));
    case Market::AssetClass::Index: return QUrl(kSiteHost + QStringLiteral("/markets/world-indices/"));
    case Market::AssetClass::Crypto: return QUrl(kSiteHost + QStringLiteral("/markets/crypto/all/"));
    case Market::AssetClass::Metal:
    case Market::AssetClass::Other: break;
    }
    return QUrl(kSiteHost + QStringLiteral("/markets/"));
}

QUrl searchPageUrl(const QString& text)
{
    QUrl url(kSiteHost);
    url.setPath(QStringLiteral("/lookup/"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("s"), searchText(text));
    url.setQuery(query);
    return url;
}

// ── Answers ──────────────────────────────────────────────────────────────────

Market::AssetClass assetClassFromQuoteType(const QString& quoteType)
{
    const QString type = quoteType.toUpper();
    if (type == QLatin1String("EQUITY")) {
        return Market::AssetClass::Stock;
    }
    if (type == QLatin1String("ETF")) {
        return Market::AssetClass::Etf;
    }
    if (type == QLatin1String("MUTUALFUND")) {
        return Market::AssetClass::Fund;
    }
    if (type == QLatin1String("INDEX")) {
        return Market::AssetClass::Index;
    }
    if (type == QLatin1String("CRYPTOCURRENCY")) {
        return Market::AssetClass::Crypto;
    }
    return Market::AssetClass::Other;
}

QString regionOfStock(const QString& symbol)
{
    static const QHash<QString, QString> kRegions = [] {
        const QHash<QString, QStringList> markets = {
            {QStringLiteral("france"), {"PA"}},
            {QStringLiteral("europe"), {"AS", "BR", "LS", "IR", "DE", "F", "MU", "SG", "DU", "HM", "HA", "BE", "MI", "MC",
                                        "SW", "L", "CO", "ST", "OL", "HE", "VI", "AT", "IC", "WA", "PR", "BD"}},
            {QStringLiteral("asia"), {"T", "HK", "KS", "KQ", "TW", "TWO", "SI", "AX", "NZ"}},
            {QStringLiteral("emerging"), {"SS", "SZ", "NS", "BO", "JK", "KL", "BK", "SA", "MX", "BA", "SN", "JO", "IS", "SR", "QA"}},
            {QStringLiteral("other"), {"TO", "V", "CN", "NE", "TA"}},
        };
        QHash<QString, QString> regions;
        for (auto it = markets.cbegin(); it != markets.cend(); ++it) {
            for (const QString& market : it.value()) {
                regions.insert(market, it.key());
            }
        }
        return regions;
    }();
    const qsizetype dot = symbol.lastIndexOf(QLatin1Char('.'));
    return dot < 0 ? QStringLiteral("united_states") : kRegions.value(symbol.mid(dot + 1).toUpper());
}

QString sectorKey(const QString& sector)
{
    static const QHash<QString, QString> kSectors = {
        {QStringLiteral("Technology"), QStringLiteral("technology")},
        {QStringLiteral("Financial Services"), QStringLiteral("financial")},
        {QStringLiteral("Healthcare"), QStringLiteral("healthcare")},
        {QStringLiteral("Consumer Cyclical"), QStringLiteral("consumer_cyclical")},
        {QStringLiteral("Consumer Defensive"), QStringLiteral("consumer_defensive")},
        {QStringLiteral("Industrials"), QStringLiteral("industrials")},
        {QStringLiteral("Energy"), QStringLiteral("energy")},
        {QStringLiteral("Utilities"), QStringLiteral("utilities")},
        {QStringLiteral("Communication Services"), QStringLiteral("communication")},
        {QStringLiteral("Basic Materials"), QStringLiteral("materials")},
        {QStringLiteral("Real Estate"), QStringLiteral("real_estate")},
    };
    return kSectors.value(sector);
}

bool parseSearch(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error)
{
    QJsonObject root;
    if (!readObject(json, root, error)) {
        return false;
    }
    if (!root.value(QStringLiteral("quotes")).isArray()) {
        error = QStringLiteral("no \"quotes\" list");
        return false;
    }
    quotes.clear();
    const QJsonArray items = root.value(QStringLiteral("quotes")).toArray();
    for (const QJsonValue& item : items) {
        const QJsonObject object = item.toObject();
        Market::Quote quote;
        quote.symbol = textOf(object, QStringLiteral("symbol"));
        // The search also gives entries that are not assets of Yahoo (no code).
        if (quote.symbol.isEmpty()) {
            continue;
        }
        quote.name = firstText(object, {"longname", "shortname"});
        if (quote.name.isEmpty()) {
            quote.name = quote.symbol;
        }
        quote.assetClass = assetClassFromQuoteType(textOf(object, QStringLiteral("quoteType")));
        quote.exchange = firstText(object, {"exchDisp", "exchange"});
        if (quote.assetClass == Market::AssetClass::Stock) {
            quote.region = regionOfStock(quote.symbol);
            quote.sector = sectorKey(textOf(object, QStringLiteral("sector")));
        }
        quotes.append(quote);
    }
    return true;
}

bool parseLookup(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error)
{
    QJsonObject root;
    if (!readObject(json, root, error)) {
        return false;
    }
    const QJsonObject finance = root.value(QStringLiteral("finance")).toObject();
    const QJsonArray results = finance.value(QStringLiteral("result")).toArray();
    if (results.isEmpty()) {
        const QJsonObject apiError = finance.value(QStringLiteral("error")).toObject();
        error = apiError.isEmpty() ? QStringLiteral("no result")
                                   : textOf(apiError, QStringLiteral("description"));
        return false;
    }
    quotes.clear();
    const QJsonArray items = results.first().toObject().value(QStringLiteral("documents")).toArray();
    for (const QJsonValue& item : items) {
        const QJsonObject object = item.toObject();
        Market::Quote quote;
        quote.symbol = textOf(object, QStringLiteral("symbol"));
        if (quote.symbol.isEmpty()) {
            continue;
        }
        quote.name = textOf(object, QStringLiteral("shortName")).simplified();
        if (quote.name.isEmpty()) {
            quote.name = quote.symbol;
        }
        quote.assetClass = assetClassFromQuoteType(textOf(object, QStringLiteral("quoteType")));
        quote.exchange = exchangeName(textOf(object, QStringLiteral("exchange")));
        quote.price = numberOf(object, QStringLiteral("regularMarketPrice"));
        quote.changePercent = numberOf(object, QStringLiteral("regularMarketPercentChange"));
        quotes.append(quote);
    }
    return true;
}

void takeNames(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& named)
{
    for (Market::Quote& quote : quotes) {
        const auto it = std::find_if(named.cbegin(), named.cend(),
                                     [&quote](const Market::Quote& other) { return other.symbol == quote.symbol; });
        if (it != named.cend()) {
            quote.name = it->name;
            quote.exchange = it->exchange;
        }
    }
}

void addSameName(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& found)
{
    if (quotes.isEmpty()) {
        return;
    }
    const QString name = quotes.first().name;
    for (const Market::Quote& quote : found) {
        const bool known = std::any_of(quotes.cbegin(), quotes.cend(),
                                       [&quote](const Market::Quote& other) { return other.symbol == quote.symbol; });
        if (!known && quote.name == name) {
            quotes.append(quote);
        }
    }
}

void putFirst(QVector<Market::Quote>& quotes, const QVector<Market::Quote>& found, const QString& symbol)
{
    const auto isSymbol = [&symbol](const Market::Quote& quote) { return quote.symbol == symbol; };
    const auto it = std::find_if(found.cbegin(), found.cend(), isSymbol);
    if (it == found.cend()) {
        return;
    }
    const Market::Quote quote = *it;
    quotes.removeIf(isSymbol);
    quotes.prepend(quote);
}

bool parseScreener(const QByteArray& json, QVector<Market::Quote>& quotes, int& total, QString& error)
{
    QJsonObject root;
    if (!readObject(json, root, error)) {
        return false;
    }
    const QJsonObject finance = root.value(QStringLiteral("finance")).toObject();
    const QJsonArray results = finance.value(QStringLiteral("result")).toArray();
    if (results.isEmpty()) {
        const QJsonObject apiError = finance.value(QStringLiteral("error")).toObject();
        error = apiError.isEmpty() ? QStringLiteral("no result")
                                   : textOf(apiError, QStringLiteral("description"));
        return false;
    }
    const QJsonObject result = results.first().toObject();
    total = result.value(QStringLiteral("total")).toInt();
    quotes.clear();
    const QJsonArray items = result.value(QStringLiteral("quotes")).toArray();
    for (const QJsonValue& item : items) {
        const QJsonObject object = item.toObject();
        Market::Quote quote;
        quote.symbol = textOf(object, QStringLiteral("symbol"));
        if (quote.symbol.isEmpty()) {
            continue;
        }
        quote.name = firstText(object, {"longName", "shortName", "displayName"});
        if (quote.name.isEmpty()) {
            quote.name = quote.symbol;
        }
        quote.assetClass = assetClassFromQuoteType(textOf(object, QStringLiteral("quoteType")));
        quote.exchange = firstText(object, {"fullExchangeName", "exchange"});
        quote.currency = textOf(object, QStringLiteral("currency"));
        quote.price = numberOf(object, QStringLiteral("regularMarketPrice"));
        quote.changePercent = numberOf(object, QStringLiteral("regularMarketChangePercent"));
        quote.volume = numberOf(object, QStringLiteral("regularMarketVolume"));
        quote.marketCap = numberOf(object, QStringLiteral("marketCap"));
        quote.fiftyTwoWeekChangePercent = numberOf(object, QStringLiteral("fiftyTwoWeekChangePercent"));
        quote.fiftyTwoWeekLow = numberOf(object, QStringLiteral("fiftyTwoWeekLow"));
        quote.fiftyTwoWeekHigh = numberOf(object, QStringLiteral("fiftyTwoWeekHigh"));
        quote.trailingPe = numberOf(object, QStringLiteral("trailingPE"));
        quote.dividendYield = numberOf(object, QStringLiteral("dividendYield"));
        quote.expenseRatio = numberOf(object, QStringLiteral("netExpenseRatio"));
        quote.netAssets = numberOf(object, QStringLiteral("netAssets"));
        quote.ytdReturn = numberOf(object, QStringLiteral("ytdReturn"));
        quotes.append(quote);
    }
    if (total < quotes.size()) {
        total = static_cast<int>(quotes.size());
    }
    return true;
}

bool parseSpark(const QByteArray& json, QVector<Market::Quote>& quotes, QString& error)
{
    QJsonObject root;
    if (!readObject(json, root, error)) {
        return false;
    }
    QHash<QString, QJsonObject> answers;
    const QJsonArray results = root.value(QStringLiteral("spark")).toObject().value(QStringLiteral("result")).toArray();
    for (const QJsonValue& result : results) {
        answers.insert(textOf(result.toObject(), QStringLiteral("symbol")),
                       result.toObject().value(QStringLiteral("response")).toArray().first().toObject());
    }
    for (Market::Quote& quote : quotes) {
        const QJsonObject entry = answers.value(sourceSymbol(quote.symbol));
        if (entry.isEmpty()) {
            continue;
        }
        const QJsonObject meta = entry.value(QStringLiteral("meta")).toObject();
        const QString currency = textOf(meta, QStringLiteral("currency"));
        if (!currency.isEmpty()) {
            quote.currency = currency;
        }
        // The closes of the last days; the last one is the price.
        const QJsonArray closes = entry.value(QStringLiteral("indicators")).toObject().value(QStringLiteral("quote"))
                                      .toArray().first().toObject().value(QStringLiteral("close")).toArray();
        double last = Market::kNoValue;
        double before = Market::kNoValue;
        for (const QJsonValue& close : closes) {
            if (close.isDouble()) {
                before = last;
                last = close.toDouble();
            }
        }
        const double fullDayPrice = numberOf(meta, QStringLiteral("fulldayPrice"));
        quote.price = unitPrice(Market::hasValue(fullDayPrice) ? fullDayPrice : last, quote.symbol);
        const double fullDayChange = numberOf(meta, QStringLiteral("fulldayChangePercent"));
        if (Market::hasValue(fullDayChange)) {
            quote.changePercent = fullDayChange;
        } else if (Market::hasValue(before) && before != 0.0 && Market::hasValue(last)) {
            quote.changePercent = (last - before) / before * 100.0; // NOLINT(readability-magic-numbers) — percent
        }
    }
    return true;
}

bool parseChart(const QByteArray& json, Market::History& history, QString& error)
{
    QJsonObject root;
    if (!readObject(json, root, error)) {
        return false;
    }
    const QJsonObject chart = root.value(QStringLiteral("chart")).toObject();
    const QJsonArray results = chart.value(QStringLiteral("result")).toArray();
    if (results.isEmpty()) {
        const QJsonObject apiError = chart.value(QStringLiteral("error")).toObject();
        error = apiError.isEmpty() ? QStringLiteral("no result")
                                   : textOf(apiError, QStringLiteral("description"));
        return false;
    }
    const QJsonObject result = results.first().toObject();
    const QJsonObject meta = result.value(QStringLiteral("meta")).toObject();
    history = Market::History{};
    history.symbol = textOf(meta, QStringLiteral("symbol"));
    history.name = firstText(meta, {"longName", "shortName"});
    if (history.name.isEmpty()) {
        history.name = history.symbol;
    }
    history.exchange = firstText(meta, {"fullExchangeName", "exchangeName"});
    history.currency = textOf(meta, QStringLiteral("currency"));
    history.assetClass = assetClassFromQuoteType(textOf(meta, QStringLiteral("instrumentType")));
    history.price = numberOf(meta, QStringLiteral("regularMarketPrice"));
    history.previousClose = numberOf(meta, QStringLiteral("chartPreviousClose"));
    history.fiftyTwoWeekLow = numberOf(meta, QStringLiteral("fiftyTwoWeekLow"));
    history.fiftyTwoWeekHigh = numberOf(meta, QStringLiteral("fiftyTwoWeekHigh"));
    history.interval = textOf(meta, QStringLiteral("dataGranularity"));

    const QJsonArray times = result.value(QStringLiteral("timestamp")).toArray();
    const QJsonArray quoteList = result.value(QStringLiteral("indicators")).toObject()
                                     .value(QStringLiteral("quote")).toArray();
    const QJsonArray closes = quoteList.isEmpty() ? QJsonArray()
                                                  : quoteList.first().toObject().value(QStringLiteral("close")).toArray();
    const qsizetype count = std::min(times.size(), closes.size());
    history.times.reserve(count);
    history.closes.reserve(count);
    for (qsizetype i = 0; i < count; ++i) {
        // A day with no trade has a null close: no point.
        if (!times.at(i).isDouble() || !closes.at(i).isDouble()) {
            continue;
        }
        history.times.append(static_cast<qint64>(times.at(i).toDouble()) * kMsPerSecond);
        history.closes.append(closes.at(i).toDouble());
    }
    if (!Market::hasValue(history.price) && !history.closes.isEmpty()) {
        history.price = history.closes.last();
    }
    return true;
}

bool parseDayPrices(const QByteArray& json, const QDate& to, Market::DayPrices& prices, QString& error)
{
    Market::History history;
    if (!parseChart(json, history, error)) {
        return false;
    }
    const QJsonObject meta = QJsonDocument::fromJson(json).object().value(QStringLiteral("chart")).toObject()
                                 .value(QStringLiteral("result")).toArray().first().toObject()
                                 .value(QStringLiteral("meta")).toObject();
    const qint64 offset = meta.value(QStringLiteral("gmtoffset")).toInteger();
    const auto dayOf = [offset](qint64 seconds) {
        return QDateTime::fromSecsSinceEpoch(seconds + offset, QTimeZone::UTC).date();
    };

    QMap<QDate, double> byDay;
    for (qsizetype i = 0; i < history.times.size(); ++i) {
        const QDate day = dayOf(history.times.at(i) / kMsPerSecond);
        if (day <= to) {
            byDay.insert(day, withoutNoise(history.closes.at(i)));
        }
    }
    // The close of today can be missing (null) while the market is open. The
    // price of the moment is not a price of the days asked when it is old.
    const double now = numberOf(meta, QStringLiteral("regularMarketPrice"));
    const qint64 nowTime = meta.value(QStringLiteral("regularMarketTime")).toInteger();
    if (Market::hasValue(now) && nowTime > 0) {
        const QDate day = dayOf(nowTime);
        if (day <= to && day >= to.addDays(-kDayPriceSpan)) {
            byDay.insert(day, withoutNoise(now));
        }
    }
    if (byDay.isEmpty()) {
        error = QStringLiteral("no price on or before the date");
        return false;
    }
    prices = Market::DayPrices{};
    prices.symbol = history.symbol;
    prices.currency = history.currency;
    for (auto it = byDay.cbegin(); it != byDay.cend(); ++it) {
        prices.prices.append({it.key(), it.value()});
    }
    return true;
}

bool parseDayPrice(const QByteArray& json, const QDate& date, Market::DayPrice& price, QString& error)
{
    Market::DayPrices prices;
    if (!parseDayPrices(json, date, prices, error)) {
        return false;
    }
    const Data::DatedPrice& last = prices.prices.last();
    price = Market::DayPrice{prices.symbol, prices.currency, last.price, last.date};
    return true;
}

} // namespace YahooFinance
