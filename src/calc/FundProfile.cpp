#include "FundProfile.h"

#include <QChar>
#include <QLatin1Char>
#include <QLatin1String>
#include <QRegularExpression>
#include <QSet>
#include <QVector>

namespace {

// Lists of words: each one is one or more whole words of the simple name (see
// simpleName()), with no accent.
struct Place {
    QString region;
    QString currency; // empty: a currency that the app does not know
    QStringList words;
};

struct Sector {
    QString key;
    QStringList words;
};

// The name in small letters, with no accent, only letters and digits, one
// space between the words and one at each end: " spdr s p 500 ucits etf ".
QString simpleName(const QString& name)
{
    QString simple = QStringLiteral(" ");
    for (const QChar letter : name.normalized(QString::NormalizationForm_KD)) {
        if (letter.category() == QChar::Mark_NonSpacing) {
            continue;
        }
        simple += letter.isLetterOrNumber() ? letter.toLower() : QLatin1Char(' ');
    }
    return simple.simplified().prepend(QLatin1Char(' ')).append(QLatin1Char(' '));
}

bool hasWord(const QString& simple, const QString& word)
{
    return simple.contains(QLatin1Char(' ') + word + QLatin1Char(' '));
}

bool hasOneOf(const QString& simple, const QStringList& words)
{
    for (const QString& word : words) {
        if (hasWord(simple, word)) {
            return true;
        }
    }
    return false;
}

// The name without the words that mislead: the names of the companies that
// manage the funds, and the places that the fund leaves out ("ex Japan").
QString usefulName(const QString& name)
{
    static const QRegularExpression kIssuers(QStringLiteral(
        " (?:multi units (?:france|luxembourg)|etfs europe i+|global x|robo global|global funds|swiss life|credit agricole|credit suisse|credit mutuel|dow jones industrial)(?= )"));
    static const QRegularExpression kLeftOut(QStringLiteral(
        " (?:ex|excl|excluding|hors) (?:u s|united states|united kingdom|hong kong|[a-z]+)(?= )"));
    QString simple = simpleName(name);
    simple.replace(kIssuers, QString());
    simple.replace(kLeftOut, QString());
    return simple;
}

const QVector<Place>& places()
{
    const auto list = [](const char* words) { return QString::fromLatin1(words).split(QLatin1Char('|')); };
    const QString several = Data::kCurrencySeveral;
    const QString france = QStringLiteral("france");
    const QString europe = QStringLiteral("europe");
    const QString america = QStringLiteral("united_states");
    const QString asia = QStringLiteral("asia");
    const QString emerging = QStringLiteral("emerging");
    const QString euro = QStringLiteral("EUR");
    static const QVector<Place> kPlaces = {
        {france, euro, list("france|french|francais|francaises|cac|cac 40|sbf 120")},
        // Europe has the pound and the Swiss franc too. The euro area has only
        // the euro.
        {europe, several, list("europe|european|europeen|europeenne|europeennes|europeens|stoxx 600")},
        {europe, euro, list("eurozone|euro zone|euro area|euroland|emu|euro stoxx|dax|mdax|germany|german|allemagne|ftse mib|italy|"
                            "italie|spain|espagne|ibex|netherlands|aex|belgium|euro government|euro corporate|euro aggregate|"
                            "euro high yield|euro covered|eur government|eur corporate|eur corp|eur overnight")},
        {europe, QStringLiteral("GBP"), list("uk|united kingdom|royaume uni|ftse 100|ftse 250")},
        {europe, QStringLiteral("CHF"), list("switzerland|swiss|suisse|smi")},
        {europe, QStringLiteral("SEK"), list("sweden|suede|omx stockholm")},
        {europe, QStringLiteral("NOK"), list("norway|norvege")},
        {europe, QStringLiteral("DKK"), list("denmark|danemark")},
        {europe, several, list("nordic|nordics|scandinavia")},
        {america, QStringLiteral("USD"), list("usa|us|u s|united states|north america|etats unis|american|americain|americaines|"
                                              "s p 500|sp 500|sp500|nasdaq|nasdaq 100|russell 2000|russell 1000")},
        {asia, QStringLiteral("JPY"), list("japan|japon|japanese|nikkei|topix")},
        {asia, QStringLiteral("AUD"), list("australia|australie")},
        {asia, QStringLiteral("HKD"), list("hong kong|hang seng")},
        {asia, QString(), list("korea|coree|taiwan|singapore|singapour")},
        {asia, several, list("asia|asian|asie|pacific|pacifique")},
        {emerging, several, list("emerging|emergents|emergent|emergentes|msci em|em imi|em mkts|latin america|amerique latine|bric|frontier")},
        // The bonds of these countries are often in dollars, but not always.
        {emerging, QString(), list("em debt|em bond|em bonds|china|chine|chinese|csi 300|india|inde|brazil|bresil|mexico|mexique|turkey|turquie|indonesia|"
                                   "vietnam|south africa|saudi arabia")},
        {QStringLiteral("other"), QStringLiteral("CAD"), list("canada|canadian")},
        {QStringLiteral("other"), QString(), list("israel|africa|afrique")},
        {QStringLiteral("world"), several, list("world|acwi|all country|global|monde|mondial|mondiale|international")},
    };
    return kPlaces;
}

const QVector<Sector>& sectors()
{
    const auto list = [](const char* words) { return QString::fromLatin1(words).split(QLatin1Char('|')); };
    static const QVector<Sector> kSectors = {
        {QStringLiteral("technology"), list("technology|technologies|technologie|tech|software|semiconductor|semiconductors|"
                                            "semi conducteurs|artificial intelligence|intelligence artificielle|cyber security|"
                                            "cybersecurity|cybersecurite|robotics|robotique|cloud computing")},
        {QStringLiteral("financial"), list("banks|banques|insurance|assurance|assurances|financial|financials|financial services|finance")},
        {QStringLiteral("healthcare"), list("healthcare|health care|health|sante|pharma|pharmaceuticals|biotech|biotechnology|medical")},
        {QStringLiteral("consumer_cyclical"), list("consumer discretionary|luxury|luxe|automobiles|automobile|travel leisure")},
        {QStringLiteral("consumer_defensive"), list("consumer staples|food beverage|consommation de base")},
        {QStringLiteral("industrials"), list("industrials|industrial goods|industrie|industry|defence|defense|aerospace")},
        {QStringLiteral("energy"), list("energy|energie|oil gas|oil")},
        {QStringLiteral("utilities"), list("utilities|utility|services publics|services aux collectivites")},
        {QStringLiteral("communication"), list("telecom|telecoms|telecommunications|communication services|communication|media")},
        {QStringLiteral("materials"), list("materials|basic resources|miners|mining|chemicals|gold producers")},
        {QStringLiteral("real_estate"), list("real estate|immobilier|reit|reits|property|epra")},
        // A bond, a loan or cash is not a company.
        {Data::kProfileNone, list("bond|bonds|bd|obligation|obligations|obligataire|obligataires|treasury|treasuries|"
                                  "fixed income|overnight|monetaire|money market|debt|credit")},
    };
    return kSectors;
}

// A theme that is in several sectors, or in none of the list: the name does
// not tell the sector, and "diversified" would be wrong.
bool hasOtherTheme(const QString& simple)
{
    static const QStringList kThemes = {
        QStringLiteral("clean energy"),    QStringLiteral("new energy"),      QStringLiteral("energy transition"),
        QStringLiteral("renewable energy"), QStringLiteral("renewable"),      QStringLiteral("solar"),
        QStringLiteral("hydrogen"),        QStringLiteral("water"),           QStringLiteral("eau"),
        QStringLiteral("infrastructure"),  QStringLiteral("infrastructures"), QStringLiteral("battery"),
        QStringLiteral("blockchain"),      QStringLiteral("commodity"),       QStringLiteral("commodities"),
        QStringLiteral("strategic autonomy"), QStringLiteral("innovation"),
    };
    return hasOneOf(simple, kThemes);
}

// A product that follows the price of a metal or of a cryptocurrency: no
// country, no sector and no currency. A fund of mines is not one.
bool isMetalOrCrypto(const QString& simple)
{
    static const QStringList kCompanies = {QStringLiteral("miners"),   QStringLiteral("mining"), QStringLiteral("producers"),
                                           QStringLiteral("equity"),   QStringLiteral("equities"), QStringLiteral("companies"),
                                           QStringLiteral("blockchain")};
    static const QStringList kCryptos = {QStringLiteral("bitcoin"), QStringLiteral("ethereum"), QStringLiteral("ether"),
                                         QStringLiteral("crypto")};
    static const QStringList kMetals = {QStringLiteral("gold"), QStringLiteral("silver"), QStringLiteral("platinum"),
                                        QStringLiteral("palladium"), QStringLiteral("or physique")};
    static const QStringList kHolds = {QStringLiteral("physical"), QStringLiteral("physique"), QStringLiteral("etc"),
                                       QStringLiteral("etp"),      QStringLiteral("trust"),    QStringLiteral("shares"),
                                       QStringLiteral("bullion")};
    if (hasOneOf(simple, kCompanies)) {
        return false;
    }
    return hasOneOf(simple, kCryptos) || (hasOneOf(simple, kMetals) && hasOneOf(simple, kHolds));
}

// The one value of the set, or an empty text.
QString onlyOne(const QSet<QString>& values)
{
    return values.size() == 1 ? *values.cbegin() : QString();
}

// Sets the region and the currency of the companies.
void readPlace(const QString& simple, Data::AssetProfile& profile)
{
    const QString world = QStringLiteral("world");
    const QString emerging = QStringLiteral("emerging");
    QSet<QString> regions;
    for (const Place& place : places()) {
        if (hasOneOf(simple, place.words)) {
            regions.insert(place.region);
        }
    }
    // "Global Europe Equity" is in Europe, and "Emerging Asia" is emerging.
    if (regions.size() > 1) {
        regions.remove(world);
    }
    if (regions.contains(emerging)) {
        regions.remove(QStringLiteral("asia"));
    }
    profile.region = onlyOne(regions);
    if (profile.region.isEmpty()) {
        return;
    }
    QSet<QString> currencies;
    for (const Place& place : places()) {
        if (place.region == profile.region && hasOneOf(simple, place.words)) {
            currencies.insert(place.currency);
        }
    }
    // "Europe Switzerland": the country is more precise than the continent.
    if (currencies.size() > 1) {
        currencies.remove(Data::kCurrencySeveral);
    }
    profile.riskCurrency = onlyOne(currencies);
}

// A fund that is hedged follows the currency of the hedge. Returns false when
// the name has no hedge. An empty `currency`: the name does not tell which.
bool readHedge(const QString& simple, QString& currency)
{
    static const QString kCodes = QStringLiteral("(eur|euro|usd|gbp|chf|jpy|sek|cad|aud)");
    static const QRegularExpression kAfter(QStringLiteral(" %1 (?:hedged|hedge|hdg|hgd)(?= )").arg(kCodes));
    static const QRegularExpression kBefore(QStringLiteral(" (?:(?:hedged|hedge|hdg|hgd|h)(?: to)? |h)%1(?= )").arg(kCodes));
    static const QRegularExpression kAlone(QStringLiteral(" (?:hedged|hedge|hdg|hgd|h|couvert|couverte)(?= )"));
    for (const QRegularExpression& hedge : {kAfter, kBefore}) {
        const QRegularExpressionMatch match = hedge.match(simple);
        if (match.hasMatch()) {
            const QString code = match.captured(1).toUpper();
            currency = code == QLatin1String("EURO") ? QStringLiteral("EUR") : code;
            return true;
        }
    }
    currency.clear();
    return kAlone.match(simple).hasMatch();
}

// The sector of the name. `unsure` becomes true when the name has a theme that
// does not tell the sector, or two sectors.
QString sectorOf(const QString& simple, bool& unsure)
{
    if (hasOtherTheme(simple)) {
        unsure = true;
        return {};
    }
    QSet<QString> found;
    for (const Sector& sector : sectors()) {
        if (hasOneOf(simple, sector.words)) {
            found.insert(sector.key);
        }
    }
    // A bond of banks is a bond.
    if (found.contains(Data::kProfileNone)) {
        return Data::kProfileNone;
    }
    unsure = unsure || found.size() > 1;
    return onlyOne(found);
}

} // namespace

