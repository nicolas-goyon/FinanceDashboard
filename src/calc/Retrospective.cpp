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
constexpr int kDaysPerWeek = 7;
constexpr int kDailyDays = 92; // a point a day up to 3 months
constexpr int kMaxPoints = 260; // a weekly point for 5 years, then fewer

// A buy or a sell of a line, and what it does to the index held for the line.
struct Trade {
    QDate  date;
    qsizetype asset = 0;
    qint64 cents = 0;     // the money of a buy (with fees), or of a sell (after fees)
    bool   isSell = false;
    double soldPart = 0;  // of the units of the line
    double portfolioPart = 0; // of the value of the portfolio before the sell
};

// Units of the index, held for one line or by the regular investor.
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

// The buys and the sells up to `end`, in the order of the calculation.
QVector<Trade> tradesOf(const QVector<Data::InvestmentAsset>& assets, const QDate& end)
{
    QVector<Trade> trades;
    for (qsizetype i = 0; i < assets.size(); ++i) {
        qint64 units = 0;
        for (const Data::AssetOperation& op : InvestmentCalc::sorted(assets.at(i).operations)) {
            if (op.kind == Data::AssetOperationKind::Price || op.date > end) {
                continue;
            }
            const qint64 quantity = InvestmentCalc::toUnits(op.quantity);
            const qint64 amount = InvestmentCalc::amountCents(quantity, op.unitPrice);
            const qint64 fees = Money::toCents(op.fees);
            Trade trade;
            trade.date = op.date;
            trade.asset = i;
            if (op.kind == Data::AssetOperationKind::Buy) {
                trade.cents = amount + fees;
                units += quantity;
            } else {
                trade.isSell = true;
                trade.cents = amount - fees;
                trade.soldPart = units > 0
                    ? std::min(1.0, static_cast<double>(quantity) / static_cast<double>(units)) : 0.0;
                units = std::max<qint64>(0, units - quantity);
            }
            trades.append(trade);
        }
    }
    std::stable_sort(trades.begin(), trades.end(), [](const Trade& a, const Trade& b) {
        return a.date != b.date ? a.date < b.date : a.isSell < b.isSell;
    });
    // A sell takes a part of the portfolio: the value sold against the value
    // that is left at the end of the day and the value sold that day.
    for (qsizetype i = 0; i < trades.size();) {
        qsizetype next = i;
        double sold = 0;
        while (next < trades.size() && trades.at(next).date == trades.at(i).date) {
            sold += trades.at(next).isSell ? static_cast<double>(trades.at(next).cents) : 0.0;
            ++next;
        }
        if (sold > 0) {
            double before = static_cast<double>(InvestmentCalc::valueCentsAt(assets, trades.at(i).date)) + sold;
            for (qsizetype k = i; k < next; ++k) {
                if (trades.at(k).isSell) {
                    const double cents = static_cast<double>(trades.at(k).cents);
                    trades[k].portfolioPart = before > 0 ? std::clamp(cents / before, 0.0, 1.0) : 0.0;
                    before -= cents;
                }
            }
        }
        i = next;
    }
    return trades;
}

void buyIndex(Holding& holding, double cents, double price)
{
    holding.units += cents / price;
    holding.bought += cents;
}

// Sells `part` of the holding, and returns the money in cents.
double sellIndex(Holding& holding, double part, double price)
{
    const double units = holding.units * part;
    holding.units -= units;
    const double cents = units * price;
    holding.received += cents;
    return cents;
}

double wealthOf(const Holding& holding, double price)
{
    return (holding.units * price) + holding.received;
}

