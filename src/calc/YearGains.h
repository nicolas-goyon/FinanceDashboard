#ifndef FINANCEDASHBOARD_CALC_YEARGAINS_H
#define FINANCEDASHBOARD_CALC_YEARGAINS_H

#include "models/Investment.h"

#include <QDate>
#include <QVector>
#include <QtTypes>

// ── YearGains ────────────────────────────────────────────────────────────────
//
// What the investments gained over a year, in two parts: the units held at the
// start of the year, and the units bought during the year (Investments → My
// positions → Gains of the year).
//   - The units held at the start count at their value on the evening before.
//     What they gained in the years before is not in the figures.
//   - The units bought count at what they cost, with the fees.
//   - A sell takes the units held at the start first, then the units bought
//     during the year. Its money, after the fees, goes to the part of its units.
//   - Gain of a part = value of its units at the end + its sells − its start
//     value or its buys.
// So the two gains add up to the gain of the line over the year:
// value at the end − value at the start − buys + sells.
namespace YearGains {

struct Part {
    qint64 putInCents = 0; // the value at the start, or the buys with their fees
    qint64 soldCents = 0;  // what its sells gave, after the fees
    qint64 valueCents = 0; // the units that are left, at the end

    [[nodiscard]] qint64 gainCents() const { return valueCents + soldCents - putInCents; }
    // The gain against the money put in, in percent. NaN when there is none.
    [[nodiscard]] double gainPercent() const;
};

struct Gains {
    Part  held;   // the units held at the start
    Part  bought; // the units bought during the year
    // The buys that the money of an earlier sell of the year paid (or of a sell
    // of the same day). This money was already in the portfolio.
    qint64 reinvestedCents = 0;
    // Units were held at the start, or there was a buy or a sell.
    bool  active = false;

    [[nodiscard]] qint64 gainCents() const { return held.gainCents() + bought.gainCents(); }
    [[nodiscard]] qint64 valueCents() const { return held.valueCents + bought.valueCents; }
    [[nodiscard]] qint64 soldCents() const { return held.soldCents + bought.soldCents; }
    // The gain against the value at the start and the new money, in percent.
    // Money that a sell gave and that bought again counts once.
    [[nodiscard]] double gainPercent() const;
};

// The gains of `assets` together, from the evening of `before` (the last day of
// the year before) to the evening of `end`.
[[nodiscard]] Gains between(const QVector<Data::InvestmentAsset>& assets, const QDate& before, const QDate& end);

} // namespace YearGains

#endif // FINANCEDASHBOARD_CALC_YEARGAINS_H
