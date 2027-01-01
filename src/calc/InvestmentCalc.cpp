#include "calc/InvestmentCalc.h"

#include "utils/Money.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace InvestmentCalc {

namespace {

constexpr double kPercent = 100.0;
constexpr double kPriceScale = 1e6; // 10^kPriceDecimals

int kindOrder(Data::AssetOperationKind kind)
{
    switch (kind) {
    case Data::AssetOperationKind::Buy: return 0;
    case Data::AssetOperationKind::Sell: return 1;
    case Data::AssetOperationKind::Price: return 2;
    }
    return 2;
}

} // namespace

qint64 toUnits(double quantity)
{
    if (!std::isfinite(quantity)) {
        return 0;
    }
    const double bounded = std::clamp(quantity, -kMaxQuantity, kMaxQuantity);
    return static_cast<qint64>(std::llround(bounded * static_cast<double>(kUnitsPerUnit)));
}

double fromUnits(qint64 units)
{
    return static_cast<double>(units) / static_cast<double>(kUnitsPerUnit);
}

qint64 amountCents(qint64 units, double price)
{
    return Money::toCents(fromUnits(units) * price);
}

qint64 tradeCents(const Data::AssetOperation& operation)
{
    const qint64 fees = Money::toCents(operation.fees);
    switch (operation.kind) {
    case Data::AssetOperationKind::Buy: return amountCents(toUnits(operation.quantity), operation.unitPrice) + fees;
    case Data::AssetOperationKind::Sell: return amountCents(toUnits(operation.quantity), operation.unitPrice) - fees;
    case Data::AssetOperationKind::Price: break;
    }
    return 0;
}

double roundQuantity(double quantity)
{
    return std::isfinite(quantity) ? fromUnits(toUnits(quantity)) : quantity;
}

double roundPrice(double price)
{
    return isValidPrice(price) ? static_cast<double>(std::llround(price * kPriceScale)) / kPriceScale : price;
}

bool isValidQuantity(double quantity)
{
    return std::isfinite(quantity) && quantity <= kMaxQuantity && toUnits(quantity) > 0;
}

bool isValidPrice(double price)
{
    return std::isfinite(price) && price >= 0 && price <= Money::kMaxAmount;
}

QVector<Data::AssetOperation> sorted(QVector<Data::AssetOperation> operations)
{
    std::stable_sort(operations.begin(), operations.end(), [](const auto& a, const auto& b) {
        if (a.date != b.date) {
            return a.date < b.date;
        }
        if (kindOrder(a.kind) != kindOrder(b.kind)) {
            return kindOrder(a.kind) < kindOrder(b.kind);
        }
        return a.id < b.id;
    });
    return operations;
}

double Position::averageCost() const
{
    return units > 0 ? Money::fromCents(costCents) / fromUnits(units) : 0.0;
}

std::optional<Data::DatedPrice> priceOn(const QVector<Data::DatedPrice>& prices, const QDate& date)
{
    const auto after = std::upper_bound(prices.cbegin(), prices.cend(), date,
                                        [](const QDate& day, const Data::DatedPrice& price) { return day < price.date; });
    if (after == prices.cbegin()) {
        return std::nullopt;
    }
    return *std::prev(after);
}

std::optional<PriceGap> farFromOnline(const QVector<Data::AssetOperation>& operations,
                                      const QVector<Data::DatedPrice>& prices)
{
    for (const Data::AssetOperation& op : sorted(operations)) {
        // A price of 0 is a gift of units, not a price of the market.
        if (op.kind == Data::AssetOperationKind::Price || op.unitPrice <= 0) {
            continue;
        }
        const std::optional<Data::DatedPrice> online = priceOn(prices, op.date);
        if (online && (op.unitPrice > online->price * kMaxPriceRatio || op.unitPrice * kMaxPriceRatio < online->price)) {
            return PriceGap{op.date, op.unitPrice, online->price};
        }
    }
    return std::nullopt;
}

