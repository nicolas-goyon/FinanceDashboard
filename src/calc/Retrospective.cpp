#include "calc/Retrospective.h"

#include "utils/Money.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Retrospective {

namespace {

constexpr double kPercent = 100.0;
constexpr double kSamePoints = 1.0;
constexpr double kMuchPoints = 5.0;
constexpr double kDaysPerYear = 365.0;
constexpr int kDaysPerWeek = 7;
constexpr int kLastMonth = 12;
constexpr int kLastDay = 31;
constexpr int kDailyDays = 92; // a point a day up to 3 months
constexpr int kMaxPoints = 260; // a weekly point for 5 years, then fewer

// A buy or a sell of a line.
struct Trade {
    QDate  date;
    qsizetype asset = 0;
    qint64 cents = 0; // the money of a buy (with fees), or of a sell (after fees)
    bool   isSell = false;
};

// The money of the sells, from day to day: what bought again, and what stays
// out. One entry a day with a trade.
struct Day {
    QDate  date;
    qint64 newCents = 0;    // the buys that no earlier sell paid
    qint64 pocketCents = 0; // the money of the sells not used yet, that evening
    qint64 outCents = 0;    // the money that went out for good that day
};

// Units of the index, in cents of its price.
struct Holding {
    double units = 0;
    double bought = 0;   // cents
    double received = 0; // cents
};

double priceOf(const QVector<Data::DatedPrice>& prices, const QDate& date)
{
    const std::optional<Data::DatedPrice> price = InvestmentCalc::priceOn(prices, date);
    return price ? price->price : 0.0;
}

double changePercent(double from, double to)
{
    return from > 0 ? ((to / from) - 1.0) * kPercent : 0.0;
}

qint64 roundCents(double cents)
{
    return std::llround(cents);
}

// The buys and the sells up to `end`, by date. On the same day, the sells are
// first: their money can buy again.
QVector<Trade> tradesOf(const QVector<Data::InvestmentAsset>& assets, const QDate& end)
{
    QVector<Trade> trades;
    for (qsizetype i = 0; i < assets.size(); ++i) {
        for (const Data::AssetOperation& op : assets.at(i).operations) {
            if (op.kind == Data::AssetOperationKind::Price || op.date > end) {
                continue;
            }
            const qint64 amount = InvestmentCalc::amountCents(InvestmentCalc::toUnits(op.quantity), op.unitPrice);
            const qint64 fees = Money::toCents(op.fees);
            const bool isSell = op.kind == Data::AssetOperationKind::Sell;
            trades.append(Trade{op.date, i, isSell ? amount - fees : amount + fees, isSell});
        }
    }
    std::stable_sort(trades.begin(), trades.end(), [](const Trade& a, const Trade& b) {
        return a.date != b.date ? a.date < b.date : a.isSell && !b.isSell;
    });
    return trades;
}

// The trades of a period: what the user holds on the evening of `start` is
// bought on that day, at its value, and the earlier trades are out.
void openOn(QVector<Trade>& trades, const QVector<Data::InvestmentAsset>& assets, const QDate& start)
{
    trades.removeIf([&start](const Trade& trade) { return trade.date <= start; });
    for (qsizetype i = assets.size() - 1; i >= 0; --i) {
        const qint64 value = InvestmentCalc::positionAt(assets.at(i), start).valueCents;
        if (value > 0) {
            trades.prepend(Trade{start, i, value, false});
        }
    }
}

QVector<Day> daysOf(const QVector<Trade>& trades)
{
    QVector<Day> days;
    qint64 pocket = 0;
    for (const Trade& trade : trades) {
        if (days.isEmpty() || days.last().date != trade.date) {
            days.append(Day{trade.date, 0, pocket, 0});
        }
        if (trade.isSell) {
            pocket += trade.cents;
        } else {
            const qint64 again = std::clamp<qint64>(pocket, 0, trade.cents);
            pocket -= again;
            days.last().newCents += trade.cents - again;
        }
        days.last().pocketCents = pocket;
    }
    // Out for good on a day: what no later day uses.
    qint64 lowest = pocket;
    for (qsizetype i = days.size() - 1; i >= 0; --i) {
        lowest = std::min(lowest, days.at(i).pocketCents);
        days[i].outCents = lowest;
    }
    for (qsizetype i = days.size() - 1; i > 0; --i) {
        days[i].outCents -= days.at(i - 1).outCents;
    }
    return days;
}

void buyIndex(Holding& holding, double cents, double price)
{
    holding.units += cents / price;
    holding.bought += cents;
}

void sellIndex(Holding& holding, double cents, double price)
{
    holding.units -= cents / price;
    holding.received += cents;
}

double wealthOf(const Holding& holding, double price)
{
    return (holding.units * price) + holding.received;
}

// The regular investor: equal parts of the new money, in the index. The money
// that the user takes out for good goes out of it too.
struct Regular {
    Holding holding;
    double missing = 0; // the money that it did not have to give out
    QVector<InvestmentCalc::CashFlow> flows;

