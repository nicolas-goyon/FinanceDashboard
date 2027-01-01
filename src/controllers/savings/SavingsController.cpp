#include "SavingsController.h"

#include "calc/InvestmentCalc.h"
#include "calc/NetWorthCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "controllers/common/NetWorthScope.h"
#include "controllers/savings/SavingsText.h"
#include "db/Database.h"
#include "models/DefaultAccounts.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QString>
#include <QVariantMap>
#include <QtMinMax>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

using KpiHelp::explained;

namespace {
constexpr double kBalanceAxisHeadroom = 1.15; // 15% headroom above the max balance for the chart axis
constexpr double kPercent = 100.0;

// The colour of each account of the list (the one of its type, as on its tab),
// and its shade: 0 for the first account with this colour, 1 for the second…
QHash<int, std::pair<QString, int>> accountColors(const QVector<NetWorthScope::ScopeAccount>& accounts)
{
    QHash<int, std::pair<QString, int>> colors;
    QHash<QString, int> used;
    const QVector<Data::AccountType> types = Database::instance().loadAccountTypes();
    for (const NetWorthScope::ScopeAccount& account : accounts) {
        const QString color = Data::accountTypeColor(types, account.account.type);
        colors.insert(account.account.id, {color, used[color]++});
    }
    return colors;
}

// "14 050 €": the room left before a ceiling, with no cents (rounded down).
// Empty under one unit: the ceiling is reached.
QString roomText(qint64 cents, Fmt::Currency unit)
{
    const double whole = std::floor(Money::fromCents(cents));
    return whole >= 1 ? Fmt::money(whole, unit).remove(QStringLiteral(",00")) : QString();
}

int toneOf(qint64 cents)
{
    return cents > 0 ? 1 : (cents < 0 ? -1 : 0);
}

// The end of each month of the charts; today for this month.
QDate monthEnd(const QDate& firstMonth, int month, const QDate& today)
{
    return std::min(firstMonth.addMonths(month + 1).addDays(-1), today);
}
int monthsBetween(const QDate& first, const QDate& last)
{
    constexpr int kMonthsPerYear = 12;
    return ((last.year() - first.year()) * kMonthsPerYear) + last.month() - first.month();
}
const QString kKpiText = QStringLiteral("#cdd6f4");
const QString kGreen = QStringLiteral("#a6e3a1");
const QString kRed = QStringLiteral("#f38ba8");
} // namespace

SavingsController::SavingsController(QObject* parent)
    : QObject(parent)
{
    reload();
}

void SavingsController::setMonths(int months)
{
    months = std::max(Periods::bounded(months, kMaxMonths), Periods::kThisYear); // one point a month: no "this month"
    if (months != m_months) {
        m_months = months;
        reload();
    }
}

void SavingsController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        reload();
    }
}

QDate SavingsController::firstMonth(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today) const
{
    const QDate thisMonth(today.year(), today.month(), 1);
    if (m_months == Periods::kThisYear) {
        return {today.year() - 1, 12, 1}; // NOLINT(readability-magic-numbers) — the year starts from the end of December
    }
    if (m_months != Periods::kAll) {
        return thisMonth.addMonths(-m_months);
    }
    const QDate first = NetWorthCalc::firstDate(NetWorthScope::histories(accounts));
    return first.isValid() ? std::clamp(QDate(first.year(), first.month(), 1), thisMonth.addMonths(-kMaxMonths), thisMonth.addMonths(-1))
                           : thisMonth.addMonths(-1);
}