Position positionAt(const Data::InvestmentAsset& asset, const QDate& date)
{
    Position position;
    if (!date.isValid()) {
        return position;
    }
    for (const Data::AssetOperation& op : sorted(asset.operations)) {
        if (!op.date.isValid() || op.date > date) {
            continue;
        }
        const qint64 units = toUnits(op.quantity);
        switch (op.kind) {
        case Data::AssetOperationKind::Buy: {
            const qint64 paid = amountCents(units, op.unitPrice) + Money::toCents(op.fees);
            position.units += units;
            position.costCents += paid;
            position.investedCents += paid;
            break;
        }
        case Data::AssetOperationKind::Sell: {
            const qint64 sold = std::min(units, position.units);
            const qint64 received = amountCents(units, op.unitPrice) - Money::toCents(op.fees);
            qint64 removedCost = position.costCents;
            if (sold < position.units && position.units > 0) {
                removedCost = static_cast<qint64>(std::llround(static_cast<double>(position.costCents)
                                                               * static_cast<double>(sold)
                                                               / static_cast<double>(position.units)));
            }
            position.units -= sold;
            position.costCents -= removedCost;
            position.investedCents -= received;
            position.realizedCents += received - removedCost;
            break;
        }
        case Data::AssetOperationKind::Price:
            break;
        }
        // A buy or a sell gives a price too; a price update of the same date
        // comes after them (sorted()), so it wins.
        position.unitPrice = op.unitPrice;
        position.priceDate = op.date;
    }
    if (!asset.onlinePrices.isEmpty()
        && (!position.priceDate.isValid() || position.priceDate <= asset.onlinePrices.last().date)) {
        if (const std::optional<Data::DatedPrice> online = priceOn(asset.onlinePrices, date)) {
            position.unitPrice = online->price;
            position.priceDate = online->date;
        }
    }
    position.valueCents = amountCents(position.units, position.unitPrice);
    return position;
}