    void buy(const QDate& date, double cents, double price)
    {
        const double kept = std::min(cents, missing);
        missing -= kept;
        buyIndex(holding, cents - kept, price);
        flows.append({date, roundCents(cents - kept)});
    }
    void takeOut(const QDate& date, double cents, double price)
    {
        const double sold = std::min(cents, holding.units * price);
        sellIndex(holding, sold, price);
        missing += cents - sold;
        flows.append({date, -roundCents(sold)});
    }
};

// The days of the parts: the day of the first buy, or the day after the evening
// of the opening (the 1st of January for a year), then each month.
QVector<QDate> partDatesOf(const QDate& from, bool isOpening, const QDate& end)
{
    const QDate first = isOpening && from < end ? from.addDays(1) : from;
    QVector<QDate> dates;
    for (QDate date = first; date <= end; date = first.addMonths(static_cast<int>(dates.size()))) {
        dates.append(date);
    }
    return dates;
}

std::optional<double> aroundPercent(const Data::InvestmentAsset& asset, const Data::AssetOperation& op)
{
    double sum = 0;
    int count = 0;
    for (const Data::DatedPrice& price : asset.onlinePrices) {
        if (std::abs(op.date.daysTo(price.date)) <= kAroundDays) {
            sum += price.price;
            ++count;
        }
    }
    if (count < kMinAroundPrices || sum <= 0) {
        return std::nullopt;
    }
    return changePercent(sum / count, op.unitPrice);
}

QVector<Buy> buysOf(const QVector<Data::InvestmentAsset>& assets, const QVector<Data::DatedPrice>& indexPrices,
                    const QDate& start, const QDate& end)
{
    QVector<Buy> buys;
    const double lastIndex = priceOf(indexPrices, end);
    for (const Data::InvestmentAsset& asset : assets) {
        const double lastPrice = InvestmentCalc::positionAt(asset, end).unitPrice;
        for (const Data::AssetOperation& op : asset.operations) {
            if (op.kind != Data::AssetOperationKind::Buy || op.date > end || (start.isValid() && op.date <= start)) {
                continue;
            }
            const qint64 units = InvestmentCalc::toUnits(op.quantity);
            Buy buy;
            buy.assetId = asset.id;
            buy.name = asset.name;
            buy.date = op.date;
            buy.paidCents = InvestmentCalc::amountCents(units, op.unitPrice) + Money::toCents(op.fees);
            buy.resultPercent = changePercent(static_cast<double>(buy.paidCents),
                                              static_cast<double>(InvestmentCalc::amountCents(units, lastPrice)));
            buy.indexPercent = changePercent(priceOf(indexPrices, op.date), lastIndex);
            buy.aroundPercent = aroundPercent(asset, op);
            buys.append(buy);
        }
    }
    std::stable_sort(buys.begin(), buys.end(), [](const Buy& a, const Buy& b) { return a.date > b.date; });
    return buys;
}

// The regular investor over a whole period, from its days with a trade.
Regular regularOver(const QVector<Day>& days, qint64 openingCents, const QVector<Data::DatedPrice>& indexPrices,
                    const QDate& end)
{
    const QDate from = days.first().date;
    qint64 newCents = 0;
    for (const Day& day : days) {
        newCents += day.newCents;
    }
    Regular regular;
    if (openingCents > 0) {
        regular.buy(from, static_cast<double>(openingCents), priceOf(indexPrices, from));
    }
    const QVector<QDate> partDates = partDatesOf(from, openingCents > 0, end);
    const double part = static_cast<double>(newCents - openingCents) / static_cast<double>(partDates.size());
    qsizetype nextPart = 0;
    const auto buyTo = [&](const QDate& date) {
        for (; nextPart < partDates.size() && partDates.at(nextPart) <= date; ++nextPart) {
            regular.buy(partDates.at(nextPart), part, priceOf(indexPrices, partDates.at(nextPart)));
        }
    };
    for (const Day& day : days) {
        buyTo(day.date);
        if (day.outCents > 0) {
            regular.takeOut(day.date, static_cast<double>(day.outCents), priceOf(indexPrices, day.date));
        }
    }
    buyTo(end);
    return regular;
}

QVector<Year> yearsOf(const QVector<Data::InvestmentAsset>& assets, const QVector<Trade>& trades,
                      const QVector<Data::DatedPrice>& indexPrices, const Result& result, const QDate& end)
{
    QVector<Year> years;
    const QDate first = result.from;
    for (int number = first.year(); number <= end.year(); ++number) {
        // From the last evening of the year before, or from the start.
        const bool isFirst = number == first.year();
        const QDate start = isFirst ? first : QDate(number - 1, kLastMonth, kLastDay);
        const QDate stop = std::min(QDate(number, kLastMonth, kLastDay), end);
        if (start >= stop) {
            continue;
        }
        // Each year is a period of its own: what is held at its start, then its
        // new money.
        QVector<Trade> yearTrades = trades;
        yearTrades.removeIf([&stop](const Trade& trade) { return trade.date > stop; });
        if (!isFirst) {
            openOn(yearTrades, assets, start);
        }
        // A sell of a line with no value at the start.
        while (!yearTrades.isEmpty() && yearTrades.first().isSell) {
            yearTrades.removeFirst();
        }
        if (yearTrades.isEmpty()) {
            continue; // no money at work
        }
        const QVector<Day> days = daysOf(yearTrades);
        double units = 0;
        double net = 0;
        for (const Trade& trade : std::as_const(yearTrades)) {
            const double cents = static_cast<double>(trade.isSell ? -trade.cents : trade.cents);
            units += cents / priceOf(indexPrices, trade.date);
            net += cents;
        }
        double putIn = 0;
        for (const Day& day : days) {
            putIn += static_cast<double>(day.newCents);
        }
        if (putIn <= 0) {
            continue;
        }
        const double price = priceOf(indexPrices, stop);
        const qint64 opening = isFirst ? result.openingCents
                                       : (days.first().date == start ? InvestmentCalc::valueCentsAt(assets, start) : 0);
        const Regular regular = regularOver(days, opening, indexPrices, stop);
        const double yours = static_cast<double>(InvestmentCalc::valueCentsAt(assets, stop)) - net;
        const double index = (units * price) - net;
        const double regularGain = wealthOf(regular.holding, price) - regular.holding.bought;
        years.prepend(Year{isFirst ? first : QDate(number, 1, 1), stop, yours / putIn * kPercent, index / putIn * kPercent,
                           regularGain / putIn * kPercent,
                           changePercent(priceOf(indexPrices, start), price), roundCents(yours - regularGain)});
    }
    return years;
}

// The flows of a way that has only the index.
QVector<Step> stepsOf(const QVector<InvestmentCalc::CashFlow>& flows, const QVector<Data::DatedPrice>& indexPrices,
                      double lastPrice)
{
    QVector<Step> steps;
    for (auto flow = flows.crbegin(); flow != flows.crend(); ++flow) {
        if (flow->cents != 0) {
            const double price = priceOf(indexPrices, flow->date);
            steps.append(Step{flow->date, flow->cents, price,
                              roundCents(static_cast<double>(flow->cents) / price * lastPrice)});
        }
    }
    return steps;
}

// The change of the price of the index a year, or NaN for a short time.
double marketAnnualOf(double from, double to, qint64 days)
{
    return days < kMinAgeDays || from <= 0
        ? std::nan("") : (std::pow(to / from, kDaysPerYear / static_cast<double>(days)) - 1.0) * kPercent;
}

// How long, and how often, the user is on the same side of the regular investor
// as on the last point. The gains compare: before the end, the two did not put in
// the same money yet.
void setLead(Result& result)
{
    const QVector<Point>& points = result.points;
    const auto side = [](const Point& point) {
        const qint64 gap = (point.yourCents - point.investedCents)
            - (point.regularCents - point.regularInvestedCents);
        return gap > 0 ? 1 : (gap < 0 ? -1 : 0);
    };
    QDate since = points.last().date;
    for (qsizetype i = points.size() - 1; i >= 0 && side(points.at(i)) == side(points.last()); --i) {
        since = points.at(i).date;
    }
    result.leadDays = static_cast<int>(since.daysTo(points.last().date));
    qint64 days = 0;
    for (qsizetype i = 1; i < points.size(); ++i) {
        if (side(points.at(i)) == side(points.last())) {
            days += points.at(i - 1).date.daysTo(points.at(i).date);
            result.leadIsBack = result.leadIsBack || points.at(i).date < since;
        }
    }
    const qint64 all = std::max<qint64>(1, points.first().date.daysTo(points.last().date));
    result.leadPercent = static_cast<int>(std::lround(static_cast<double>(days) / static_cast<double>(all) * kPercent));
}

// The line that makes the whole gap with the regular investor, or -1: with the
// index in its place, on the same dates, the user is on the other side. `lines`: the best gap first.
int decisiveLineOf(const QVector<Line>& lines, qint64 gapCents)
{
    if (lines.size() < 2 || gapCents == 0) {
        return -1;
    }
    const qsizetype i = gapCents > 0 ? 0 : lines.size() - 1;
    const qint64 without = gapCents - lines.at(i).gapCents();
    const bool otherSide = gapCents > 0 ? without <= 0 : without >= 0;
    return otherSide ? static_cast<int>(i) : -1;
}

// A point a day for a short period, then a week (or less often for a long one),
// and one on the end date.
QVector<QDate> pointDates(const QDate& first, const QDate& end)
{
    const qint64 days = first.daysTo(end);
    const qint64 step = std::max<qint64>(days <= kDailyDays ? 1 : kDaysPerWeek, (days / kMaxPoints) + 1);
    QVector<QDate> dates;
    for (QDate date = first; date < end; date = date.addDays(step)) {
        dates.append(date);
    }
    dates.append(end);
    return dates;
}

} // namespace

