#ifndef FINANCEDASHBOARD_MARKET_SAVEDRATES_H
#define FINANCEDASHBOARD_MARKET_SAVEDRATES_H

#include <QDate>
#include <QHash>
#include <QString>
#include <QStringList>

// ── SavedRates ────────────────────────────────────────────────────────────────
//
// The last euro rate that the app read of each currency, in the settings of the
// computer (as Watchlist). The Overview, Cash Flow and Savings pages convert an
// account in another currency with it, so they need no network of their own
// (ARCHITECTURE.MD § Network rule): the controllers of the Investments pages
// that read a rate save it here.
namespace SavedRates {

struct Rate {
    double perEuro = 0; // units of the currency for 1 EUR; 0: no rate saved
    QDate  date;
    [[nodiscard]] bool isValid() const { return perEuro > 0 && date.isValid(); }
};

// Keeps the rate, when it is more than 0 and not older than the saved one.
void save(const QString& currency, double perEuro, const QDate& date);

[[nodiscard]] Rate rate(const QString& currency);

// The table of CurrencyConversion::convert() for these currencies.
[[nodiscard]] QHash<QString, double> perEuro(const QStringList& currencies);

} // namespace SavedRates

#endif // FINANCEDASHBOARD_MARKET_SAVEDRATES_H
