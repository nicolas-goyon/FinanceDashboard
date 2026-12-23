#include "market/SavedRates.h"

#include <QSettings>

#include <cmath>

namespace SavedRates {

namespace {

QString keyOf(const QString& currency, const QString& name)
{
    return QStringLiteral("market/euroRates/%1/%2").arg(currency, name);
}

} // namespace

void save(const QString& currency, double perEuro, const QDate& date)
{
    if (currency.isEmpty() || !std::isfinite(perEuro) || perEuro <= 0 || !date.isValid()) {
        return;
    }
    const Rate saved = rate(currency);
    if (saved.isValid() && saved.date > date) {
        return;
    }
    QSettings settings;
    settings.setValue(keyOf(currency, QStringLiteral("perEuro")), perEuro);
    settings.setValue(keyOf(currency, QStringLiteral("date")), date.toString(Qt::ISODate));
}

Rate rate(const QString& currency)
{
    const QSettings settings;
    Rate result;
    result.perEuro = settings.value(keyOf(currency, QStringLiteral("perEuro"))).toDouble();
    result.date = QDate::fromString(settings.value(keyOf(currency, QStringLiteral("date"))).toString(), Qt::ISODate);
    return result.isValid() && std::isfinite(result.perEuro) ? result : Rate();
}

QHash<QString, double> perEuro(const QStringList& currencies)
{
    QHash<QString, double> table;
    for (const QString& currency : currencies) {
        const Rate saved = rate(currency);
        if (saved.isValid()) {
            table.insert(currency, saved.perEuro);
        }
    }
    return table;
}

} // namespace SavedRates