double gainPercent(qint64 gainCents, qint64 investedCents)
{
    if (investedCents <= 0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return static_cast<double>(gainCents) / static_cast<double>(investedCents) * 100.0;
}

Totals totalsAt(const QVector<Data::InvestmentAsset>& assets, const QDate& date)
{
    Totals totals;
    for (const Data::InvestmentAsset& asset : assets) {
        const Position position = positionAt(asset, date);
        totals.valueCents += position.valueCents;
        totals.costCents += position.costCents;
        totals.investedCents += position.investedCents;
        totals.realizedCents += position.realizedCents;
    }
    return totals;
}

qint64 valueCentsAt(const QVector<Data::InvestmentAsset>& assets, const QDate& date)
{
    return totalsAt(assets, date).valueCents;
}

bool unitsNeverNegative(const QVector<Data::AssetOperation>& operations)
{
    qint64 units = 0;
    for (const Data::AssetOperation& op : sorted(operations)) {
        if (op.kind == Data::AssetOperationKind::Buy) {
            units += toUnits(op.quantity);
        } else if (op.kind == Data::AssetOperationKind::Sell) {
            units -= toUnits(op.quantity);
            if (units < 0) {
                return false;
            }
        }
    }
    return true;
}

QDate firstDate(const QVector<Data::InvestmentAsset>& assets)
{
    QDate first;
    for (const Data::InvestmentAsset& asset : assets) {
        for (const Data::AssetOperation& op : asset.operations) {
            if (op.date.isValid() && (!first.isValid() || op.date < first)) {
                first = op.date;
            }
        }
    }
    return first;
}

double performancePercent(qint64 startValueCents, qint64 endValueCents, qint64 netInvestedCents)
{
    const qint64 atWork = startValueCents + std::max<qint64>(netInvestedCents, 0);
    if (atWork <= 0) {
        return 0.0;
    }
    const qint64 gain = endValueCents - startValueCents - netInvestedCents;
    return static_cast<double>(gain) / static_cast<double>(atWork) * kPercent;
}

double performancePercent(const QVector<Data::InvestmentAsset>& assets, const QDate& eve, const QDate& end)
{
    double chained = 1.0;
    Totals start = totalsAt(assets, eve);
    QDate day = eve;
    for (int month = 1; day < end; ++month) {
        day = std::min(eve.addMonths(month), end);
        const Totals now = totalsAt(assets, day);
        chained *= 1.0 + (performancePercent(start.valueCents, now.valueCents, now.investedCents - start.investedCents) / kPercent);
        start = now;
    }
    return (chained - 1.0) * kPercent;
}

QVector<qint64> monthlyGainCents(const QVector<Data::InvestmentAsset>& assets, const QDate& first, const QDate& today)
{
    QVector<qint64> gains;
    QDate month(first.year(), first.month(), 1);
    qint64 before = totalsAt(assets, month.addDays(-1)).gainCents();
    while (month <= today) {
        const QDate next = month.addMonths(1);
        const qint64 now = totalsAt(assets, std::min(next.addDays(-1), today)).gainCents();
        gains.append(now - before);
        before = now;
        month = next;
    }
    return gains;
}

QVector<CashFlow> cashFlows(const QVector<Data::InvestmentAsset>& assets)
{
    QVector<CashFlow> flows;
    for (const Data::InvestmentAsset& asset : assets) {
        for (const Data::AssetOperation& op : asset.operations) {
            if (op.kind == Data::AssetOperationKind::Buy) {
                flows.append(CashFlow{op.date, amountCents(toUnits(op.quantity), op.unitPrice) + Money::toCents(op.fees)});
            } else if (op.kind == Data::AssetOperationKind::Sell) {
                flows.append(CashFlow{op.date, -(amountCents(toUnits(op.quantity), op.unitPrice) - Money::toCents(op.fees))});
            }
        }
    }
    std::sort(flows.begin(), flows.end(), [](const CashFlow& a, const CashFlow& b) { return a.date < b.date; });
    return flows;
}

double annualizedReturnPercent(const QVector<CashFlow>& flows, const QDate& endDate, qint64 endValueCents)
{
    constexpr double kDaysPerYear = 365.0;
    constexpr double kLowRate = -0.99;
    constexpr double kHighRate = 10.0;
    constexpr int kSteps = 200;
    if (flows.isEmpty() || !endDate.isValid()) {
        return std::nan("");
    }
    QDate first = flows.first().date;
    for (const CashFlow& flow : flows) {
        first = std::min(first, flow.date);
    }
    if (first.daysTo(endDate) < kMinAnnualizedDays) {
        return std::nan("");
    }
    // What the flows are worth at endDate with the rate r, less the value: it
    // grows with r when the money put in is more than the money taken out.
    const auto gap = [&](double rate) {
        double sum = 0;
        for (const CashFlow& flow : flows) {
            const double years = static_cast<double>(flow.date.daysTo(endDate)) / kDaysPerYear;
            sum += static_cast<double>(flow.cents) * std::pow(1.0 + rate, years);
        }
        return sum - static_cast<double>(endValueCents);
    };
    double low = kLowRate;
    double high = kHighRate;
    double gapLow = gap(low);
    const double gapHigh = gap(high);
    if (!std::isfinite(gapLow) || !std::isfinite(gapHigh) || (gapLow > 0) == (gapHigh > 0)) {
        return std::nan("");
    }
    for (int i = 0; i < kSteps; ++i) {
        const double middle = (low + high) / 2;
        if (middle == low || middle == high) {
            break; // no number between the two
        }
        const double gapMiddle = gap(middle);
        if ((gapMiddle > 0) == (gapLow > 0)) {
            low = middle;
            gapLow = gapMiddle;
        } else {
            high = middle;
        }
    }
    return (low + high) / 2 * kPercent;
}

} // namespace InvestmentCalc
