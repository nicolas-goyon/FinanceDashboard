#ifndef FINANCEDASHBOARD_MARKET_CURRENCYCONVERSION_H
#define FINANCEDASHBOARD_MARKET_CURRENCYCONVERSION_H

#include <QHash>
#include <QString>
#include <QStringList>

// ── CurrencyConversion ────────────────────────────────────────────────────────
//
// Converts an online price to the currency of an account. Every rate has the
// euro as its base: "units of the currency for 1 EUR" (EUR/USD = 1.08). So one
// table of rates converts between any two currencies.
//
// Some markets give their prices in a hundredth of a currency: London in
// pence ("GBp"), Johannesburg in cents ("ZAc"), Tel Aviv in agorot ("ILA").
// The case of the code counts: "GBp" is not "GBP".
//
// No network: the caller reads the rates (MarketDataProvider::rateSymbol()).
namespace CurrencyConversion {

// The currency that has an exchange rate: "GBP" for "GBp", else `currency`.
[[nodiscard]] QString mainCurrency(const QString& currency);

// The currencies whose rate a conversion needs, without the euro and without
// doubles. Empty when no rate is necessary.
[[nodiscard]] QStringList ratesNeeded(const QString& from, const QString& to);

// `value` in `to`. `perEuro`: currency → units for 1 EUR. NaN when a rate is
// missing or is not more than 0.
[[nodiscard]] double convert(double value, const QString& from, const QString& to,
                             const QHash<QString, double>& perEuro);

} // namespace CurrencyConversion

#endif // FINANCEDASHBOARD_MARKET_CURRENCYCONVERSION_H
