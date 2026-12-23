#ifndef FINANCEDASHBOARD_CALC_RETROSPECTIVE_H
#define FINANCEDASHBOARD_CALC_RETROSPECTIVE_H

#include "calc/InvestmentCalc.h"
#include "models/Investment.h"

#include <QDate>
#include <QString>
#include <QVector>
#include <QtTypes>

#include <cstdint>
#include <optional>

// ── Retrospective ────────────────────────────────────────────────────────────
//
// The investments of the user against an index, with the same money
// (Investments → Look back). Three ways to invest it:
//   - You: the lines and the dates of the user.
//   - The index at your dates: each buy, with its fees, buys the index for the
//     same amount, and each sell sells the index for the same amount, on the
//     same day. So the two ways have the same money at work, and their returns
//     a year compare (the "index comparison method" of Long and Nickels). When
//     the index holds less than a sell, it sells all, and the next buys are
//     smaller by the missing amount: that money does not exist in this way.
//   - The regular investor: the same new money, in equal parts, one part a
//     month from the first buy to the end date. The money of a sell that never
//     bought again goes out of it too, on the same day.
// New money: a buy takes the money of the earlier sells first, and the rest is
// new. Money moved from a line to another counts once.
// So the lines explain "you − index", and the dates "index − regular". The
// regular investor is a computed reference, not a statistic on real people.
//
// The wealth of the user on a date = the value + the money of the sells that
// did not buy again. The gain of each way = its value + its sells − its buys,
// and the wealth of the index = the new money of the user + its gain.
//
// The prices of the index are in the currency of the assets. They come from an
// accumulating ETF: it reinvests its dividends. The dividends of the user are
// not in the app.
namespace Retrospective {

// One way to invest, at the end date.
struct Outcome {
    qint64 wealthCents = 0;
    qint64 gainCents = 0;
    double annualPercent = 0; // InvestmentCalc::annualizedReturnPercent(), or NaN
};

// The wealth of the three ways on a date, for the chart.
struct Point {
    QDate  date;
    qint64 investedCents = 0; // the new money of the user
    qint64 yourCents = 0;
    qint64 indexCents = 0;
    qint64 regularCents = 0;
};

// A line of the portfolio against the index with the same money and dates.
struct Line {
    int     assetId = -1;
    QString name;
    qint64  investedCents = 0;
    qint64  gainCents = 0;
    qint64  indexGainCents = 0;

    [[nodiscard]] qint64 gapCents() const { return gainCents - indexGainCents; }
};

// A year (or the part of it since the first buy, or up to the end date) with
// the same money on both sides: the index starts the year with the value of the
// portfolio, then has the same buys and sells. The two results are divided by
// the same amount, the average money at work (modified Dietz), so the gap in
// points and the gap in money agree. Not a rate a year.
struct Year {
    QDate  from;
    QDate  to;
    double yourPercent = 0;
    double indexPercent = 0;
    qint64 gapCents = 0;

    [[nodiscard]] double gapPoints() const { return yourPercent - indexPercent; }
};

// A buy, from its day to the end date. The result is the one of the units
// bought, also when the user sold them later.
struct Buy {
    int     assetId = -1;
    QString name;
    QDate   date;
    qint64  paidCents = 0;
    double  resultPercent = 0;
    double  indexPercent = 0;
    // The price paid against the average online price of the kAroundDays days
    // before and after the buy. Nothing without online prices. The app reads them
    // from the first operation of the line on: the first buy has no day before.
    std::optional<double> aroundPercent;

    [[nodiscard]] double gapPoints() const { return resultPercent - indexPercent; }
};
inline constexpr int kAroundDays = 30;
// With fewer online prices around a buy, their average says nothing.
inline constexpr int kMinAroundPrices = 10;

// The gap of the return a year with the index, in points.
enum class Verdict : std::uint8_t {
    TooEarly,    // the money is at work for less than kMinAgeDays on average
    MuchWorse,   // 5 points or more under the index
    Worse,       // 1 to 5 points under
    SameAsIndex, // less than 1 point of gap
    Better,
    MuchBetter,
};
inline constexpr int kMinAgeDays = 365;
// Under this age, the verdict is still fragile.
inline constexpr int kSolidAgeDays = 3 * 365;
[[nodiscard]] Verdict verdictOf(double gapPoints);
// A lead (or a delay) that is younger than this is not a habit.
inline constexpr int kSteadyLeadDays = 183;

struct Result {
    QDate  firstBuy;
    qint64 investedCents = 0; // the new money of the buys, with the fees
    qint64 pocketCents = 0;   // the money of the sells that did not buy again
    // The average age of the new money, in days: a large buy counts more than a
    // small one.
    int    ageDays = 0;
    int    regularParts = 0;
    qint64 regularPartCents = 0;

    Outcome you;
    Outcome index;
    Outcome regular;
    Verdict verdict = Verdict::TooEarly;

    // For how many days the user is on the same side of the index as today.
    int leadDays = 0;
    // The line without which the user is on the other side of the index, or -1.
    int decisiveLine = -1; // in `lines`

    QVector<Point> points; // oldest first, the last one on the end date
    QVector<Line>  lines;  // the best gap with the index first
    QVector<Buy>   buys;   // newest first
    QVector<Year>  years;  // newest first

    [[nodiscard]] double gapPoints() const { return you.annualPercent - index.annualPercent; }
    // The place against the index is recent, or comes from one line only.
    [[nodiscard]] bool isFragile() const { return leadDays < kSteadyLeadDays || decisiveLine >= 0; }
    // What the choice of the lines, and the choice of the dates, gave.
    [[nodiscard]] qint64 lineEffectCents() const { return you.gainCents - index.gainCents; }
    [[nodiscard]] qint64 dateEffectCents() const { return index.gainCents - regular.gainCents; }
};

// Nothing when there is no buy up to `end`, or when the index has no price on
// or before the first buy. `indexPrices`: oldest first.
[[nodiscard]] std::optional<Result> compare(const QVector<Data::InvestmentAsset>& assets,
                                            const QVector<Data::DatedPrice>& indexPrices, const QDate& end);

} // namespace Retrospective

#endif // FINANCEDASHBOARD_CALC_RETROSPECTIVE_H
