#include "InvestmentOverviewController.h"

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
#include <QtMinMax>

#include <algorithm>
#include <cmath>

using KpiHelp::explained;

namespace {

constexpr double kPercent = 100.0;
constexpr double kValueAxisHeadroom = 1.08; // 8 % above the highest value
constexpr double kGainAxisMargin = 0.1; // of the range of the gain, above and below it
constexpr int kHeatMonths = 12;

int toneOf(double value)
{
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString percentText(double pct)
{
    if (!std::isfinite(pct)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(pct > 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', 1));
}

double ratioPercent(qint64 part, qint64 whole)
{
    return whole != 0 ? static_cast<double>(part) / static_cast<double>(whole) * kPercent : 0.0;
}

QDate monthEnd(const QDate& month, const QDate& today)
{
    const QDate end = month.addMonths(1).addDays(-1);
    return end > today ? today : end;
}

// Up to 8 decimals, without the zeros at the end.
QString quantityText(double quantity)
{
    QLocale locale;
    return locale.toString(quantity, 'f', QLocale::FloatingPointShortest);
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

// The performance of each month from `first` to the month of `today`, oldest
// first, and the performance of the whole span (the months chained).
QVariantList monthlyPerformance(const QVector<Data::InvestmentAsset>& assets, const QDate& first, const QDate& today,
                                double& chained)
{
    QVariantList values;
    chained = 1.0;
    InvestmentCalc::Totals start = InvestmentCalc::totalsAt(assets, first.addDays(-1));
    const QDate thisMonth(today.year(), today.month(), 1);
    for (QDate month = first; month <= thisMonth; month = month.addMonths(1)) {
        const InvestmentCalc::Totals end = InvestmentCalc::totalsAt(assets, monthEnd(month, today));
        const double pct = InvestmentCalc::performancePercent(start.valueCents, end.valueCents,
                                                              end.investedCents - start.investedCents);
        values.append(pct);
        chained *= 1.0 + (pct / kPercent);
        start = end;
    }
    chained = (chained - 1.0) * kPercent;
    return values;
}

} // namespace

InvestmentOverviewController::InvestmentOverviewController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QString InvestmentOverviewController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(m_currency), plus);
}

bool InvestmentOverviewController::hasAssets() const
{
    if (m_accountId >= 0) {
        const QVector<const Account*> accounts = scope();
        return std::any_of(accounts.cbegin(), accounts.cend(), [](const Account* a) { return !a->assets.isEmpty(); });
    }
    return !m_holdings.isEmpty() || !m_contributions.isEmpty()
        || std::any_of(m_accounts.cbegin(), m_accounts.cend(), [](const Account& a) { return !a.assets.isEmpty(); });
}

void InvestmentOverviewController::setAccountIndex(int index)
{
    if (index == m_accountIndex || index < 0 || index >= m_accountNames.size()) {
        return;
    }
    m_accountIndex = index;
    compute();
}

void InvestmentOverviewController::setAccountId(int accountId)
{
    if (accountId == m_accountId) {
        return;
    }
    m_accountId = accountId;
    compute();
}

void InvestmentOverviewController::setMonths(int months)
{
    months = Periods::bounded(months, kAllMonthsCap);
    if (months == m_months && m_days == 0) {
        return;
    }
    m_months = months;
    m_days = 0;
    compute();
}

void InvestmentOverviewController::setDays(int days)
{
    days = std::clamp(days, 0, kMaxDays);
    if (days == m_days) {
        return;
    }
    m_days = days;
    compute();
}

void InvestmentOverviewController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        compute();
    }
}

void InvestmentOverviewController::reload()
{
    const QString selected = m_accountIndex >= 0 && m_accountIndex < m_accountNames.size()
        ? m_accountNames.at(m_accountIndex) : QString();
    m_accounts.clear();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (Data::isInvestment(account)) {
            m_accounts.append(Account{account.id, account.name, account.currency,
                                      Database::instance().loadInvestmentAssets(account.id)});
        }
    }
    // "All accounts": the sums mean something only in one currency.
    m_hasAll = m_accounts.size() >= 2
        && std::all_of(m_accounts.cbegin(), m_accounts.cend(), [this](const Account& a) {
               return Fmt::currencyFromCode(a.currency) == Fmt::currencyFromCode(m_accounts.first().currency);
           });
    m_accountNames.clear();
    if (m_hasAll) {
        m_accountNames.append(tr("All accounts"));
    }
    for (const Account& account : std::as_const(m_accounts)) {
        m_accountNames.append(account.name);
    }
    m_accountIndex = std::max(0, static_cast<int>(m_accountNames.indexOf(selected)));
    compute();
}