Verdict verdictOf(double gapPoints)
{
    if (gapPoints <= -kMuchPoints) {
        return Verdict::MuchWorse;
    }
    if (gapPoints <= -kSamePoints) {
        return Verdict::Worse;
    }
    if (gapPoints < kSamePoints) {
        return Verdict::SameAsIndex;
    }
    return gapPoints < kMuchPoints ? Verdict::Better : Verdict::MuchBetter;
}

std::optional<Result> compare(const QVector<Data::InvestmentAsset>& assets,
                              const QVector<Data::DatedPrice>& indexPrices, const QDate& end,
                              const QDate& startDate)
{
    const QDate start = startDate < end ? startDate : QDate();
    QVector<Trade> trades = tradesOf(assets, end);
    if (start.isValid()) {
        openOn(trades, assets, start);
    }
    const auto first = std::find_if(trades.cbegin(), trades.cend(),
                                    [](const Trade& trade) { return !trade.isSell && trade.cents > 0; });
    if (first == trades.cend() || priceOf(indexPrices, first->date) <= 0) {
        return std::nullopt;
    }

    Result result;
    result.from = first->date;
    if (start.isValid() && result.from == start) {
        result.openingCents = InvestmentCalc::valueCentsAt(assets, start);
    }
    // A sell before the first buy has nothing to sell.
    trades.removeIf([&result](const Trade& trade) { return trade.date < result.from; });
    const QVector<Day> days = daysOf(trades);
    result.pocketCents = days.last().pocketCents;
    double weightedDays = 0;
    for (const Day& day : days) {
        result.investedCents += day.newCents;
        weightedDays += static_cast<double>(day.newCents) * static_cast<double>(day.date.daysTo(end));
    }
    if (result.investedCents <= 0) {
        return std::nullopt;
    }
    result.ageDays = static_cast<int>(weightedDays / static_cast<double>(result.investedCents));

    const QVector<QDate> partDates = partDatesOf(result.from, result.openingCents > 0, end);
    result.regularParts = static_cast<int>(partDates.size());
    const double part = static_cast<double>(result.investedCents - result.openingCents)
        / static_cast<double>(partDates.size());
    result.regularPartCents = roundCents(part);
    double regularDays = static_cast<double>(result.openingCents) * static_cast<double>(result.from.daysTo(end));
    for (const QDate& date : partDates) {
        regularDays += part * static_cast<double>(date.daysTo(end));
    }
    result.regularAgeDays = static_cast<int>(regularDays / static_cast<double>(result.investedCents));

    QVector<Holding> held(assets.size()); // the index of each line
    QVector<qint64> paid(assets.size(), 0);
    QVector<qint64> received(assets.size(), 0);
    double missing = 0; // the money of the sells that the index did not have
    Regular regular;
    QVector<InvestmentCalc::CashFlow> yourFlows;
    QVector<InvestmentCalc::CashFlow> indexFlows;
    qint64 newMoney = 0;
    qint64 pocket = 0;
    qsizetype nextDay = 0;
    qsizetype nextTrade = 0;
    qsizetype nextPart = 0;

    if (result.openingCents > 0) {
        regular.buy(result.from, static_cast<double>(result.openingCents), priceOf(indexPrices, result.from));
    }

    const auto playParts = [&](const QDate& date) {
        while (nextPart < partDates.size() && partDates.at(nextPart) <= date) {
            const QDate day = partDates.at(nextPart++);
            regular.buy(day, part, priceOf(indexPrices, day));
        }
    };
    const auto playDay = [&](const Day& day) {
        const double price = priceOf(indexPrices, day.date);
        for (; nextTrade < trades.size() && trades.at(nextTrade).date == day.date; ++nextTrade) {
            const Trade& trade = trades.at(nextTrade);
            const double cents = static_cast<double>(trade.cents);
            if (trade.isSell) {
                received[trade.asset] += trade.cents;
                yourFlows.append({day.date, -trade.cents});
                sellIndex(held[trade.asset], cents, price);
                indexFlows.append({day.date, -trade.cents});
                continue;
            }
            paid[trade.asset] += trade.cents;
            yourFlows.append({day.date, trade.cents});
            const double kept = std::min(cents, missing);
            missing -= kept;
            buyIndex(held[trade.asset], cents - kept, price);
            indexFlows.append({day.date, roundCents(cents - kept)});
        }
        // A line can owe units to the others: its gain is above the one of the
        // index, and it paid for another line. All the lines together cannot.
        double units = 0;
        for (const Holding& holding : std::as_const(held)) {
            units += holding.units;
        }
        if (units < 0) {
            for (Holding& holding : held) {
                sellIndex(holding, holding.units * price, price);
                holding.units = 0;
            }
            missing -= units * price;
            indexFlows.append({day.date, roundCents(-units * price)});
        }
        if (day.outCents > 0) {
            regular.takeOut(day.date, static_cast<double>(day.outCents), price);
        }
        newMoney += day.newCents;
        pocket = day.pocketCents;
    };
    const auto playTo = [&](const QDate& date) {
        for (; nextDay < days.size() && days.at(nextDay).date <= date; ++nextDay) {
            playParts(days.at(nextDay).date);
            playDay(days.at(nextDay));
        }
        playParts(date);
    };

    // The return a year of a short time says nothing.
    const auto returnOf = [&result](const QVector<InvestmentCalc::CashFlow>& flows, const QDate& date, qint64 valueCents,
                                    double gainCents, double putInCents) {
        return Return{putInCents > 0 ? gainCents / putInCents * kPercent : 0.0,
                      result.from.daysTo(date) < kMinAgeDays
                          ? std::nan("") : InvestmentCalc::annualizedReturnPercent(flows, date, valueCents)};
    };
    const double marketStart = priceOf(indexPrices, result.from);
    for (const QDate& date : pointDates(result.from, end)) {
        playTo(date);
        const double price = priceOf(indexPrices, date);
        double indexGain = 0;
        double indexUnits = 0;
        for (const Holding& holding : std::as_const(held)) {
            indexGain += wealthOf(holding, price) - holding.bought;
            indexUnits += holding.units;
        }
        const qint64 value = InvestmentCalc::valueCentsAt(assets, date);
        const double putIn = static_cast<double>(newMoney);
        const double regularWealth = wealthOf(regular.holding, price);
        result.points.append(Point{
            date, newMoney, value + pocket, newMoney + roundCents(indexGain), roundCents(regularWealth), roundCents(regular.holding.bought),
            returnOf(yourFlows, date, value, static_cast<double>(value + pocket - newMoney), putIn),
            returnOf(indexFlows, date, roundCents(indexUnits * price), indexGain, putIn),
            returnOf(regular.flows, date, roundCents(regular.holding.units * price), regularWealth - regular.holding.bought,
                     regular.holding.bought),
            Return{changePercent(marketStart, price), marketAnnualOf(marketStart, price, result.from.daysTo(date))}});
    }

    const double last = priceOf(indexPrices, end);
    Holding index;
    for (qsizetype i = 0; i < assets.size(); ++i) {
        const Holding& holding = held.at(i);
        index.units += holding.units;
        index.bought += holding.bought;
        index.received += holding.received;
        if (paid.at(i) <= 0) {
            continue;
        }
        const Data::InvestmentAsset& asset = assets.at(i);
        result.lines.append(Line{asset.id, asset.name, paid.at(i),
                                 InvestmentCalc::positionAt(asset, end).valueCents + received.at(i) - paid.at(i),
                                 roundCents(wealthOf(holding, last) - holding.bought)});
    }
    std::stable_sort(result.lines.begin(), result.lines.end(),
                     [](const Line& a, const Line& b) { return a.gapCents() > b.gapCents(); });

    const qint64 value = InvestmentCalc::valueCentsAt(assets, end);
    const auto outcomeOf = [&end](const QVector<InvestmentCalc::CashFlow>& flows, qint64 valueCents, qint64 wealthCents,
                                  qint64 gainCents) {
        return Outcome{wealthCents, gainCents, InvestmentCalc::annualizedReturnPercent(flows, end, valueCents)};
    };
    const qint64 yourWealth = value + result.pocketCents;
    result.you = outcomeOf(yourFlows, value, yourWealth, yourWealth - result.investedCents);
    const qint64 indexGain = roundCents(wealthOf(index, last) - index.bought);
    result.index = outcomeOf(indexFlows, roundCents(index.units * last), result.investedCents + indexGain, indexGain);
    const qint64 regularWealth = roundCents(wealthOf(regular.holding, last));
    result.regular = outcomeOf(regular.flows, roundCents(regular.holding.units * last), regularWealth,
                               regularWealth - roundCents(regular.holding.bought));
    const double years = std::max(1.0, static_cast<double>(result.from.daysTo(end)) / kDaysPerYear);
    result.gapPoints = static_cast<double>(result.you.gainCents - result.regular.gainCents)
        / static_cast<double>(result.investedCents) * kPercent / years;
    const bool tooEarly = start.isValid() ? result.from.daysTo(end) < kMinPeriodDays : result.ageDays < kMinAgeDays;
    result.verdict = tooEarly ? Verdict::TooEarly : verdictOf(result.gapPoints);
    result.indexSteps = stepsOf(indexFlows, indexPrices, last);
    result.regularSteps = stepsOf(regular.flows, indexPrices, last);
    setLead(result);
    result.decisiveLine = decisiveLineOf(result.lines, result.you.gainCents - result.regular.gainCents);
    result.buys = buysOf(assets, indexPrices, start, end);
    result.years = yearsOf(assets, trades, indexPrices, result, end);
    return result;
}

} // namespace Retrospective