void SavingsController::reload()
{
    // Every savings account, in the order of the user; the figures and the
    // charts of the page take those of the net worth, the highest balance first.
    QVector<NetWorthScope::ScopeAccount> all;
    for (const NetWorthScope::ScopeAccount& account : NetWorthScope::load(true)) {
        if (account.group == NetWorthScope::Group::Savings) {
            all.append(account);
        }
    }
    const QDate today = QDate::currentDate();
    buildAccountRows(all, today);
    QVector<NetWorthScope::ScopeAccount> savings;
    std::copy_if(all.cbegin(), all.cend(), std::back_inserter(savings),
                 [](const NetWorthScope::ScopeAccount& account) { return account.account.inNetWorth; });
    std::stable_sort(savings.begin(), savings.end(), [&today](const auto& a, const auto& b) {
        return NetWorthCalc::valueCentsAt(a.history, today) > NetWorthCalc::valueCentsAt(b.history, today);
    });
    m_hasData = !savings.isEmpty();
    m_rateNote = NetWorthScope::note(savings);
    savings = NetWorthScope::counted(savings);
    const QHash<int, std::pair<QString, int>> colors = accountColors(all);

    // ── KPIs ──────────────────────────────────────────────────────────────────
    qint64 totalCents = 0;
    qint64 paidCents = 0;
    qint64 gain = 0;
    // The period. It can hold all the data: the figures are then those since the
    // first data, with the money that was already there.
    const QDate firstData = NetWorthCalc::firstDate(NetWorthScope::histories(savings));
    const QDate eve = Periods::eve(m_months, today);
    const bool whole = !eve.isValid() || (firstData.isValid() && eve < firstData);
    const QDate from = whole ? QDate() : eve.addDays(1);
    qint64 periodAdded = 0;
    qint64 opening = 0; // already there when the data of each account begins
    qint64 periodGain = 0;
    // The same dates of the period before.
    const QDate todayBefore = Periods::before(m_months, today);
    const bool hasBefore = !whole && firstData.isValid() && firstData < todayBefore;
    const QDate fromBefore = hasBefore ? Periods::eve(m_months, todayBefore).addDays(1) : QDate();
    qint64 totalBefore = 0;
    qint64 addedBefore = 0;
    qint64 gainBefore = 0;
    QVector<InvestmentCalc::CashFlow> flows;
    QVector<SavingsCalc::PaidIn> paidIn;
    for (const NetWorthScope::ScopeAccount& account : savings) {
        const NetWorthCalc::AccountHistory& history = account.history;
        const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(history);
        const auto converted = [&history](qint64 cents) { return NetWorthCalc::converted(history, cents); };
        totalCents += NetWorthCalc::valueCentsAt(history, today);
        paidCents += converted(paid.centsAt(today));
        gain += converted(SavingsCalc::gainCents(history, paid, QDate(), today));
        opening += converted(paid.centsAt(today) - paid.addedCents(QDate(), today));
        periodAdded += converted(whole ? paid.centsAt(today) : paid.addedCents(from, today));
        periodGain += converted(SavingsCalc::gainCents(history, paid, from, today));
        if (hasBefore) {
            totalBefore += NetWorthCalc::valueCentsAt(history, todayBefore);
            addedBefore += converted(paid.addedCents(fromBefore, todayBefore));
            gainBefore += converted(SavingsCalc::gainCents(history, paid, fromBefore, todayBefore));
        }
        for (const InvestmentCalc::CashFlow& flow : paid.flows(today)) {
            flows.append({flow.date, converted(flow.cents)});
        }
        paidIn.append(paid);
    }
    const double periodPct = SavingsCalc::returnPercent(totalCents, periodGain, periodAdded);
    const double annualPct = InvestmentCalc::annualizedReturnPercent(flows, today, totalCents);
    const QString gainColor = periodGain > 0 ? kGreen : (periodGain < 0 ? kRed : kKpiText);
    // The money that was already there is not a change.
    const qint64 change = periodAdded + periodGain - (whole ? opening : 0);
    const QString before = hasBefore ? PeriodText::before(m_months, today) : QString();
    const auto signedText = [](qint64 cents) { return Fmt::money(Money::fromCents(cents), cents != 0); };
    const QString period = whole ? PeriodText::since(firstData) : PeriodText::during(m_months);
    const auto sub = [&](const QString& total) { return whole ? period : PeriodText::withTotal(period, total); };
    const QString paidSub = whole
        ? PeriodText::sinceWithOpening(firstData, opening != 0 ? Fmt::money(Money::fromCents(opening)) : QString())
        : sub(Fmt::money(Money::fromCents(paidCents)));
    m_total = explained(
        QVariantMap{{"valueText", Fmt::money(Money::fromCents(totalCents))},
                    {"changeText", signedText(change)},
                    {"changeTone", toneOf(change)},
                    {"comparedText", PeriodText::figure(before, signedText(addedBefore + gainBefore))},
                    {"sub", tr("%1, of which %2 of gains").arg(period, signedText(periodGain))}},
        tr("What the savings accounts of your net worth hold today, with what they earned."),
        tr("the sum of the balances. A balance is the last valuation of the account, plus the operations after it."));
    const QString annual = std::isfinite(annualPct)
        ? tr("%1 a year since %2").arg(SavingsText::percent(annualPct), Fmt::dateOrDash(firstData))
        : tr("a year: after %1 days of data").arg(InvestmentCalc::kMinAnnualizedDays);
    m_kpis = {
        explained(QVariantMap{{"label", tr("Money Paid In")},
                    {"value", Fmt::money(Money::fromCents(periodAdded), !whole && periodAdded != 0)},
                    {"sub", PeriodText::withFigure(paidSub, before, signedText(addedBefore))},
                    {"color", kKpiText}},
                  tr("The money that you put in your savings during the period chosen above, and below it the money that is still there since the first data."),
                  tr("deposits − withdrawals, without the interest. The money already on an account when its data begins counts only in the figure since the first data.")),
        explained(QVariantMap{{"label", tr("Gains")}, {"value", signedText(periodGain)},
                    {"sub", PeriodText::withFigure(sub(signedText(gain)), before, signedText(gainBefore))},
                    {"color", gainColor}},
                  tr("What your savings earned (or lost) during the period: the interest, and the part of the valuations that no operation explains."),
                  tr("change of the total savings over the period − money paid in during the period.")),
        explained(QVariantMap{{"label", tr("Return")}, {"value", SavingsText::percent(periodPct)},
                    {"sub", PeriodText::withFigure(whole ? annual : tr("%1 · %2").arg(period, annual), before,
                                                   hasBefore ? SavingsText::percent(SavingsCalc::returnPercent(totalBefore, gainBefore, addedBefore))
                                                             : QString())},
                    {"color", std::isfinite(periodPct) ? gainColor : kKpiText}},
                  tr("What your savings earned during the period, in percent, all the accounts together. Below it, the rate of a year since the first data."),
                  tr("gains of the period ÷ (total at its start + money paid in during it, when it is above 0). A year: the yearly rate at which each deposit, from its date to today, grows to the total savings (money-weighted return).")),
    };

    // ── Slots: balance lines ─────────────────────────────────────────────────
    const QDate firstMonth = this->firstMonth(savings, today);
    const int count = monthsBetween(firstMonth, today) + 1;
    m_timestamps.clear();
    // The third day of each month: the axis puts its labels at equal times, and
    // from the first day a label of September can fall on August 31.
    for (int m = 0; m < count; ++m) {
        m_timestamps.append(static_cast<double>(firstMonth.addMonths(m).addDays(2).startOfDay().toMSecsSinceEpoch()));
    }
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();
    m_slots.clear();
    m_slices.clear();
    m_balances = QVector<QVariantList>(kSlots);
    m_balanceMax = 0;
    QVector<qint64> totals(count, 0);
    for (qsizetype i = 0; i < savings.size(); ++i) {
        const NetWorthScope::ScopeAccount& account = savings.at(i);
        const auto [color, shade] = colors.value(account.account.id);
        const qint64 now = NetWorthCalc::valueCentsAt(account.history, today);
        if (now > 0) {
            m_slices.append(QVariantMap{{"label", account.account.name}, {"value", Money::fromCents(now)},
                                        {"color", color}, {"shade", shade}});
        }
        if (i < kSlots) {
            m_slots.append(QVariantMap{{"name", account.account.name}, {"color", color}, {"shade", shade}});
        }
        for (int m = 0; m < count; ++m) {
            const qint64 cents = NetWorthCalc::valueCentsAt(account.history, monthEnd(firstMonth, m, today));
            totals[m] += cents;
            if (i < kSlots) {
                m_balances[i].append(Money::fromCents(cents));
                m_balanceMax = qMax(m_balanceMax, Money::fromCents(cents));
            }
        }
    }
    while (m_slots.size() < kSlots) {
        m_slots.append(QVariantMap{{"name", QString()}, {"color", QString()}, {"shade", 0}});
    }
    m_totalValues.clear();
    for (const qint64 cents : std::as_const(totals)) {
        m_totalValues.append(Money::fromCents(cents));
    }
    // The total of the period before, at the same points.
    m_comparedPoints.clear();
    const QDate comparedToday = Periods::before(m_months, today);
    const bool compared = comparedToday.isValid() && firstData.isValid() && firstData < comparedToday;
    m_comparedText = compared ? PeriodText::before(m_months, today) : QString();
    for (int m = 0; compared && m_compare && m < count; ++m) {
        const QDate end = monthEnd(Periods::before(m_months, firstMonth), m, comparedToday);
        if (end < firstData) {
            continue;
        }
        qint64 cents = 0;
        for (const NetWorthScope::ScopeAccount& account : std::as_const(savings)) {
            cents += NetWorthCalc::valueCentsAt(account.history, end);
        }
        m_comparedPoints.append(QVariantMap{{"t", m_timestamps.at(m)},
                                            {"realT", static_cast<double>(end.startOfDay().toMSecsSinceEpoch())},
                                            {"value", Money::fromCents(cents)}});
    }
    buildTotalAxis();
    m_balanceMax = m_balanceMax > 0 ? m_balanceMax * kBalanceAxisHeadroom : 1.0;

    // ── Gains of each year, all the accounts together ────────────────────────
    m_yearLabels.clear();
    m_yearInterest.clear();
    m_yearValuationGains.clear();
    for (int y = kYears - 1; y >= 0; --y) {
        const QDate first(today.year() - y, 1, 1);
        const QDate last = std::min(QDate(first.year(), 12, 31), today);
        qint64 interest = 0;
        qint64 fromValuations = 0;
        for (qsizetype i = 0; i < savings.size(); ++i) {
            const NetWorthCalc::AccountHistory& history = savings.at(i).history;
            const qint64 booked = SavingsCalc::interestCents(history.rows, first, last);
            interest += NetWorthCalc::converted(history, booked);
            fromValuations += NetWorthCalc::converted(
                history, SavingsCalc::gainCents(history, paidIn.at(i), first, last) - booked);
        }
        m_yearLabels.append(QString::number(first.year()));
        m_yearInterest.append(Money::fromCents(interest));
        m_yearValuationGains.append(Money::fromCents(fromValuations));
    }
    emit changed();
}