QVector<const InvestmentOverviewController::Account*> InvestmentOverviewController::scope() const
{
    QVector<const Account*> list;
    if (m_accountId >= 0) {
        for (const Account& account : m_accounts) {
            if (account.id == m_accountId) {
                list.append(&account);
            }
        }
        return list;
    }
    if (m_accountNames.isEmpty()) {
        return list;
    }
    if (m_hasAll && m_accountIndex == 0) {
        for (const Account& account : m_accounts) {
            list.append(&account);
        }
    } else {
        const int i = m_accountIndex - (m_hasAll ? 1 : 0);
        if (i >= 0 && i < m_accounts.size()) {
            list.append(&m_accounts.at(i));
        }
    }
    return list;
}

void InvestmentOverviewController::compute()
{
    const QDate today = QDate::currentDate();
    const QDate thisMonth(today.year(), today.month(), 1);
    const QLocale locale;
    const QVector<const Account*> accounts = scope();
    QVector<Data::InvestmentAsset> assets;
    for (const Account* account : accounts) {
        assets += account->assets;
    }
    m_currency = accounts.isEmpty() ? QString() : accounts.first()->currency;
    m_currencySymbol = Fmt::currencySymbol(Fmt::currencyFromCode(m_currency));

    const QDate firstData = InvestmentCalc::firstDate(assets);
    // The evening that the period starts from: the figures and the chart count
    // what comes after it. All: the evening before the first operation.
    const auto eveOf = [this](const QDate& day) { return m_days > 0 ? day.addDays(-m_days) : Periods::eve(m_months, day); };
    QDate eve = eveOf(today);
    const bool whole = !eve.isValid() || (firstData.isValid() && eve < firstData);
    if (whole) {
        eve = firstData.isValid() ? firstData.addDays(-1) : thisMonth.addMonths(-kDefaultMonths);
        eve = std::max(eve, thisMonth.addMonths(-kAllMonthsCap));
    }
    // The day of the period before that a day is compared with.
    const auto dayBefore = [this](const QDate& day) {
        return m_days > 0 ? day.addDays(-m_days) : Periods::before(m_months, day);
    };
    const QDate comparedToday = dayBefore(today);
    const bool compared = comparedToday.isValid() && firstData.isValid() && firstData < comparedToday;
    m_comparedText = !compared ? QString() : m_days > 0 ? PeriodText::daysBefore(m_days) : PeriodText::before(m_months, today);

    // ── KPIs ─────────────────────────────────────────────────────────────────
    const InvestmentCalc::Totals now = InvestmentCalc::totalsAt(assets, today);
    const InvestmentCalc::Totals before = InvestmentCalc::totalsAt(assets, eve);
    const qint64 periodGain = now.gainCents() - before.gainCents();
    const qint64 periodInvested = now.investedCents - before.investedCents;
    const double periodPct = InvestmentCalc::performancePercent(assets, eve, today);
    QString comparedInvested;
    QString comparedGain;
    QString comparedPct;
    if (compared) {
        const QDate comparedEve = eveOf(comparedToday);
        const InvestmentCalc::Totals end = InvestmentCalc::totalsAt(assets, comparedToday);
        const InvestmentCalc::Totals start = InvestmentCalc::totalsAt(assets, comparedEve);
        comparedInvested = money(end.investedCents - start.investedCents, true);
        comparedGain = money(end.gainCents() - start.gainCents(), true);
        comparedPct = percentText(InvestmentCalc::performancePercent(assets, comparedEve, comparedToday));
    }
    const QString period = m_days > 0 ? PeriodText::duringDays(m_days) : PeriodText::during(m_months);
    const auto sub = [&](const QString& total) {
        return whole ? PeriodText::since(firstData) : PeriodText::withTotal(period, total);
    };
    const double yearly = InvestmentCalc::annualizedReturnPercent(InvestmentCalc::cashFlows(assets), today, now.valueCents);
    const QString yearlyText = std::isfinite(yearly)
        ? tr("%1 a year since %2").arg(percentText(yearly), Fmt::dateOrDash(firstData))
        : tr("a year: after %1 days of data").arg(InvestmentCalc::kMinAnnualizedDays);
    int held = 0;
    for (const Data::InvestmentAsset& asset : std::as_const(assets)) {
        held += InvestmentCalc::positionAt(asset, today).units > 0 ? 1 : 0;
    }
    m_kpis = {
        explained(kpi(tr("Portfolio value"), money(now.valueCents), tr("accounts: %1 · lines held: %2").arg(accounts.size()).arg(held), 0),
                  tr("What the lines of the accounts shown are worth today."),
                  tr("units held × last known price, for each line.")),
        explained(kpi(tr("Money invested"), money(periodInvested, !whole),
            PeriodText::withFigure(sub(money(now.investedCents)), m_comparedText, comparedInvested), 0),
                  tr("The money that you put in during the period chosen above, less the money that you took back. Below it, the same since the first buy."),
                  tr("buys with their fees − what the sells gave after their fees.")),
        explained(kpi(tr("Gain"), money(periodGain, true),
            PeriodText::withFigure(sub(money(now.gainCents(), true)), m_comparedText, comparedGain),
            toneOf(static_cast<double>(periodGain))),
                  tr("What you gained or lost during the period, with the units already sold. Below it, the same since the first buy."),
                  tr("change of the portfolio value over the period − money invested during the period.")),
        explained(kpi(tr("Performance"), percentText(periodPct),
            PeriodText::withFigure(whole ? yearlyText : tr("%1 · %2").arg(period, yearlyText), m_comparedText, comparedPct),
            toneOf(periodPct)),
                  tr("How your investments did over the period, whatever the money that you added or took out. Below it, the rate of a savings account that would have given the same result since the first buy, with the same payments on the same dates."),
                  tr("for each month of the period: gain ÷ (value at the start + new money, when it is above 0), then the months chained one after the other. A year: the yearly rate that takes each buy and each sell, from its date, to the value of today.")),
    };

    // ── Freshness of the prices ──────────────────────────────────────────────
    QDate newest;
    m_stalePrices = 0;
    for (const Data::InvestmentAsset& asset : std::as_const(assets)) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
        if (position.units <= 0) {
            continue;
        }
        if (position.priceDate.isValid() && (!newest.isValid() || position.priceDate > newest)) {
            newest = position.priceDate;
        }
        if (!position.priceDate.isValid() || position.priceDate.daysTo(today) > kStalePriceDays) {
            ++m_stalePrices;
        }
    }
    m_priceDateText = Fmt::dateOrDash(newest);

    // ── Chart: one layer an account ──────────────────────────────────────────
    m_timestamps.clear();
    m_investedValues.clear();
    m_gainValues.clear();
    m_layers.clear();
    QVector<QVariantList> uppers(accounts.size());
    m_valueMax = 0;
    m_valueMin = 0;
    double lowest = -1;
    // From the eve: the last point less the first one is the change of the
    // period. All: from the first operation. An axis needs a width.
    const QDate start = std::min(whole && firstData.isValid() ? std::max(firstData, eve) : eve, today.addDays(-1));
    m_shortPeriod = start.daysTo(today) <= kShortSpan;
    m_comparedPoints.clear();
    // One point a day; a long period takes one point every `step` days.
    const qint64 span = std::max<qint64>(1, start.daysTo(today));
    const int step = static_cast<int>((span + kMaxPoints - 1) / kMaxPoints);
    for (QDate end = start; end <= today; end = (end < today && end.addDays(step) > today) ? today : end.addDays(step)) {
        m_timestamps.append(static_cast<double>(end.startOfDay().toMSecsSinceEpoch()));
        double sum = 0;
        qint64 invested = 0;
        qint64 gain = 0;
        for (int k = 0; k < accounts.size(); ++k) {
            const InvestmentCalc::Totals at = InvestmentCalc::totalsAt(accounts.at(k)->assets, end);
            sum += Money::fromCents(at.valueCents);
            invested += at.investedCents;
            gain += at.gainCents();
            uppers[k].append(sum);
        }
        m_investedValues.append(Money::fromCents(invested));
        m_gainValues.append(Money::fromCents(gain));
        m_valueMax = qMax(m_valueMax, qMax(sum, Money::fromCents(invested)));
        const double low = std::min(uppers.isEmpty() ? sum : uppers.first().last().toDouble(), Money::fromCents(invested));
        lowest = lowest < 0 ? low : std::min(lowest, low);
        const QDate earlier = compared && m_compare ? dayBefore(end) : QDate();
        if (earlier.isValid() && earlier >= firstData) {
            const InvestmentCalc::Totals at = InvestmentCalc::totalsAt(assets, earlier);
            const double value = Money::fromCents(at.valueCents);
            m_comparedPoints.append(QVariantMap{
                {"t", m_timestamps.last()},
                {"realT", static_cast<double>(earlier.startOfDay().toMSecsSinceEpoch())},
                {"value", value},
                {"gain", Money::fromCents(at.gainCents())},
            });
            m_valueMax = qMax(m_valueMax, value);
            lowest = std::min(lowest, value);
        }
    }
    // kMaxLayers layers at most: the last one holds the other accounts.
    for (int k = 0; k < accounts.size(); ++k) {
        const bool other = accounts.size() > kMaxLayers && k == kMaxLayers - 1;
        if (k < kMaxLayers - 1 || accounts.size() <= kMaxLayers || other) {
            m_layers.append(QVariantMap{{"name", other ? tr("Other accounts") : accounts.at(k)->name},
                                        {"upper", other ? uppers.last() : uppers.at(k)}});
        }
    }
    if (m_shortPeriod && lowest > 0 && m_valueMax > lowest) {
        // A short period: the axis from a little under the lowest value.
        const double margin = (m_valueMax - lowest) * 0.5 + m_valueMax * 0.005;
        m_valueMin = std::max(0.0, lowest - margin);
        m_valueMax += margin;
    } else {
        m_valueMax = m_valueMax > 0 ? m_valueMax * kValueAxisHeadroom : 1.0;
    }
    // The axis of the gain: a long period always shows the 0.
    m_gainMin = m_gainValues.isEmpty() || !m_shortPeriod ? 0 : m_gainValues.first().toDouble();
    m_gainMax = m_gainMin;
    for (const QVariant& value : std::as_const(m_gainValues)) {
        m_gainMin = qMin(m_gainMin, value.toDouble());
        m_gainMax = qMax(m_gainMax, value.toDouble());
    }
    for (const QVariant& point : std::as_const(m_comparedPoints)) {
        const double gain = point.toMap().value(QStringLiteral("gain")).toDouble();
        m_gainMin = qMin(m_gainMin, gain);
        m_gainMax = qMax(m_gainMax, gain);
    }
    const double gainMargin = qMax(1.0, (m_gainMax - m_gainMin) * kGainAxisMargin);
    // No empty band under the 0 when there is no loss, or above it when there is no gain.
    m_gainMin -= m_gainMin == 0 ? 0 : gainMargin;
    m_gainMax += m_gainMax == 0 && m_gainMin < 0 ? 0 : gainMargin;
    m_minTimeMs = m_timestamps.isEmpty() ? 0 : m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.isEmpty() ? 1 : m_timestamps.last().toDouble();

    // ── Contributions and holdings ───────────────────────────────────────────
    struct Line {
        QString name;
        QString account;
        QString category;
        qint64 value = 0;
        qint64 cost = 0;
        qint64 units = 0;
        double unitPrice = 0;
    };
    QVector<Line> lines;
    for (const Account* account : accounts) {
        for (const Data::InvestmentAsset& asset : account->assets) {
            const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
            if (position.units > 0) {
                lines.append(Line{asset.name, account->name, asset.category, position.valueCents, position.costCents,
                                  position.units, position.unitPrice});
            }
        }
    }
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.value - a.cost > b.value - b.cost; });
    m_holdings.clear();
    m_contributions.clear();
    m_contributionMax = 0;
    // What each line gained over the period, with its units sold: the sum is the
    // gain of the period. A line sold before the period is not in it.
    struct Part {
        QString name;
        qint64 gain = 0;
    };
    QVector<Part> parts;
    for (const Data::InvestmentAsset& asset : std::as_const(assets)) {
        const InvestmentCalc::Position end = InvestmentCalc::positionAt(asset, today);
        const InvestmentCalc::Position start = InvestmentCalc::positionAt(asset, eve);
        const qint64 gain = (end.valueCents - end.investedCents) - (start.valueCents - start.investedCents);
        if (end.units > 0 || gain != 0) {
            parts.append(Part{asset.name, gain});
        }
    }
    std::stable_sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.gain > b.gain; });
    for (const Part& part : std::as_const(parts)) {
        m_contributionMax = qMax(m_contributionMax, std::abs(Money::fromCents(part.gain)));
        m_contributions.append(QVariantMap{{"name", part.name}, {"gain", Money::fromCents(part.gain)},
                                           {"gainText", money(part.gain, true)}, {"tone", toneOf(static_cast<double>(part.gain))}});
    }
    for (const Line& line : std::as_const(lines)) {
        const qint64 gain = line.value - line.cost;
        m_holdings.append(QVariantMap{{"name", line.name}, {"account", line.account},
                                      {"category", line.category.isEmpty() ? tr("No category") : line.category},
                                      {"value", Money::fromCents(line.value)}, {"invested", Money::fromCents(line.cost)},
                                      {"valueText", money(line.value)},
                                      {"quantityText", quantityText(InvestmentCalc::fromUnits(line.units))},
                                      {"priceText", Fmt::money(line.unitPrice, Fmt::currencyFromCode(m_currency))},
                                      {"gainText", money(gain, true)},
                                      {"gainPercentText", percentText(InvestmentCalc::gainPercent(gain, line.cost))},
                                      {"tone", toneOf(static_cast<double>(gain))},
                                      {"shareText", QStringLiteral("%1 %").arg(locale.toString(ratioPercent(line.value, now.valueCents), 'f', 0))}});
    }
    m_realizedText = money(now.realizedCents - before.realizedCents, true);

    // ── Monthly performance (heat map) ───────────────────────────────────────
    const QDate heatFirst = thisMonth.addMonths(-(kHeatMonths - 1));
    m_monthLabels.clear();
    for (QDate month = heatFirst; month <= thisMonth; month = month.addMonths(1)) {
        m_monthLabels.append(locale.toString(month, QStringLiteral("MMM")));
    }
    m_monthlyRows.clear();
    const auto heatRow = [&](const QString& name, const QVector<Data::InvestmentAsset>& list) {
        double year = 0;
        const QVariantList values = monthlyPerformance(list, heatFirst, today, year);
        m_monthlyRows.append(QVariantMap{{"name", name}, {"values", values}, {"yearText", percentText(year)},
                                         {"tone", toneOf(year)}});
    };
    heatRow(accounts.size() > 1 ? tr("Portfolio") : (accounts.isEmpty() ? QString() : accounts.first()->name), assets);
    if (accounts.size() > 1) {
        for (const Account* account : accounts) {
            heatRow(account->name, account->assets);
        }
    }

    // ── Accounts ─────────────────────────────────────────────────────────────
    m_accountRows.clear();
    for (const Account* account : accounts) {
        const InvestmentCalc::Totals at = InvestmentCalc::totalsAt(account->assets, today);
        QDate priceDate;
        for (const Data::InvestmentAsset& asset : account->assets) {
            const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
            if (position.units > 0 && position.priceDate.isValid() && (!priceDate.isValid() || position.priceDate > priceDate)) {
                priceDate = position.priceDate;
            }
        }
        m_accountRows.append(QVariantMap{
            {"name", account->name},
            {"valueText", money(at.valueCents)},
            {"investedText", money(at.investedCents)},
            {"gainText", QStringLiteral("%1 · %2").arg(money(at.gainCents(), true),
                                                         percentText(InvestmentCalc::gainPercent(at.gainCents(), at.investedCents)))},
            {"tone", toneOf(static_cast<double>(at.gainCents()))},
            {"shareText", QStringLiteral("%1 %").arg(locale.toString(ratioPercent(at.valueCents, now.valueCents), 'f', 0))},
            {"priceDateText", Fmt::dateOrDash(priceDate)},
        });
    }
    computeTrades(assets);
    emit changed();
}

