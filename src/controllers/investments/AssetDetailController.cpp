#include "AssetDetailController.h"

#include "calc/InvestmentCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "db/Database.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <limits>

using KpiHelp::explained;

namespace {

constexpr double kPercent = 100.0;
constexpr double kValueAxisHeadroom = 1.1; // 10 % above the highest value
constexpr double kPriceMargin = 0.1;        // the unit price chart: a tenth of the range
constexpr double kFlatPriceMargin = 0.05;
constexpr int kMaxMonths = 240;
constexpr int kStaleDays = 7;
constexpr int kWeekDays = 7;
constexpr int kMonthDays = 31;
constexpr int kMoneyDecimals = 2;

int toneOf(double value)
{
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString percentText(double pct, bool plus = true)
{
    if (!std::isfinite(pct)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(plus && pct > 0 ? QStringLiteral("+") : QString(),
                                        QLocale().toString(pct, 'f', 1));
}

double ratioPercent(qint64 part, qint64 whole)
{
    return whole != 0 ? static_cast<double>(part) / static_cast<double>(whole) * kPercent
                      : std::numeric_limits<double>::quiet_NaN();
}

// Up to `decimals` decimals, without the zeros at the end (as InvestmentsController).
QString number(double value, int decimals, int minDecimals = 0)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    QString text = locale.toString(value, 'f', decimals);
    const QChar point = locale.decimalPoint().at(0);
    const qsizetype dot = text.indexOf(point);
    if (dot < 0) {
        return text;
    }
    qsizetype end = text.size();
    while (end > dot + 1 + minDecimals && text.at(end - 1) == QLatin1Char('0')) {
        --end;
    }
    if (end == dot + 1) {
        --end;
    }
    return text.left(end);
}

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

} // namespace

AssetDetailController::AssetDetailController(QObject* parent)
    : QObject(parent)
{
}

void AssetDetailController::setAssetId(int assetId)
{
    if (assetId == m_assetId) {
        return;
    }
    m_assetId = assetId;
    reload();
}

void AssetDetailController::setMonths(int months)
{
    months = Periods::bounded(months, kMaxMonths);
    if (months == m_months) {
        return;
    }
    m_months = months;
    compute();
}

void AssetDetailController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        compute();
    }
}

QString AssetDetailController::currencySymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(m_currency));
}

QString AssetDetailController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(m_currency), plus);
}

void AssetDetailController::reload()
{
    m_asset = Data::InvestmentAsset();
    m_accountName.clear();
    m_currency.clear();
    m_accountAssets.clear();
    m_portfolioAssets.clear();

    struct Loaded {
        Data::Account account;
        QVector<Data::InvestmentAsset> assets;
    };
    QVector<Loaded> accounts;
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        Loaded loaded{account, Database::instance().loadInvestmentAssets(account.id)};
        for (const Data::InvestmentAsset& asset : std::as_const(loaded.assets)) {
            if (asset.id == m_assetId) {
                m_asset = asset;
                m_accountName = account.name;
                m_currency = account.currency;
                m_accountAssets = loaded.assets;
            }
        }
        accounts.append(loaded);
    }
    // The portfolio: the investment accounts in the currency of the line.
    for (const Loaded& loaded : std::as_const(accounts)) {
        if (m_asset.id >= 0
            && Fmt::currencyFromCode(loaded.account.currency) == Fmt::currencyFromCode(m_currency)) {
            m_portfolioAssets += loaded.assets;
        }
    }
    compute();
}

