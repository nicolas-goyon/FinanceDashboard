#include "market/MarketTypes.h"

#include <array>
#include <utility>

namespace Market {

namespace {

constexpr std::array<std::pair<AssetClass, const char*>, 7> kAssetClassKeys{{
    {AssetClass::Stock, "stock"},
    {AssetClass::Etf, "etf"},
    {AssetClass::Fund, "fund"},
    {AssetClass::Index, "index"},
    {AssetClass::Crypto, "crypto"},
    {AssetClass::Metal, "metal"},
    {AssetClass::Other, "other"},
}};

constexpr std::array<std::pair<Range, const char*>, 7> kRangeKeys{{
    {Range::YearToDate, "ytd"},
    {Range::Month1, "1mo"},
    {Range::Month3, "3mo"},
    {Range::Month6, "6mo"},
    {Range::Year1, "1y"},
    {Range::Year5, "5y"},
    {Range::Max, "max"},
}};

} // namespace

QString assetClassKey(AssetClass assetClass)
{
    for (const auto& [value, key] : kAssetClassKeys) {
        if (value == assetClass) {
            return QString::fromLatin1(key);
        }
    }
    return QStringLiteral("other");
}

bool assetClassFromKey(const QString& key, AssetClass& assetClass)
{
    for (const auto& [value, text] : kAssetClassKeys) {
        if (key == QLatin1String(text)) {
            assetClass = value;
            return true;
        }
    }
    return false;
}

QString rangeKey(Range range)
{
    for (const auto& [value, key] : kRangeKeys) {
        if (value == range) {
            return QString::fromLatin1(key);
        }
    }
    return QStringLiteral("1y");
}

bool rangeFromKey(const QString& key, Range& range)
{
    for (const auto& [value, text] : kRangeKeys) {
        if (key == QLatin1String(text)) {
            range = value;
            return true;
        }
    }
    return false;
}

} // namespace Market
