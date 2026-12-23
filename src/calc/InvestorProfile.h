#ifndef FINANCEDASHBOARD_CALC_INVESTORPROFILE_H
#define FINANCEDASHBOARD_CALC_INVESTORPROFILE_H

#include "models/Investment.h"

#include <QDate>
#include <QVector>
#include <QtTypes>

#include <cstdint>

// ── InvestorProfile ──────────────────────────────────────────────────────────
//
// How the user invests: the money of each month, the size and the rhythm of
// the buys, the part that is sold, and how the money is spread over the lines.
// It describes habits. It says nothing about good or bad choices.
// No database: the controller gives the assets, and calc_test checks the
// figures.
//
// The amount of a buy has its fees, and the amount of a sell is what it gave
// after its fees, as the money invested of InvestmentCalc.
namespace InvestorProfile {

// The money of one month.
struct Month {
    QDate  month;           // its first day
    qint64 boughtCents = 0;
    qint64 soldCents = 0;
};

// One entry a month from the month of `from` to the month of `to`, also for a
// month with no operation. The operations out of [from, to] do not count.
[[nodiscard]] QVector<Month> monthlyAmounts(const QVector<Data::InvestmentAsset>& assets, const QDate& from,
                                            const QDate& to);

// With fewer buys or months, the figures show but no style does.
inline constexpr int kMinBuys = 5;
inline constexpr int kMinMonths = 3;

enum class Size : std::uint8_t {
    Unknown,   // fewer than kMinBuys buys
    FewLarge,  // the 3 largest buys are half of the money or more
    Mixed,
    ManySmall, // the 3 largest buys are a quarter of the money or less
};
enum class Rhythm : std::uint8_t {
    Unknown,    // fewer than kMinMonths months
    Steady,     // a buy in 3 months out of 4, or more
    Irregular,
    Occasional, // a buy in less than 2 months out of 5
};
enum class Holding : std::uint8_t {
    Unknown,    // no buy
    Keeps,      // no sell
    SellsLittle,
    SellsOften, // the sells are a quarter of the buys or more
};
enum class Spread : std::uint8_t {
    Unknown,      // no line with a value
    Concentrated, // the largest line is 40 % of the value or more
    Balanced,
    Spread,       // the largest line is 20 % of the value or less
};

struct Profile {
    int    buys = 0;
    int    sells = 0;
    qint64 boughtCents = 0;
    qint64 soldCents = 0;
    qint64 feesCents = 0;       // of the buys and the sells
    qint64 medianBuyCents = 0;
    qint64 largestBuyCents = 0;
    QDate  largestBuyDate;
    double topBuysPercent = 0;  // the kTopBuys largest buys in the money of the buys

    // The months from the first buy (or `from`, when it is later) to `to`.
    int    months = 0;
    int    monthsWithBuy = 0;
    int    longestPause = 0;    // the most months in a row with no buy

    Size    size = Size::Unknown;
    Rhythm  rhythm = Rhythm::Unknown;
    Holding holding = Holding::Unknown;
};
inline constexpr int kTopBuys = 3;

// The habits of the operations in [from, to].
[[nodiscard]] Profile profile(const QVector<Data::InvestmentAsset>& assets, const QDate& from, const QDate& to);

// The style of a portfolio whose largest line is `largestPercent` of its
// value (0: no line).
[[nodiscard]] Spread spreadOf(double largestPercent);

} // namespace InvestorProfile

#endif // FINANCEDASHBOARD_CALC_INVESTORPROFILE_H