void SavingsController::buildTotalAxis()
{
    // Three steps or so of 1, 2 or 5 × 10^n, not from 0: the total moves little
    // in a year, and an axis from 0 would show a flat line.
    double low = m_totalValues.first().toDouble();
    double high = low;
    for (const QVariant& value : std::as_const(m_totalValues)) {
        low = std::min(low, value.toDouble());
        high = std::max(high, value.toDouble());
    }
    for (const QVariant& point : std::as_const(m_comparedPoints)) {
        const double value = point.toMap().value(QStringLiteral("value")).toDouble();
        low = std::min(low, value);
        high = std::max(high, value);
    }
    constexpr double kSteps = 3.0;
    constexpr double kFlatShare = 0.05; // a total that does not move: 5 % of it
    const double range = std::max({high - low, std::abs(high) * kFlatShare, 1.0});
    const double unit = std::pow(10.0, std::floor(std::log10(range / kSteps)));
    m_totalStep = 10 * unit;
    for (const double factor : {1.0, 2.0, 5.0}) {
        if (range / (factor * unit) <= kSteps + 1) {
            m_totalStep = factor * unit;
            break;
        }
    }
    m_totalMin = std::floor(low / m_totalStep) * m_totalStep;
    m_totalMax = std::ceil(high / m_totalStep) * m_totalStep;
    if (m_totalMax <= m_totalMin) {
        m_totalMax = m_totalMin + m_totalStep;
    }
}

