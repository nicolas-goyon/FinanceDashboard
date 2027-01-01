#ifndef FINANCEDASHBOARD_CALC_INVESTMENTCALC_H
#define FINANCEDASHBOARD_CALC_INVESTMENTCALC_H

#include "models/Investment.h"

#include <QDate>
#include <QVector>
#include <QtTypes>

#include <optional>

// ── InvestmentCalc ───────────────────────────────────────────────────────────
//
// The figures of the assets of an investment account: units held, average
// cost, value, gains. No database: the controllers load the assets and give
// them here, so calc_test can check the figures.
//
// Units are counted in whole 10^-8 units (a qint64), so that a sum of buys and
// sells is exact: the platforms sell fractions of a unit. Amounts are whole
// cents, as in NetWorthCalc.
//
// The operations of an asset, in this order: by date; on one date, the buys,
// then the sells, then the price updates; then by id.
//   - Buy:  units += q; cost += q × price + fees; invested += q × price + fees.
//   - Sell: units -= q; cost -= cost × q / units (the average cost of a unit
//           does not change); invested -= q × price - fees;
//           realized += q × price - fees - the cost removed.
//   - The price of a unit on a date is the latest price update on or before
//     the date. The price of a buy or a sell counts as a price too, but a
//     price update of the same date wins.
//   - A linked asset has online prices (InvestmentAsset::onlinePrices). The
//     price of a date is then the last online price on or before it. An
//     operation gives the price only before the first online price, or after
//     the last one.
//   - Value = units × price.
namespace InvestmentCalc {

inline constexpr int kQuantityDecimals = 8;
inline constexpr int kPriceDecimals = 6;
inline constexpr qint64 kUnitsPerUnit = 100000000; // 10^kQuantityDecimals
// The largest quantity of one operation.
inline constexpr double kMaxQuantity = 1e9;

// `quantity` in whole 10^-8 units, rounded half away from zero.
[[nodiscard]] qint64 toUnits(double quantity);
[[nodiscard]] double fromUnits(qint64 units);
// units × price, in whole cents.
[[nodiscard]] qint64 amountCents(qint64 units, double price);
// The money of a buy (with its fees) or of a sell (without its fees). 0 for a
// price update.
[[nodiscard]] qint64 tradeCents(const Data::AssetOperation& operation);
[[nodiscard]] double roundQuantity(double quantity);
[[nodiscard]] double roundPrice(double price);
// A quantity of a buy or a sell: more than 0 (after the rounding), not
// larger than kMaxQuantity.
[[nodiscard]] bool isValidQuantity(double quantity);
// A unit price: 0 or more, not larger than Money::kMaxAmount.
[[nodiscard]] bool isValidPrice(double price);

// The operations in the order of the calculation (see above).
[[nodiscard]] QVector<Data::AssetOperation> sorted(QVector<Data::AssetOperation> operations);

struct Position {
    qint64 units = 0;          // in 10^-8 units
    double unitPrice = 0;      // the latest price on or before the date
    QDate  priceDate;          // its date; invalid when the asset has no price yet
    qint64 valueCents = 0;     // units × unitPrice
    qint64 costCents = 0;      // what the units held cost, with the fees
    qint64 investedCents = 0;  // the buys and their fees, less what the sells gave
    qint64 realizedCents = 0;  // the gains (or losses) of the sells

