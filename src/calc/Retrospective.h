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
//   - The index at your dates: each buy, with its fees, buys the index at its
//     price of that day. A sell of a part of a line sells the same part of the
//     index that this line bought.
//   - The regular investor: the same total, in equal parts, one part a month
//     from the first buy to the end date. Each sell of the user takes the same
//     part out of it as it takes out of the portfolio.
// So the lines explain "you − index", and the dates "index − regular". The
// regular investor is a computed reference, not a statistic on real people.
//
// The wealth of each way on a date = its value + the money that its sells gave.
// Its gain = the wealth − the money of its buys.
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
    qint64 investedCents = 0; // the money of the buys of the user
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

struct Result {
    QDate  firstBuy;
    qint64 investedCents = 0; // the money of the buys, with the fees
    qint64 soldCents = 0;     // what the sells gave, after the fees
    // The average age of the money of the buys, in days: a large buy counts
    // more than a small one.
    int    ageDays = 0;
    int    regularParts = 0;
    qint64 regularPartCents = 0;

    Outcome you;
    Outcome index;
    Outcome regular;
    Verdict verdict = Verdict::TooEarly;

    QVector<Point> points; // oldest first, the last one on the end date
    QVector<Line>  lines;  // the best gap with the index first
    QVector<Buy>   buys;   // newest first

    [[nodiscard]] double gapPoints() const { return you.annualPercent - index.annualPercent; }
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
