#include "market/CurrencyConversion.h"

#include "market/MarketTypes.h"

namespace {

constexpr double kHundredth = 0.01;

double rateOf(const QString& currency, const QHash<QString, double>& perEuro)
{
    if (currency == QLatin1String("EUR")) {
        return 1.0;
    }
    const double rate = perEuro.value(currency, Market::kNoValue);
    return rate > 0.0 ? rate : Market::kNoValue;
}

} // namespace

QString CurrencyConversion::mainCurrency(const QString& currency)
{
    if (currency == QLatin1String("GBp") || currency == QLatin1String("GBX")) {
        return QStringLiteral("GBP");
    }
    if (currency == QLatin1String("ZAc")) {
        return QStringLiteral("ZAR");
    }
    if (currency == QLatin1String("ILA")) {
        return QStringLiteral("ILS");
    }
    return currency;
}

QStringList CurrencyConversion::ratesNeeded(const QString& from, const QString& to)
{
    const QString source = mainCurrency(from);
    const QString target = mainCurrency(to);
    QStringList needed;
    if (source == target) {
        return needed;
    }
    for (const QString& currency : {source, target}) {
        if (currency != QLatin1String("EUR")) {
            needed.append(currency);
        }
    }
    return needed;
}

double CurrencyConversion::convert(double value, const QString& from, const QString& to,
                                   const QHash<QString, double>& perEuro)
{
    const QString source = mainCurrency(from);
    const QString target = mainCurrency(to);
    double result = source == from ? value : value * kHundredth;
    if (source != target) {
        result = result / rateOf(source, perEuro) * rateOf(target, perEuro);
    }
    return target == to ? result : result / kHundredth;
}
