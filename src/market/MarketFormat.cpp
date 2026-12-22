#include "market/MarketFormat.h"

#include <QLocale>

#include <cmath>

namespace {
constexpr double kMillion = 1e6;
constexpr double kBillion = 1e9;
constexpr double kTrillion = 1e12;
constexpr double kSmallPrice = 1.0;
constexpr int kPriceDecimals = 2;
constexpr int kSmallPriceDecimals = 4;
constexpr int kPercentDecimals = 2;
constexpr int kRateDecimals = 4;
} // namespace

QString MarketFormat::price(double value, const QString& currency)
{
    if (!Market::hasValue(value)) {
        return QStringLiteral("—");
    }
    const int decimals = std::abs(value) < kSmallPrice && value != 0.0 ? kSmallPriceDecimals : kPriceDecimals;
    const QString number = QLocale().toString(value, 'f', decimals);
    return currency.isEmpty() ? number : QStringLiteral("%1 %2").arg(number, currency);
}

QString MarketFormat::priceUnit(Market::PriceUnit unit)
{
    switch (unit) {
    case Market::PriceUnit::Gram: return tr("for 1 gram");
    case Market::PriceUnit::Ounce: return tr("for 1 ounce (31.1 g)");
    case Market::PriceUnit::One: break;
    }
    return {};
}

QString MarketFormat::euroRate(double perEuro, const QString& currency)
{
    return Market::hasValue(perEuro)
        ? QStringLiteral("1 EUR = %1 %2").arg(QLocale().toString(perEuro, 'f', kRateDecimals), currency)
        : QStringLiteral("—");
}

QString MarketFormat::percent(double value)
{
    if (!Market::hasValue(value)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(value >= 0 ? QStringLiteral("+") : QString(),
                                        QLocale().toString(value, 'f', kPercentDecimals));
}

QString MarketFormat::plainPercent(double value)
{
    if (!Market::hasValue(value)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1 %").arg(QLocale().toString(value, 'f', kPercentDecimals));
}

QString MarketFormat::compact(double value)
{
    if (!Market::hasValue(value)) {
        return QStringLiteral("—");
    }
    const QLocale locale;
    const double size = std::abs(value);
    if (size >= kTrillion) {
        return tr("%1 T", "trillions").arg(locale.toString(value / kTrillion, 'f', 2));
    }
    if (size >= kBillion) {
        return tr("%1 bn", "billions").arg(locale.toString(value / kBillion, 'f', 1));
    }
    if (size >= kMillion) {
        return tr("%1 M", "millions").arg(locale.toString(value / kMillion, 'f', 1));
    }
    return locale.toString(value, 'f', 0);
}

QString MarketFormat::ratio(double value)
{
    if (!Market::hasValue(value)) {
        return QStringLiteral("—");
    }
    return QLocale().toString(value, 'f', 1);
}

int MarketFormat::tone(double value)
{
    if (!Market::hasValue(value)) {
        return 0;
    }
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString MarketFormat::assetClassLabel(Market::AssetClass assetClass)
{
    switch (assetClass) {
    case Market::AssetClass::Stock: return tr("Stock");
    case Market::AssetClass::Etf: return tr("ETF");
    case Market::AssetClass::Fund: return tr("Fund");
    case Market::AssetClass::Index: return tr("Index");
    case Market::AssetClass::Crypto: return tr("Crypto");
    case Market::AssetClass::Metal: return tr("Metal");
    case Market::AssetClass::Other: break;
    }
    return tr("Other");
}
