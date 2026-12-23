#include "Allocation.h"

#include "calc/InvestmentCalc.h"
#include "market/CurrencyConversion.h"

#include <algorithm>

namespace Allocation {

namespace {

constexpr double kPercent = 100.0;

// 0 for a group with a name, 1 for "none", 2 for "not set".
int rankOf(const QString& key)
{
    if (key.isEmpty()) {
        return 2;
    }
    return key == Data::kProfileNone ? 1 : 0;
}

} // namespace

QVector<Line> lines(const QVector<Data::InvestmentAsset>& assets, const QHash<int, QString>& currencies, const QDate& today)
{
    QVector<Line> result;
    for (const Data::InvestmentAsset& asset : assets) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
        if (position.valueCents <= 0) {
            continue;
        }
        const QString quote = asset.market.isSet() && !asset.market.currency.isEmpty() ? asset.market.currency
                                                                                       : currencies.value(asset.accountId);
        result.append(Line{asset.id, asset.name, asset.category, asset.profile, CurrencyConversion::mainCurrency(quote),
                           position.valueCents, position.costCents});
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Line& a, const Line& b) { return a.valueCents > b.valueCents; });
    return result;
}

qint64 totalCents(const QVector<Line>& lines)
{
    qint64 total = 0;
    for (const Line& line : lines) {
        total += line.valueCents;
    }
    return total;
}

QString keyOf(const Line& line, Dimension dimension)
{
    switch (dimension) {
    case Dimension::Category: return line.category;
    case Dimension::Region: return line.profile.region;
    case Dimension::Sector: return line.profile.sector;
    case Dimension::RiskCurrency: return line.profile.riskCurrency;
    case Dimension::QuoteCurrency: return line.quoteCurrency;
    }
    return {};
}

QVector<Group> groups(const QVector<Line>& lines, Dimension dimension)
{
    QVector<Group> result;
    for (const Line& line : lines) {
        const QString key = keyOf(line, dimension);
        auto it = std::find_if(result.begin(), result.end(), [&key](const Group& group) {
            return group.key.compare(key, Qt::CaseInsensitive) == 0;
        });
        if (it == result.end()) {
            result.append(Group{key});
            it = result.end() - 1;
        }
        ++it->count;
        it->valueCents += line.valueCents;
        it->costCents += line.costCents;
    }
    std::stable_sort(result.begin(), result.end(), [](const Group& a, const Group& b) {
        const int rankA = rankOf(a.key);
        const int rankB = rankOf(b.key);
        return rankA != rankB ? rankA < rankB : a.valueCents > b.valueCents;
    });
    return result;
}

double equalLines(const QVector<Line>& lines)
{
    const auto total = static_cast<double>(totalCents(lines));
    if (total <= 0) {
        return 0;
    }
    double squares = 0;
    for (const Line& line : lines) {
        const double share = static_cast<double>(line.valueCents) / total;
        squares += share * share;
    }
    return 1.0 / squares;
}

double currencyEffect(qint64 valueCents, double percent)
{
    const auto value = static_cast<double>(valueCents);
    return (value / (1.0 + (percent / kPercent))) - value;
}

double pastCurrencyEffect(qint64 valueCents, double before, double now)
{
    if (!(before > 0) || !(now > 0)) {
        return 0;
    }
    return static_cast<double>(valueCents) * (1.0 - (now / before));
}

} // namespace Allocation
