#include "calc/InvestorProfile.h"

#include "calc/InvestmentCalc.h"
#include "utils/Money.h"

#include <algorithm>
#include <functional>
#include <numeric>
#include <utility>

namespace InvestorProfile {

namespace {

constexpr double kPercent = 100.0;
constexpr double kFewLargePercent = 50.0;
constexpr double kManySmallPercent = 25.0;
constexpr double kSteadyPercent = 75.0;
constexpr double kOccasionalPercent = 40.0;
constexpr double kTakesOutMuchPercent = 25.0;
constexpr double kMovesMoneyPercent = 50.0;
constexpr double kConcentratedPercent = 40.0;
constexpr double kSpreadPercent = 20.0;
constexpr int kMonthsPerYear = 12;

double percentOf(qint64 part, qint64 whole)
{
    return whole > 0 ? static_cast<double>(part) / static_cast<double>(whole) * kPercent : 0.0;
}

QDate firstOfMonth(const QDate& date)
{
    return {date.year(), date.month(), 1};
}

int monthsBetween(const QDate& from, const QDate& to)
{
    return ((to.year() - from.year()) * kMonthsPerYear) + to.month() - from.month();
}

qint64 medianOf(QVector<qint64> values)
{
    if (values.isEmpty()) {
        return 0;
    }
    std::sort(values.begin(), values.end());
    const qsizetype middle = values.size() / 2;
    return values.size() % 2 == 1 ? values.at(middle) : (values.at(middle - 1) + values.at(middle)) / 2;
}

Size sizeOf(double topBuysPercent)
{
    if (topBuysPercent >= kFewLargePercent) {
        return Size::FewLarge;
    }
    return topBuysPercent <= kManySmallPercent ? Size::ManySmall : Size::Mixed;
}

Rhythm rhythmOf(double activePercent)
{
    if (activePercent >= kSteadyPercent) {
        return Rhythm::Steady;
    }
    return activePercent < kOccasionalPercent ? Rhythm::Occasional : Rhythm::Irregular;
}

Holding holdingOf(const Profile& habits)
{
    if (habits.sells == 0) {
        return Holding::Keeps;
    }
    if (percentOf(habits.movedCents, habits.soldCents) >= kMovesMoneyPercent) {
        return Holding::MovesMoney;
    }
    return percentOf(habits.soldCents - habits.movedCents, habits.boughtCents) >= kTakesOutMuchPercent
        ? Holding::TakesOutMuch : Holding::TakesOutLittle;
}

} // namespace

QVector<Month> monthlyAmounts(const QVector<Data::InvestmentAsset>& assets, const QDate& from, const QDate& to)
{
    QVector<Month> months;
    if (!from.isValid() || !to.isValid() || from > to) {
        return months;
    }
    const QDate first = firstOfMonth(from);
    for (QDate month = first; month <= to; month = month.addMonths(1)) {
        months.append(Month{month, 0, 0});
    }
    for (const InvestmentCalc::CashFlow& flow : InvestmentCalc::cashFlows(assets)) {
        if (flow.date < from || flow.date > to) {
            continue;
        }
        Month& month = months[monthsBetween(first, flow.date)];
        if (flow.cents >= 0) {
            month.boughtCents += flow.cents;
        } else {
            month.soldCents -= flow.cents;
        }
    }
    return months;
}

qint64 movedCents(const QVector<Data::InvestmentAsset>& assets, const QVector<Data::InvestmentAsset>& portfolio,
                  const QDate& from, const QDate& to)
{
    // The flows of each line, in the order of their dates. The sells before
    // `from` count too: a buy that used their money is not free any more.
    struct Sell {
        QDate  date;
        qint64 cents = 0;
        bool   counts = false;
    };
    QVector<Sell> sells;
    for (const Data::InvestmentAsset& asset : portfolio) {
        const bool shown = std::any_of(assets.cbegin(), assets.cend(),
                                       [&asset](const Data::InvestmentAsset& other) { return other.id == asset.id; });
        for (const InvestmentCalc::CashFlow& flow : InvestmentCalc::cashFlows({asset})) {
            if (flow.cents < 0 && flow.date <= to) {
                sells.append(Sell{flow.date, -flow.cents, shown && flow.date >= from});
            }
        }
    }
    std::stable_sort(sells.begin(), sells.end(), [](const Sell& a, const Sell& b) { return a.date < b.date; });

    QVector<InvestmentCalc::CashFlow> flows = InvestmentCalc::cashFlows(portfolio);
    qint64 moved = 0;
    for (const Sell& sell : std::as_const(sells)) {
        qint64 left = sell.cents;
        for (InvestmentCalc::CashFlow& buy : flows) {
            if (buy.cents <= 0 || buy.date < sell.date || buy.date > sell.date.addDays(kMoveDays) || buy.date > to) {
                continue;
            }
            const qint64 used = std::min(left, buy.cents);
            buy.cents -= used;
            left -= used;
        }
        moved += sell.counts ? sell.cents - left : 0;
    }
    return moved;
}

Profile profile(const QVector<Data::InvestmentAsset>& assets, const QVector<Data::InvestmentAsset>& portfolio,
                const QDate& from, const QDate& to)
{
    Profile result;
    QVector<qint64> buys;
    QDate firstBuy;
    for (const Data::InvestmentAsset& asset : assets) {
        for (const Data::AssetOperation& op : asset.operations) {
            if (op.kind == Data::AssetOperationKind::Price || op.date < from || op.date > to) {
                continue;
            }
            const qint64 fees = Money::toCents(op.fees);
            const qint64 amount = InvestmentCalc::amountCents(InvestmentCalc::toUnits(op.quantity), op.unitPrice);
            result.feesCents += fees;
            if (op.kind == Data::AssetOperationKind::Sell) {
                ++result.sells;
                result.soldCents += amount - fees;
                continue;
            }
            const qint64 cents = amount + fees;
            buys.append(cents);
            result.boughtCents += cents;
            if (cents > result.largestBuyCents) {
                result.largestBuyCents = cents;
                result.largestBuyDate = op.date;
            }
            firstBuy = firstBuy.isValid() ? std::min(firstBuy, op.date) : op.date;
        }
    }
    result.buys = static_cast<int>(buys.size());
    if (buys.isEmpty()) {
        return result;
    }
    result.medianBuyCents = medianOf(buys);
    std::sort(buys.begin(), buys.end(), std::greater<>());
    const qsizetype top = std::min<qsizetype>(kTopBuys, buys.size());
    result.topBuysPercent = percentOf(std::accumulate(buys.cbegin(), buys.cbegin() + top, qint64(0)), result.boughtCents);

    int pause = 0;
    for (const Month& month : monthlyAmounts(assets, firstBuy, to)) {
        ++result.months;
        if (month.boughtCents > 0) {
            ++result.monthsWithBuy;
            pause = 0;
        } else {
            result.longestPause = std::max(result.longestPause, ++pause);
        }
    }

    if (result.buys >= kMinBuys) {
        result.size = sizeOf(result.topBuysPercent);
    }
    if (result.months >= kMinMonths) {
        result.rhythm = rhythmOf(percentOf(result.monthsWithBuy, result.months));
    }
    result.movedCents = movedCents(assets, portfolio, from, to);
    result.holding = holdingOf(result);
    return result;
}

Spread spreadOf(double largestPercent)
{
    if (largestPercent <= 0) {
        return Spread::Unknown;
    }
    if (largestPercent >= kConcentratedPercent) {
        return Spread::Concentrated;
    }
    return largestPercent <= kSpreadPercent ? Spread::Spread : Spread::Balanced;
}

} // namespace InvestorProfile