    // The average cost of one unit held ("PRU"), 0 with no unit.
    [[nodiscard]] double averageCost() const;
    [[nodiscard]] qint64 unrealizedCents() const { return valueCents - costCents; }
};

// The last of `prices` (oldest first) on or before `date`.
[[nodiscard]] std::optional<Data::DatedPrice> priceOn(const QVector<Data::DatedPrice>& prices, const QDate& date);

// A buy or a sell whose price is far from the online price of its day.
struct PriceGap {
    QDate  date;
    double entered = 0;
    double online = 0;
};
// The first buy or sell more than kMaxPriceRatio times away from the online
// price: a wrong link, a wrong date, or a split of the asset (the sources
// divide the prices before a split, but not the units that the user entered).
inline constexpr double kMaxPriceRatio = 1.4;
[[nodiscard]] std::optional<PriceGap> farFromOnline(const QVector<Data::AssetOperation>& operations,
                                                    const QVector<Data::DatedPrice>& prices);

// The position of `asset` at the end of `date`.
[[nodiscard]] Position positionAt(const Data::InvestmentAsset& asset, const QDate& date);

// The sum of the positions of several assets (an account).
struct Totals {
    qint64 valueCents = 0;
    qint64 costCents = 0;
    qint64 investedCents = 0;
    qint64 realizedCents = 0;

    // Value - invested: the gain since the first buy, sold units included.
    [[nodiscard]] qint64 gainCents() const { return valueCents - investedCents; }
    [[nodiscard]] qint64 unrealizedCents() const { return valueCents - costCents; }
};

// The gain against the money invested, in percent. NaN (the pages show a dash)
// when the money invested is not more than 0: the sells gave back all the money
// or more, and a gain against it would be infinite or have the wrong sign.
[[nodiscard]] double gainPercent(qint64 gainCents, qint64 investedCents);

[[nodiscard]] Totals totalsAt(const QVector<Data::InvestmentAsset>& assets, const QDate& date);
[[nodiscard]] qint64 valueCentsAt(const QVector<Data::InvestmentAsset>& assets, const QDate& date);

// True when the units held never go below 0 with these operations (any
// order): a sell of more units than the asset has on its date is an error.
// The controllers check it before they add a sell or remove a buy.
[[nodiscard]] bool unitsNeverNegative(const QVector<Data::AssetOperation>& operations);

// The date of the first operation of the assets; invalid when there is none.
[[nodiscard]] QDate firstDate(const QVector<Data::InvestmentAsset>& assets);

// The performance of a period, in percent: the change of the value that is
// not new money, against the money at work (the value at the start plus the
// new money of the period). 0 when there was no money at work.
[[nodiscard]] double performancePercent(qint64 startValueCents, qint64 endValueCents, qint64 netInvestedCents);
// The performance from the evening of `eve` to the evening of `end`, in percent:
// those of its months (counted from `eve`), one after the other. So money added
// at the end does not lower the performance of the months before it.
[[nodiscard]] double performancePercent(const QVector<Data::InvestmentAsset>& assets, const QDate& eve, const QDate& end);

// The gain of each month from the month of `first` to the month of `today`, in
// cents: the change of the gain since the end of the month before. The new
// money of the month is not a gain. The sum is the gain of the period.
[[nodiscard]] QVector<qint64> monthlyGainCents(const QVector<Data::InvestmentAsset>& assets, const QDate& first,
                                               const QDate& today);

// Money put in an investment (> 0: a buy with its fees) or taken out (< 0:
// what a sell gave) on a date.
struct CashFlow {
    QDate  date;
    qint64 cents = 0;
};

// The money put in and taken out by the buys and the sells of the assets, by
// date (the price updates are not money).
[[nodiscard]] QVector<CashFlow> cashFlows(const QVector<Data::InvestmentAsset>& assets);

// The money-weighted return of a year (as XIRR), in percent: the rate r at
// which each flow, from its date to `endDate`, grows to `endValueCents` in
// all. NaN when there is no flow, when the first flow is less than
// kMinAnnualizedDays before `endDate` (a rate of a year from a few weeks says
// nothing), or when no rate between -99 % and +1000 % fits.
inline constexpr int kMinAnnualizedDays = 90;
[[nodiscard]] double annualizedReturnPercent(const QVector<CashFlow>& flows, const QDate& endDate, qint64 endValueCents);

} // namespace InvestmentCalc

#endif // FINANCEDASHBOARD_CALC_INVESTMENTCALC_H