void AssetDetailController::compute()
{
    m_kpis.clear();
    m_timestamps.clear();
    m_values.clear();
    m_invested.clear();
    m_unitPrices.clear();
    m_averageCosts.clear();
    m_comparedPoints.clear();
    m_comparedText.clear();
    m_priceMin = 0;
    m_priceMax = 1;
    m_trades.clear();
    m_weights.clear();
    m_weightNote.clear();
    m_pricePerformance.clear();
    m_operations.clear();
    m_prices.clear();
    m_summary.clear();
    m_lastPriceText.clear();
    m_stalePrice = false;
    m_valueMax = 1;
    m_minTimeMs = 0;
    m_maxTimeMs = 0;
    if (m_asset.id < 0) {
        emit changed();
        return;
    }

    const QDate today = QDate::currentDate();
    const InvestmentCalc::Position now = InvestmentCalc::positionAt(m_asset, today);
    const QVector<Data::AssetOperation> sorted = InvestmentCalc::sorted(m_asset.operations);
    QDate firstBuy;
    for (const Data::AssetOperation& op : sorted) {
        if (op.kind == Data::AssetOperationKind::Buy) {
            firstBuy = op.date;
            break;
        }
    }
    const double units = InvestmentCalc::fromUnits(now.units);
    const QString unitPrice = Fmt::money(now.unitPrice, Fmt::currencyFromCode(m_currency));

    if (now.priceDate.isValid()) {
        m_lastPriceText = tr("%1 on %2").arg(unitPrice, Fmt::dateOrDash(now.priceDate));
        m_stalePrice = now.priceDate.daysTo(today) > kStaleDays;
    }

    // ── KPIs ──────────────────────────────────────────────────────────────────
    const QVector<InvestmentCalc::CashFlow> flows = InvestmentCalc::cashFlows({m_asset});
    const double annual = InvestmentCalc::annualizedReturnPercent(flows, today, now.valueCents);
    // The period, from the evening `eve`; the whole history when the first buy
    // comes after it.
    const QDate comparedToday = Periods::before(m_months, today);
    const bool compared = comparedToday.isValid() && firstBuy.isValid() && firstBuy < comparedToday;
    m_comparedText = compared ? PeriodText::before(m_months, today) : QString();
    const QDate beforeEve = compared ? Periods::eve(m_months, comparedToday) : QDate();
    const InvestmentCalc::Position beforeEnd = compared ? InvestmentCalc::positionAt(m_asset, comparedToday) : InvestmentCalc::Position();
    const InvestmentCalc::Position beforeStart = compared ? InvestmentCalc::positionAt(m_asset, beforeEve) : InvestmentCalc::Position();
    const QDate periodEve = Periods::eve(m_months, today);
    const bool whole = !periodEve.isValid() || (firstBuy.isValid() && periodEve < firstBuy);
    const QDate eve = whole && firstBuy.isValid() ? firstBuy.addDays(-1) : whole ? today : periodEve;
    const InvestmentCalc::Position then = InvestmentCalc::positionAt(m_asset, eve);
    const auto gainOf = [](const InvestmentCalc::Position& at) { return at.valueCents - at.investedCents; };
    const qint64 periodGain = gainOf(now) - gainOf(then);
    const qint64 periodRealized = now.realizedCents - then.realizedCents;
    const double periodPct = InvestmentCalc::performancePercent({m_asset}, eve, today);
    const QString period = PeriodText::during(m_months);
    const auto sub = [&](const QString& total) {
        return whole ? PeriodText::since(firstBuy) : PeriodText::withTotal(period, total);
    };
    const QString annualText = std::isfinite(annual)
        ? tr("%1 a year since %2").arg(percentText(annual), Fmt::dateOrDash(firstBuy))
        : tr("a year: after %1 days of data").arg(InvestmentCalc::kMinAnnualizedDays);
    int sells = 0;
    int buys = 0;
    qint64 boughtCents = 0;
    qint64 soldCents = 0;
    for (const Data::AssetOperation& op : sorted) {
        const qint64 gross = Money::toCents(op.quantity * op.unitPrice);
        if (op.kind == Data::AssetOperationKind::Buy) {
            ++buys;
            boughtCents += gross + Money::toCents(op.fees);
        } else if (op.kind == Data::AssetOperationKind::Sell) {
            ++sells;
            soldCents += gross - Money::toCents(op.fees);
        }
    }
    m_kpis = {
        explained(kpi(tr("Value of the line"), money(now.valueCents),
            now.priceDate.isValid()
                ? tr("%1 units × %2 · price of %3")
                      .arg(number(units, InvestmentCalc::kQuantityDecimals), unitPrice, Fmt::dateOrDash(now.priceDate))
                : tr("no price yet"),
            0),
                  tr("What the units that you hold are worth."),
                  tr("units held × last known price.")),
        explained(kpi(tr("Gain"), money(periodGain, true),
            PeriodText::withFigure(sub(money(gainOf(now), true)), m_comparedText,
                                   compared ? money(gainOf(beforeEnd) - gainOf(beforeStart), true) : QString()),
            toneOf(static_cast<double>(periodGain))),
                  tr("What the line gained or lost during the period of the chart, with the units already sold. Below it, the same since the first buy."),
                  tr("change of the value over the period − the buys with their fees + the sells after their fees.")),
        explained(kpi(tr("Performance"), percentText(periodPct),
            PeriodText::withFigure(whole ? annualText : tr("%1 · %2").arg(period, annualText), m_comparedText,
                                   compared ? percentText(InvestmentCalc::performancePercent({m_asset}, beforeEve, comparedToday))
                                            : QString()),
            toneOf(periodPct)),
                  tr("How the line did over the period, whatever the money that you added or took out. Below it, the rate of a savings account that would have given the same result since the first buy, with the same payments on the same dates."),
                  tr("for each month of the period: gain ÷ (value at the start + new money, when it is above 0), then the months chained one after the other. A year: the yearly rate that takes each buy and each sell, from its date, to the value of today.")),
        explained(kpi(tr("Cost of a unit"),
            now.units > 0 ? Fmt::money(now.averageCost(), Fmt::currencyFromCode(m_currency)) : QStringLiteral("—"),
            now.units > 0 ? tr("%1 in all · unrealized gain: %2 (%3)")
                                .arg(money(now.costCents), money(now.unrealizedCents(), true),
                                     percentText(ratioPercent(now.unrealizedCents(), now.costCents)))
                          : tr("no unit held"), 0),
                  tr("What a unit cost you on average. You gain when the price is above it. The unrealized gain is what you would gain or lose if you sold the line at the last known price, before fees and taxes."),
                  tr("cost of the units held, with the buying fees ÷ units held. A sell does not change it. Unrealized gain: value − this cost.")),
        explained(kpi(tr("Realized gain"), money(periodRealized, true),
            whole ? tr("sells: %1").arg(sells) : sub(money(now.realizedCents, true)),
            toneOf(static_cast<double>(periodRealized))),
                  tr("What the sells of the period made you gain or lose."),
                  tr("for each sell: amount received after the fees − average cost of the units sold.")),
    };

    // ── Chart: one point a week, the buys and the sells ─────────────────────
    // From the eve: the last point less the first one is the change of the period.
    QDate start = m_months == Periods::kAll ? firstBuy : periodEve;
    if (!start.isValid() || (firstBuy.isValid() && start < firstBuy)) {
        start = firstBuy.isValid() ? firstBuy : today;
    }
    double highest = 0;
    double lowestPrice = std::numeric_limits<double>::max();
    double highestPrice = 0;
    auto addPoint = [&](const QDate& date) {
        const InvestmentCalc::Position at = InvestmentCalc::positionAt(m_asset, date);
        const double value = Money::fromCents(at.valueCents);
        const double invested = Money::fromCents(at.investedCents);
        m_timestamps.append(msOf(date));
        m_values.append(value);
        m_invested.append(invested);
        highest = std::max({highest, value, invested});
        const double price = at.priceDate.isValid() ? at.unitPrice : 0.0;
        const double cost = at.units > 0 ? at.averageCost() : 0.0;
        m_unitPrices.append(price);
        m_averageCosts.append(cost);
        for (const double p : {price, cost}) {
            if (p > 0) {
                lowestPrice = std::min(lowestPrice, p);
                highestPrice = std::max(highestPrice, p);
            }
        }
    };
    // One point a week, and a point on the day of each buy or sell and on the
    // day before: the line steps on the day of the trade, under its marker.
    // Before, the line went from one week to the next, and the marker of a
    // trade in the middle of a week was above it.
    QVector<QDate> days;
    for (QDate day = start; day < today; day = day.addDays(kWeekDays)) {
        days.append(day);
    }
    for (const Data::AssetOperation& op : sorted) {
        if (op.kind != Data::AssetOperationKind::Price && op.date > start && op.date < today) {
            days.append(op.date.addDays(-1));
            days.append(op.date);
        }
    }
    days.append(today);
    std::sort(days.begin(), days.end());
    days.erase(std::unique(days.begin(), days.end()), days.end());
    for (const QDate& day : std::as_const(days)) {
        addPoint(day);
    }
    if (compared) {
        for (const QDate& day : std::as_const(days)) {
            const QDate earlier = Periods::before(m_months, day);
            if (!m_compare || earlier < firstBuy) {
                continue;
            }
            const InvestmentCalc::Position at = InvestmentCalc::positionAt(m_asset, earlier);
            const double value = Money::fromCents(at.valueCents);
            const double price = at.priceDate.isValid() ? at.unitPrice : 0.0;
            m_comparedPoints.append(QVariantMap{{"t", msOf(day)}, {"realT", msOf(earlier)}, {"value", value}, {"price", price}});
            highest = std::max(highest, value);
            if (price > 0) {
                lowestPrice = std::min(lowestPrice, price);
                highestPrice = std::max(highestPrice, price);
            }
        }
    }
    m_minTimeMs = msOf(start);
    m_maxTimeMs = std::max(msOf(today), m_minTimeMs + msOf(QDate(1970, 1, 2)) - msOf(QDate(1970, 1, 1)));
    m_valueMax = highest > 0 ? highest * kValueAxisHeadroom : 1.0;
    for (const Data::AssetOperation& op : sorted) {
        if (op.kind != Data::AssetOperationKind::Price && op.date >= start && op.unitPrice > 0) {
            lowestPrice = std::min(lowestPrice, op.unitPrice);
            highestPrice = std::max(highestPrice, op.unitPrice);
        }
    }
    if (highestPrice > 0) {
        // A margin of a tenth of the range (or 5 % of the price when it does not move).
        const double margin = highestPrice > lowestPrice ? (highestPrice - lowestPrice) * kPriceMargin
                                                         : highestPrice * kFlatPriceMargin;
        m_priceMin = std::max(0.0, lowestPrice - margin);
        m_priceMax = highestPrice + margin;
    }
    for (const Data::AssetOperation& op : sorted) {
        if (op.kind == Data::AssetOperationKind::Price || op.date < start) {
            continue;
        }
        m_trades.append(QVariantMap{
            {"t", msOf(op.date)},
            {"value", Money::fromCents(InvestmentCalc::positionAt(m_asset, op.date).valueCents)},
            {"sell", op.kind == Data::AssetOperationKind::Sell},
            {"price", op.unitPrice},
            {"unitsText", number(op.quantity, InvestmentCalc::kQuantityDecimals)},
        });
    }

    // ── Weights ─────────────────────────────────────────────────────────────
    auto addWeight = [&](const QString& label, qint64 whole) {
        if (whole <= 0) {
            return;
        }
        const double share = static_cast<double>(now.valueCents) / static_cast<double>(whole);
        m_weights.append(QVariantMap{{"label", label}, {"share", share}, {"shareText", percentText(share * kPercent, false)}});
    };
    addWeight(tr("of %1").arg(m_accountName), InvestmentCalc::valueCentsAt(m_accountAssets, today));
    if (!m_asset.category.isEmpty()) {
        QVector<Data::InvestmentAsset> sameCategory;
        for (const Data::InvestmentAsset& asset : std::as_const(m_portfolioAssets)) {
            if (asset.category == m_asset.category) {
                sameCategory.append(asset);
            }
        }
        addWeight(tr("of the %1 lines").arg(m_asset.category), InvestmentCalc::valueCentsAt(sameCategory, today));
    }
    const qint64 portfolio = InvestmentCalc::valueCentsAt(m_portfolioAssets, today);
    addWeight(tr("of the portfolio"), portfolio);
    if (portfolio > 0 && now.valueCents > 0) {
        bool biggest = true;
        for (const Data::InvestmentAsset& asset : std::as_const(m_portfolioAssets)) {
            if (asset.id != m_asset.id && InvestmentCalc::positionAt(asset, today).valueCents > now.valueCents) {
                biggest = false;
                break;
            }
        }
        if (biggest && m_portfolioAssets.size() > 1) {
            m_weightNote = tr("Your biggest line: %1 of the portfolio.")
                               .arg(percentText(ratioPercent(now.valueCents, portfolio), false));
        }
    }

    // ── Change of the price ─────────────────────────────────────────────────
    auto addChange = [&](const QString& label, const QDate& from) {
        const InvestmentCalc::Position then = InvestmentCalc::positionAt(m_asset, from);
        // No price within a month before `from`: the line did not exist yet.
        if (!then.priceDate.isValid() || then.priceDate.daysTo(from) > kMonthDays || then.unitPrice <= 0
            || now.unitPrice <= 0) {
            m_pricePerformance.append(QVariantMap{{"label", label}, {"text", QStringLiteral("—")}, {"tone", 0}});
            return;
        }
        const double pct = (now.unitPrice / then.unitPrice - 1.0) * kPercent;
        m_pricePerformance.append(QVariantMap{{"label", label}, {"text", percentText(pct)}, {"tone", toneOf(pct)}});
    };
    addChange(tr("1 month"), today.addMonths(-1));
    addChange(tr("3 months"), today.addMonths(-3));
    addChange(tr("Since January"), QDate(today.year(), 1, 1).addDays(-1));
    addChange(tr("1 year"), today.addYears(-1));
    addChange(tr("2 years"), today.addYears(-2));
    if (firstBuy.isValid()) {
        addChange(tr("Since the first buy"), firstBuy);
    }

    // ── Operations, newest first ────────────────────────────────────────────
    const Fmt::Currency currency = Fmt::currencyFromCode(m_currency);
    for (auto it = sorted.crbegin(); it != sorted.crend(); ++it) {
        const Data::AssetOperation& op = *it;
        if (op.kind == Data::AssetOperationKind::Price) {
            continue;
        }
        const bool sell = op.kind == Data::AssetOperationKind::Sell;
        const double gross = Money::roundToCents(op.quantity * op.unitPrice);
        m_operations.append(QVariantMap{
            {"id", op.id},
            {"kind", sell ? QStringLiteral("sell") : QStringLiteral("buy")},
            {"kindText", sell ? tr("Sell") : tr("Buy")},
            {"dateIso", op.date.toString(Qt::ISODate)},
            {"dateText", Fmt::dateOrDash(op.date)},
            {"unitsText", number(op.quantity, InvestmentCalc::kQuantityDecimals)},
            {"priceText", Fmt::money(op.unitPrice, currency)},
            {"amountText", Fmt::money(sell ? gross - op.fees : gross + op.fees, currency)},
            {"unitsField", number(op.quantity, InvestmentCalc::kQuantityDecimals)},
            {"priceField", number(op.unitPrice, InvestmentCalc::kPriceDecimals)},
            {"feesField", op.fees > 0 ? number(op.fees, kMoneyDecimals) : QString()},
        });
    }

    // ── Prices: online and typed, newest first ──────────────────────────────
    struct PriceRow {
        QDate date;
        double price;
        bool online;
    };
    QVector<PriceRow> rows;
    for (const Data::DatedPrice& price : m_asset.onlinePrices) {
        rows.append({price.date, price.price, true});
    }
    for (const Data::AssetOperation& op : sorted) {
        if (op.kind == Data::AssetOperationKind::Price) {
            rows.append({op.date, op.unitPrice, false});
        }
    }
    std::sort(rows.begin(), rows.end(), [](const PriceRow& a, const PriceRow& b) {
        return a.date != b.date ? a.date > b.date : a.online && !b.online;
    });
    for (qsizetype i = 0; i < rows.size() && i < kMaxPriceRows; ++i) {
        const PriceRow& row = rows.at(i);
        const double held = InvestmentCalc::fromUnits(InvestmentCalc::positionAt(m_asset, row.date).units);
        m_prices.append(QVariantMap{
            {"dateText", Fmt::dateOrDash(row.date)},
            {"online", row.online},
            {"priceText", Fmt::money(row.price, currency)},
            {"valueText", Fmt::money(Money::roundToCents(held * row.price), currency)},
        });
    }

    // ── Summary ─────────────────────────────────────────────────────────────
    const qint64 totalGain = now.valueCents - now.investedCents;
    m_summary = {
        QVariantMap{{"label", tr("Units held")}, {"value", number(units, InvestmentCalc::kQuantityDecimals)}, {"tone", 0}},
        QVariantMap{{"label", tr("Buys")}, {"value", QStringLiteral("%1 · %2").arg(buys).arg(money(boughtCents))}, {"tone", 0}},
        QVariantMap{{"label", tr("Sells")}, {"value", QStringLiteral("%1 · %2").arg(sells).arg(money(soldCents))}, {"tone", 0}},
        explained(QVariantMap{{"label", tr("Net money invested")}, {"value", money(now.investedCents)}, {"tone", 0}},
                  tr("The money that you put in this line and did not take back."),
                  tr("buys with their fees − what the sells gave after their fees.")),
        explained(QVariantMap{{"label", tr("Total gain")}, {"value", money(totalGain, true)}, {"tone", toneOf(static_cast<double>(totalGain))}},
                  tr("What the line made you gain or lose since the first buy: the unrealized gain and the realized gain together."),
                  tr("value − net money invested.")),
    };
    emit changed();
}
