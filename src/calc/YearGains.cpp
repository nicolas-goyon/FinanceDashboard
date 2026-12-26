#include "calc/YearGains.h"

#include "calc/InvestmentCalc.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace YearGains {

namespace {

// `cents` × part ÷ whole, in whole cents.
qint64 shareOf(qint64 cents, qint64 part, qint64 whole)
{
    return std::llround(static_cast<double>(cents) * (static_cast<double>(part) / static_cast<double>(whole)));
}

void addAsset(Gains& gains, const Data::InvestmentAsset& asset, const QDate& before, const QDate& end)
{
    const InvestmentCalc::Position start = InvestmentCalc::positionAt(asset, before);
    qint64 heldUnits = start.units;
    qint64 boughtUnits = 0;
    gains.held.putInCents += start.valueCents;
    gains.active = gains.active || heldUnits > 0;

    for (const Data::AssetOperation& op : InvestmentCalc::sorted(asset.operations)) {
        if (op.kind == Data::AssetOperationKind::Price || !op.date.isValid() || op.date <= before || op.date > end) {
            continue;
        }
        gains.active = true;
        const qint64 units = InvestmentCalc::toUnits(op.quantity);
        const qint64 cents = InvestmentCalc::tradeCents(op);
        if (op.kind == Data::AssetOperationKind::Buy) {
            boughtUnits += units;
            gains.bought.putInCents += cents;
            continue;
        }
        const qint64 fromHeld = std::min(units, heldUnits);
        const qint64 fromBought = std::min(units - fromHeld, boughtUnits);
        const qint64 sold = fromHeld + fromBought;
        const qint64 heldCents = sold > 0 ? shareOf(cents, fromHeld, sold) : 0;
        gains.held.soldCents += heldCents;
        gains.bought.soldCents += cents - heldCents;
        heldUnits -= fromHeld;
        boughtUnits -= fromBought;
    }

    const InvestmentCalc::Position last = InvestmentCalc::positionAt(asset, end);
    const qint64 heldValue = InvestmentCalc::amountCents(heldUnits, last.unitPrice);
    gains.held.valueCents += heldValue;
    // The rest, so that the two parts add up to the value of the line.
    gains.bought.valueCents += last.valueCents - heldValue;
}

qint64 reinvestedCents(const QVector<Data::InvestmentAsset>& assets, const QDate& before, const QDate& end)
{
    QVector<InvestmentCalc::CashFlow> flows = InvestmentCalc::cashFlows(assets);
    flows.removeIf([&](const InvestmentCalc::CashFlow& flow) { return flow.date <= before || flow.date > end; });
    // On one day, the sells first: their money can buy again.
    std::stable_sort(flows.begin(), flows.end(), [](const auto& a, const auto& b) {
        return a.date != b.date ? a.date < b.date : a.cents < 0 && b.cents >= 0;
    });
    qint64 available = 0;
    qint64 reinvested = 0;
    for (const InvestmentCalc::CashFlow& flow : std::as_const(flows)) {
        if (flow.cents < 0) {
            available -= flow.cents;
        } else {
            const qint64 again = std::min(available, flow.cents);
            available -= again;
            reinvested += again;
        }
    }
    return reinvested;
}

} // namespace

double Part::gainPercent() const
{
    return InvestmentCalc::gainPercent(gainCents(), putInCents);
}

double Gains::gainPercent() const
{
    return InvestmentCalc::gainPercent(gainCents(), held.putInCents + bought.putInCents - reinvestedCents);
}

Gains between(const QVector<Data::InvestmentAsset>& assets, const QDate& before, const QDate& end)
{
    Gains gains;
    for (const Data::InvestmentAsset& asset : assets) {
        addAsset(gains, asset, before, end);
    }
    gains.reinvestedCents = reinvestedCents(assets, before, end);
    return gains;
}

} // namespace YearGains
