#include "calc/InvestmentCalc.h"

#include "utils/Money.h"

#include <algorithm>
#include <cmath>
#include <iterator>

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

// units × price in whole cents.
qint64 amountCents(qint64 units, double price)
{
    return Money::toCents(fromUnits(units) * price);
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

} // namespace InvestmentCalc