bool FundProfile::isFundName(const QString& name)
{
    static const QStringList kWords = {QStringLiteral("etf"),  QStringLiteral("ucits"), QStringLiteral("etc"),   QStringLiteral("etp"),
                                       QStringLiteral("fund"), QStringLiteral("funds"), QStringLiteral("fonds"), QStringLiteral("fcp"),
                                       QStringLiteral("sicav"), QStringLiteral("tracker"), QStringLiteral("msci"), QStringLiteral("stoxx")};
    return hasOneOf(simpleName(name), kWords);
}

Data::AssetProfile FundProfile::fromNames(const QStringList& names, bool isFund)
{
    Data::AssetProfile profile;
    bool hedged = false;
    QString hedge;
    bool unsure = false;
    for (const QString& name : names) {
        const QString simple = usefulName(name);
        if (isFund && isMetalOrCrypto(simple)) {
            return {Data::kProfileNone, Data::kProfileNone, Data::kProfileNone};
        }
        if (profile.region.isEmpty()) {
            readPlace(simple, profile);
        }
        if (!hedged) {
            hedged = readHedge(simple, hedge);
        }
        if (profile.sector.isEmpty() && !unsure) {
            profile.sector = sectorOf(simple, unsure);
        }
    }
    // A company can have "International" in its name and be in one country.
    if (!isFund && profile.region == QLatin1String("world")) {
        profile.region.clear();
        profile.riskCurrency.clear();
    }
    if (hedged) {
        profile.riskCurrency = hedge;
    }
    if (isFund && profile.sector.isEmpty() && !unsure && !profile.region.isEmpty()) {
        profile.sector = QStringLiteral("diversified");
    }
    return profile;
}