void InvestmentOverviewController::computeTrades(const QVector<Data::InvestmentAsset>& assets)
{
    struct Trade {
        QString name;
        Data::AssetOperation operation;
    };
    QVector<Trade> list;
    for (const Data::InvestmentAsset& asset : assets) {
        for (const Data::AssetOperation& operation : asset.operations) {
            if (operation.kind != Data::AssetOperationKind::Price) {
                list.append(Trade{asset.name, operation});
            }
        }
    }
    std::sort(list.begin(), list.end(), [](const Trade& a, const Trade& b) {
        return a.operation.date != b.operation.date ? a.operation.date > b.operation.date : a.operation.id > b.operation.id;
    });
    if (list.size() > kMaxTrades) {
        list.resize(kMaxTrades);
    }
    m_trades.clear();
    for (const Trade& trade : std::as_const(list)) {
        const Data::AssetOperation& operation = trade.operation;
        const bool buy = operation.kind == Data::AssetOperationKind::Buy;
        const qint64 gross = InvestmentCalc::amountCents(InvestmentCalc::toUnits(operation.quantity), operation.unitPrice);
        const qint64 fees = Money::toCents(operation.fees);
        m_trades.append(QVariantMap{
            {"dateText", Fmt::dateOrDash(operation.date)},
            {"kindText", buy ? tr("Buy") : tr("Sell")},
            {"name", trade.name},
            {"quantityText", quantityText(operation.quantity)},
            {"amountText", money(buy ? gross + fees : gross - fees)},
        });
    }
}