void SavingsController::buildAccountRows(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today)
{
    m_accountRows.clear();
    const QHash<int, std::pair<QString, int>> colors = accountColors(accounts);
    const QDate firstMonth = this->firstMonth(accounts, today);
    const int count = monthsBetween(firstMonth, today) + 1;
    const QDate eve = Periods::eve(m_months, today);
    for (const NetWorthScope::ScopeAccount& account : accounts) {
        const Fmt::Currency unit = Fmt::currencyFromCode(account.account.currency);
        const NetWorthCalc::AccountHistory history = account.ownHistory();
        const qint64 value = NetWorthCalc::valueCentsAt(history, today);
        const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(history);
        const qint64 gain = SavingsCalc::gainCents(history, paid, QDate(), today);
        const double gainPct = InvestmentCalc::gainPercent(gain, paid.centsAt(today));
        const double annualPct = InvestmentCalc::annualizedReturnPercent(paid.flows(today), today, value);
        const qint64 ceiling = SavingsCalc::ceilingCents(account.account);
        const double pct = ceiling > 0 ? static_cast<double>(value) / static_cast<double>(ceiling) * kPercent : 0.0;
        const std::optional<double> rate =
            SavingsForecast::percentAt(Database::instance().loadSavingsRates(account.account.id), today);
        const bool whole = !eve.isValid() || (paid.firstDate.isValid() && eve < paid.firstDate);
        const qint64 periodGain = whole ? gain : SavingsCalc::gainCents(history, paid, eve.addDays(1), today);
        const QString period = whole ? PeriodText::since(paid.firstDate) : PeriodText::during(m_months);
        const auto [color, shade] = colors.value(account.account.id);
        QVariantList points;
        for (int m = 0; m < count; ++m) {
            points.append(Money::fromCents(NetWorthCalc::valueCentsAt(history, monthEnd(firstMonth, m, today))));
        }
        m_accountRows.append(QVariantMap{
            {"accountId", account.account.id},
            {"name", account.account.name},
            {"type", account.account.type},
            {"balanceText", Fmt::money(Money::fromCents(value), unit)},
            {"paidInText", Fmt::money(Money::fromCents(paid.centsAt(today)), unit)},
            {"gainText", Fmt::money(Money::fromCents(gain), unit, gain != 0)},
            {"gainPctText", std::isfinite(gainPct) ? SavingsText::percent(gainPct) : QString()},
            {"gainTone", toneOf(gain)},
            {"periodGainText", tr("%1 of gains %2").arg(Fmt::money(Money::fromCents(periodGain), unit, periodGain != 0), period)},
            {"periodGainTone", toneOf(periodGain)},
            {"points", points},
            {"color", color},
            {"shade", shade},
            {"annualText", SavingsText::percent(annualPct)},
            {"ceilingText", ceiling > 0 ? QStringLiteral("%1 %").arg(QLocale().toString(std::floor(pct), 'f', 0)) : QString()},
            {"ceilingShare", qBound(0.0, pct / kPercent, 1.0)},
            {"ceilingLeftText", ceiling > 0 ? roomText(ceiling - value, unit) : QString()},
            {"rateText", rate ? SavingsText::rate(*rate) : QString()},
            {"inNetWorth", account.account.inNetWorth},
        });
    }
}

QVariantList SavingsController::accountValues(int index) const
{
    return index >= 0 && index < m_balances.size() ? m_balances.at(index) : QVariantList();
}