Outcome outcomeOf(const QVector<InvestmentCalc::CashFlow>& flows, const QDate& end, double value, double bought,
                  double received)
{
    Outcome outcome;
    outcome.wealthCents = roundCents(value + received);
    outcome.gainCents = outcome.wealthCents - roundCents(bought);
    outcome.annualPercent = InvestmentCalc::annualizedReturnPercent(flows, end, roundCents(value));
    return outcome;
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
                    const QDate& end)
{
    QVector<Buy> buys;
    const double lastIndex = priceOf(indexPrices, end);
    for (const Data::InvestmentAsset& asset : assets) {
        const double lastPrice = InvestmentCalc::positionAt(asset, end).unitPrice;
        for (const Data::AssetOperation& op : asset.operations) {
            if (op.kind != Data::AssetOperationKind::Buy || op.date > end) {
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
                              const QVector<Data::DatedPrice>& indexPrices, const QDate& end)
{
    const QVector<Trade> trades = tradesOf(assets, end);
    const auto first = std::find_if(trades.cbegin(), trades.cend(),
                                    [](const Trade& trade) { return !trade.isSell && trade.cents > 0; });
    if (first == trades.cend() || priceOf(indexPrices, first->date) <= 0) {
        return std::nullopt;
    }

    Result result;
    result.firstBuy = first->date;
    double weightedDays = 0;
    for (const Trade& trade : trades) {
        if (trade.isSell) {
            result.soldCents += trade.cents;
        } else {
            result.investedCents += trade.cents;
            weightedDays += static_cast<double>(trade.cents) * static_cast<double>(trade.date.daysTo(end));
        }
    }
    result.ageDays = static_cast<int>(weightedDays / static_cast<double>(result.investedCents));

    // The parts of the regular investor: the day of the first buy, each month.
    QVector<QDate> partDates;
    for (QDate date = result.firstBuy; date <= end;
         date = result.firstBuy.addMonths(static_cast<int>(partDates.size()))) {
        partDates.append(date);
    }
    result.regularParts = static_cast<int>(partDates.size());
    const double part = static_cast<double>(result.investedCents) / static_cast<double>(partDates.size());
    result.regularPartCents = roundCents(part);

    QVector<Holding> held(assets.size()); // the index of each line
    QVector<qint64> paid(assets.size(), 0);
    QVector<qint64> received(assets.size(), 0);
    Holding regular;
    QVector<InvestmentCalc::CashFlow> yourFlows;
    QVector<InvestmentCalc::CashFlow> indexFlows;
    QVector<InvestmentCalc::CashFlow> regularFlows;
    qsizetype nextTrade = 0;
    qsizetype nextPart = 0;

    // Plays the trades and the parts up to `date`, day by day: the parts of a
    // day come before its trades.
    const auto playTo = [&](const QDate& date) {
        while (nextTrade < trades.size() || nextPart < partDates.size()) {
            const bool isPart = nextPart < partDates.size()
                && (nextTrade >= trades.size() || partDates.at(nextPart) <= trades.at(nextTrade).date);
            const QDate day = isPart ? partDates.at(nextPart) : trades.at(nextTrade).date;
            if (day > date) {
                return;
            }
            const double price = priceOf(indexPrices, day);
            if (isPart) {
                buyIndex(regular, part, price);
                regularFlows.append({day, roundCents(part)});
                ++nextPart;
                continue;
            }
            const Trade& trade = trades.at(nextTrade++);
            Holding& holding = held[trade.asset];
            if (!trade.isSell) {
                buyIndex(holding, static_cast<double>(trade.cents), price);
                paid[trade.asset] += trade.cents;
                yourFlows.append({day, trade.cents});
                indexFlows.append({day, trade.cents});
                continue;
            }
            received[trade.asset] += trade.cents;
            yourFlows.append({day, -trade.cents});
            indexFlows.append({day, -roundCents(sellIndex(holding, trade.soldPart, price))});
            regularFlows.append({day, -roundCents(sellIndex(regular, trade.portfolioPart, price))});
        }
    };

    const auto sum = [](const QVector<qint64>& cents) {
        qint64 total = 0;
        for (const qint64 value : cents) {
            total += value;
        }
        return total;
    };
    for (const QDate& date : pointDates(result.firstBuy, end)) {
        playTo(date);
        const double price = priceOf(indexPrices, date);
        double index = 0;
        for (const Holding& holding : std::as_const(held)) {
            index += wealthOf(holding, price);
        }
        result.points.append(Point{date, sum(paid), InvestmentCalc::valueCentsAt(assets, date) + sum(received),
                                   roundCents(index), roundCents(wealthOf(regular, price))});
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

    result.you = outcomeOf(yourFlows, end, static_cast<double>(InvestmentCalc::valueCentsAt(assets, end)),
                           static_cast<double>(result.investedCents), static_cast<double>(result.soldCents));
    result.index = outcomeOf(indexFlows, end, index.units * last, index.bought, index.received);
    result.regular = outcomeOf(regularFlows, end, regular.units * last, regular.bought, regular.received);
    const double gap = result.gapPoints();
    result.verdict = result.ageDays < kMinAgeDays || !std::isfinite(gap) ? Verdict::TooEarly : verdictOf(gap);
    result.buys = buysOf(assets, indexPrices, end);
    return result;
}

} // namespace Retrospective
