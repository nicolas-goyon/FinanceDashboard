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
//     month. For a year, that is the new money of the year ÷ 12. The money of a
//     sell that never bought again goes out of it too, on the same day.
// New money: a buy takes the money of the earlier sells first, and the rest is
// new. Money moved from a line to another counts once.
// The regular investor is the reference of the verdict (asked by the maintainer
// on 2026-12-26): somebody who invests on the same days as the user is not an
// average investor. The two start from the same point and put in the same money,
// so their gains compare. The lines explain "you − index", and the dates
// "index − regular". The regular investor is a computed reference, not a
// statistic on real people.
//
// A period can start after the first buy. What the user held on the evening of
// its first date is then money put in on that day, at its value: in the index
// for the way "index", and in the index at once for the regular investor. The
// regular investor spreads only the new money of the period.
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

// The result of one way from the start to a date.
struct Return {
    double gainPercent = 0;   // the gain ÷ the money put in up to this date
    double annualPercent = 0; // the return a year, or NaN before kMinAgeDays
};

// The wealth of the three ways on a date, for the charts.
struct Point {
    QDate  date;
    qint64 investedCents = 0; // the new money of the user
    qint64 yourCents = 0;
    qint64 indexCents = 0;
    qint64 regularCents = 0;
    qint64 regularInvestedCents = 0; // the money that the regular investor put in
    Return you;
    Return index;
    Return regular;
    Return market; // the price of the index alone, with no payment
};

// A line of the portfolio against the index with the same money and dates. What
// the line was worth at the start of the period is a part of the money.
struct Line {
    int     assetId = -1;
    QString name;
    qint64  investedCents = 0;
    qint64  gainCents = 0;
    qint64  indexGainCents = 0;

    [[nodiscard]] qint64 gapCents() const { return gainCents - indexGainCents; }
};

// A year (or the part of it since the start, or up to the end date) as a period
// of its own: the three ways start it with the value of the portfolio, then get
// the new money of the year. The regular investor gets it in equal parts, one a
// month. The results are the gain for 100 of the money put in (the value at the
// start and the new money), so the gaps in points and in money agree.
// The change of the price of the index alone is `marketPercent`.
// The gaps in money do not add up to the total gap: each year starts again from
// the value of the portfolio, and a past lead no longer grows with the index.
struct Year {
    QDate  from;
    QDate  to;
    double yourPercent = 0;
    double indexPercent = 0;
    double regularPercent = 0;
    double marketPercent = 0;
    qint64 gapCents = 0; // your gain − the one of the regular investor

    [[nodiscard]] double gapPoints() const { return yourPercent - regularPercent; }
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

// A buy (or a sell, below zero) of the index by one of the two references.
struct Step {
    QDate  date;
    qint64 cents = 0;
    double price = 0;      // of the index on that day
    qint64 todayCents = 0; // the same units at the price of the end date
};

// Result::gapPoints.
enum class Verdict : std::uint8_t {
    TooEarly,    // the money is at work for less than kMinAgeDays on average
    MuchWorse,   // 5 points or more under the regular investor
    Worse,       // 1 to 5 points under
    SameAsIndex, // less than 1 point of gap
    Better,
    MuchBetter,
};
inline constexpr int kMinAgeDays = 365;
// For a period that the user chose, its length counts, not the age of the money.
inline constexpr int kMinPeriodDays = 183;
// Under this age, the verdict is still fragile.
inline constexpr int kSolidAgeDays = 3 * 365;
[[nodiscard]] Verdict verdictOf(double gapPoints);
// A lead (or a delay) that is younger than this is not a habit.
inline constexpr int kSteadyLeadDays = 183;

struct Result {
    // The first buy, or the evening from which the period starts.
    QDate  from;
    qint64 openingCents = 0;  // the value held on that evening, 0 from a first buy
    // The new money of the buys, with the fees, and the opening value.
    qint64 investedCents = 0;
    qint64 pocketCents = 0;   // the money of the sells that did not buy again
    // The average age of the new money, in days: a large buy counts more than a
    // small one.
    int    ageDays = 0;
    int    regularAgeDays = 0; // the same for the regular investor
    int    regularParts = 0;
    qint64 regularPartCents = 0;

    Outcome you;
    Outcome index;
    Outcome regular;
    // Your gain − the one of the regular investor, for 100 of money put in and a
    // year (the whole period when it is shorter).
    double  gapPoints = 0;
    Verdict verdict = Verdict::TooEarly;

    // For how many days the user is on the same side of the regular
    // investor as today, by the gain.
    int leadDays = 0;
    // On the same side before that too, with a change of side between the two.
    bool leadIsBack = false;
    // The part of the time that the user spent on that side, in percent.
    int leadPercent = 0;
    // The line without which the user is on the other side of the regular investor, or -1.
    int decisiveLine = -1; // in `lines`

    QVector<Point> points; // oldest first, the last one on the end date
    QVector<Line>  lines;  // the best gap with the index first
    QVector<Buy>   buys;   // newest first
    QVector<Year>  years;  // newest first
    QVector<Step>  indexSteps;   // newest first
    QVector<Step>  regularSteps; // newest first

    // The place against the regular investor is recent, or comes from one line only.
    [[nodiscard]] bool isFragile() const { return leadDays < kSteadyLeadDays || decisiveLine >= 0; }
    // What the choice of the lines, and the choice of the dates, gave.
    [[nodiscard]] qint64 lineEffectCents() const { return you.gainCents - index.gainCents; }
    [[nodiscard]] qint64 dateEffectCents() const { return index.gainCents - regular.gainCents; }
};

// From the evening of `start` to `end`. With no `start`, or with nothing held on
// that evening, from the first buy after it.
// Nothing when there is no money at work up to `end`, or when the index has no
// price on or before the start. `indexPrices`: oldest first.
[[nodiscard]] std::optional<Result> compare(const QVector<Data::InvestmentAsset>& assets,
                                            const QVector<Data::DatedPrice>& indexPrices, const QDate& end,
                                            const QDate& start = {});

} // namespace Retrospective

#endif // FINANCEDASHBOARD_CALC_RETROSPECTIVE_H
