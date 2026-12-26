#include "SavingsForecastController.h"

#include "calc/NetWorthCalc.h"
#include "calc/SavingsCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/savings/SavingsText.h"
#include "db/Database.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <optional>

using KpiHelp::explained;

namespace {

constexpr double kMonthlyStep = 5.0;
constexpr double kMinMonthlyMax = 500.0;
constexpr double kMonthlyMaxFactor = 3.0;
constexpr double kMonthlyMaxStep = 100.0;
constexpr double kAxisHeadroom = 1.1;
constexpr int kPastMonths = 12;

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

QString monthText(const QDate& date)
{
    return QLocale().toString(date, QStringLiteral("MMMM yyyy"));
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone = 0)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

} // namespace

SavingsForecastController::SavingsForecastController(QObject* parent)
    : QObject(parent)
    , m_today(QDate::currentDate())
{
    reload();
}

void SavingsForecastController::reload()
{
    const int before = accountId();
    m_today = QDate::currentDate();
    m_entries.clear();
    Database& db = Database::instance();
    for (const NetWorthScope::ScopeAccount& account : NetWorthScope::load(true)) {
        if (account.group != NetWorthScope::Group::Savings) {
            continue;
        }
        Entry entry;
        entry.scope = account;
        const NetWorthCalc::AccountHistory own = account.ownHistory();
        entry.plan = SavingsForecast::planOf(own, db.loadSavingsRates(account.account.id),
                                             SavingsCalc::ceilingCents(account.account), m_today);
        entry.usualMonthly = std::round(SavingsForecast::usualMonthlyCents(own, m_today) / Money::kCentsPerUnit
                                        / kMonthlyStep) * kMonthlyStep;
        m_entries.append(entry);
    }
    // The same account stays on screen.
    m_index = 0;
    if (before >= 0) {
        for (qsizetype i = 0; i < m_entries.size(); ++i) {
            if (m_entries.at(i).scope.account.id == before) {
                m_index = static_cast<int>(m_entries.size() > 1 ? i + 1 : i);
            }
        }
    }
    compute();
}

void SavingsForecastController::compute()
{
    const int months = SavingsForecast::monthsToEndOf(m_today.year() + m_years, m_today);
    for (Entry& entry : m_entries) {
        const int id = entry.scope.account.id;
        entry.plan.monthlyCents = m_monthly.value(id, entry.usualMonthly) * Money::kCentsPerUnit;
        entry.plan.percent = m_percent.contains(id) ? std::optional(m_percent.value(id)) : std::nullopt;
        entry.points = SavingsForecast::project(entry.plan, months);
    }
    emit changed();
}

void SavingsForecastController::reset()
{
    m_monthly.clear();
    m_percent.clear();
    m_years = kDefaultYears;
    compute();
}

// ── The accounts ─────────────────────────────────────────────────────────────

QStringList SavingsForecastController::accountNames() const
{
    QStringList names;
    if (m_entries.size() > 1) {
        names.append(tr("All accounts"));
    }
    for (const Entry& entry : m_entries) {
        names.append(entry.scope.account.name);
    }
    return names;
}

void SavingsForecastController::setAccountIndex(int index)
{
    if (index == m_index || index < 0 || index >= accountNames().size()) {
        return;
    }
    m_index = index;
    emit changed();
}

const SavingsForecastController::Entry* SavingsForecastController::one() const
{
    if (m_entries.isEmpty() || all()) {
        return nullptr;
    }
    return &m_entries.at(m_entries.size() > 1 ? m_index - 1 : 0);
}

int SavingsForecastController::accountId() const
{
    const Entry* entry = one();
    return entry == nullptr ? -1 : entry->scope.account.id;
}

QVector<const SavingsForecastController::Entry*> SavingsForecastController::shown() const
{
    if (const Entry* entry = one()) {
        return {entry};
    }
    QVector<const Entry*> entries;
    for (const Entry& entry : m_entries) {
        if (entry.scope.hasRate && entry.scope.account.inNetWorth) {
            entries.append(&entry);
        }
    }
    return entries;
}

QString SavingsForecastController::currencySymbol() const
{
    const Entry* entry = one();
    return Fmt::currencySymbol(entry == nullptr ? Fmt::currency() : Fmt::currencyFromCode(entry->scope.account.currency));
}

QVariantMap SavingsForecastController::rateNote() const
{
    QVector<NetWorthScope::ScopeAccount> accounts;
    if (all()) {
        for (const Entry& entry : m_entries) {
            if (entry.scope.account.inNetWorth) {
                accounts.append(entry.scope);
            }
        }
    }
    return NetWorthScope::note(accounts);
}

QString SavingsForecastController::noRateText() const
{
    QStringList names;
    for (const Entry* entry : shown()) {
        if (entry->plan.rates.isEmpty() && !entry->plan.percent) {
            names.append(entry->scope.account.name);
        }
    }
    if (names.isEmpty()) {
        return {};
    }
    return all() ? tr("No rate yet for: %1. Their forecast has no interest. Choose the account to give its rate.")
                       .arg(names.join(QStringLiteral(", ")))
                 : tr("This account has no rate yet: its forecast has no interest.");
}

double SavingsForecastController::amount(const Entry& entry, double cents) const
{
    return all() ? cents * entry.scope.history.rate : cents;
}

QString SavingsForecastController::money(double cents, bool plus) const
{
    const Entry* entry = one();
    return Fmt::money(cents / Money::kCentsPerUnit,
                      entry == nullptr ? Fmt::currency() : Fmt::currencyFromCode(entry->scope.account.currency), plus);
}

// ── The settings ─────────────────────────────────────────────────────────────

double SavingsForecastController::monthly() const
{
    const Entry* entry = one();
    return entry == nullptr ? 0.0 : entry->plan.monthlyCents / Money::kCentsPerUnit;
}

void SavingsForecastController::setMonthly(double amount)
{
    if (one() == nullptr || !std::isfinite(amount) || amount < 0 || amount == monthly()) {
        return;
    }
    m_monthly.insert(accountId(), amount);
    compute();
}

double SavingsForecastController::monthlyMax() const
{
    const Entry* entry = one();
    const double usual = entry == nullptr ? 0.0 : entry->usualMonthly;
    return std::max(kMinMonthlyMax, std::ceil(usual * kMonthlyMaxFactor / kMonthlyMaxStep) * kMonthlyMaxStep);
}

QString SavingsForecastController::monthlyText() const
{
    return money(monthly() * Money::kCentsPerUnit);
}

QString SavingsForecastController::usualMonthlyText() const
{
    const Entry* entry = one();
    return entry == nullptr ? QString()
                            : tr("Over the last 12 months: about %1 a month")
                                  .arg(money(entry->usualMonthly * Money::kCentsPerUnit));
}

double SavingsForecastController::percent() const
{
    const Entry* entry = one();
    if (entry == nullptr) {
        return 0.0;
    }
    return entry->plan.percent ? *entry->plan.percent
                               : SavingsForecast::percentAt(entry->plan.rates, m_today).value_or(0.0);
}

void SavingsForecastController::setPercent(double percent)
{
    if (one() == nullptr || !std::isfinite(percent) || percent < 0 || percent > Data::kMaxSavingsPercent
        || percent == this->percent()) {
        return;
    }
    m_percent.insert(accountId(), percent);
    compute();
}

QString SavingsForecastController::percentText() const
{
    return SavingsText::rate(percent());
}

QString SavingsForecastController::savedPercentText() const
{
    const Entry* entry = one();
    if (entry == nullptr) {
        return {};
    }
    const std::optional<double> now = SavingsForecast::percentAt(entry->plan.rates, m_today);
    if (!now) {
        return tr("No rate is saved for this account.");
    }
    QString text = tr("The rate of today is %1.").arg(SavingsText::rate(*now));
    if (!entry->plan.percent) {
        const auto next = std::find_if(entry->plan.rates.cbegin(), entry->plan.rates.cend(),
                                       [this](const Data::SavingsRate& rate) { return rate.since > m_today; });
        if (next != entry->plan.rates.cend()) {
            text += QLatin1Char(' ') + tr("Then %1 from %2.").arg(SavingsText::rate(next->percent), Fmt::dateOrDash(next->since));
        }
    }
    return text;
}

void SavingsForecastController::setYears(int years)
{
    const int bounded = std::clamp(years, 1, kMaxYears);
    if (bounded != m_years) {
        m_years = bounded;
        compute();
    }
}

QString SavingsForecastController::yearsText() const
{
    return tr("up to the end of %1").arg(m_today.year() + m_years);
}

// ── The forecast ─────────────────────────────────────────────────────────────

SavingsForecast::Point SavingsForecastController::total(qsizetype month) const
{
    SavingsForecast::Point sum;
    for (const Entry* entry : shown()) {
        const SavingsForecast::Point& point = entry->points.at(month);
        sum.date = point.date;
        sum.valueCents += amount(*entry, point.valueCents);
        sum.paidCents += amount(*entry, point.paidCents);
        sum.refusedCents += amount(*entry, point.refusedCents);
        sum.interestCents += amount(*entry, point.interestCents);
    }
    return sum;
}

QString SavingsForecastController::fullText(const Entry& entry)
{
    if (!entry.plan.ceilingCents) {
        return {};
    }
    const auto full = std::find_if(entry.points.cbegin(), entry.points.cend(), [&entry](const SavingsForecast::Point& point) {
        return point.valueCents >= *entry.plan.ceilingCents;
    });
    if (full == entry.points.cend()) {
        return {};
    }
    return full == entry.points.cbegin() ? tr("Already full") : monthText(full->date);
}

QVariantList SavingsForecastController::results() const
{
    if (shown().isEmpty()) {
        return {};
    }
    const SavingsForecast::Point end = total(shown().first()->points.size() - 1);
    const int year = m_today.year() + m_years;
    QVariantList cards;
    cards.append(explained(kpi(tr("At the end of %1").arg(year), money(end.valueCents),
                               tr("%1 today").arg(money(total(0).valueCents))),
                           tr("What the account holds at the end of the period, if you keep the same payment and the rate does not change."),
                           tr("the balance of today + the payments + the interest.")));
    cards.append(explained(kpi(tr("Your payments"), money(end.paidCents, true),
                               end.refusedCents >= 1 ? tr("%1 do not fit under the ceiling").arg(money(end.refusedCents)) : QString()),
                           tr("What you add up to then. A payment stops when the account is full."),
                           tr("one payment at the end of each month, at most the room under the ceiling.")));
    cards.append(explained(kpi(tr("Interest"), money(end.interestCents, true),
                               tr("before taxes, if the account has any"), end.interestCents >= 1 ? 1 : 0),
                           tr("What the bank pays up to then, on 31 December of each year."),
                           tr("for each fortnight, the money that stays for all of it × the rate ÷ 24. The interest that the bank paid earns interest too.")));
    if (const Entry* entry = one()) {
        const QString full = fullText(*entry);
        if (entry->plan.ceilingCents) {
            cards.append(explained(kpi(tr("Ceiling reached"), full.isEmpty() ? tr("Not in this period") : full,
                                       tr("ceiling: %1").arg(money(*entry->plan.ceilingCents))),
                                   tr("The month from which the account takes no more payment. The interest can still take the balance above the ceiling."),
                                   tr("the first month when the balance is at the ceiling or above it.")));
        }
    }
    return cards;
}

QVariantList SavingsForecastController::yearRows() const
{
    QVariantList rows;
    if (shown().isEmpty()) {
        return rows;
    }
    SavingsForecast::Point before = total(0);
    for (int year = m_today.year(); year <= m_today.year() + m_years; ++year) {
        const SavingsForecast::Point end = total(SavingsForecast::monthsToEndOf(year, m_today));
        rows.append(QVariantMap{
            {"yearText", year == m_today.year() ? tr("%1 (what is left)").arg(year) : QString::number(year)},
            {"paidText", money(end.paidCents - before.paidCents)},
            {"interestText", money(end.interestCents - before.interestCents)},
            {"valueText", money(end.valueCents)},
        });
        before = end;
    }
    return rows;
}

QVariantList SavingsForecastController::accountRows() const
{
    QVariantList rows;
    if (!all()) {
        return rows;
    }
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        const Entry& entry = m_entries.at(i);
        const Fmt::Currency unit = Fmt::currencyFromCode(entry.scope.account.currency);
        const auto own = [unit](double cents) { return Fmt::money(cents / Money::kCentsPerUnit, unit); };
        const std::optional<double> rate =
            entry.plan.percent ? entry.plan.percent : SavingsForecast::percentAt(entry.plan.rates, m_today);
        const QString full = fullText(entry);
        rows.append(QVariantMap{
            {"accountIndex", static_cast<int>(i) + 1},
            {"name", entry.scope.account.inNetWorth ? entry.scope.account.name
                                                    : tr("%1 (not in your net worth)").arg(entry.scope.account.name)},
            {"rateText", rate ? SavingsText::rate(*rate) : QStringLiteral("—")},
            {"monthlyText", own(entry.plan.monthlyCents)},
            {"fullText", full.isEmpty() ? QStringLiteral("—") : full},
            {"interestText", own(entry.points.last().interestCents)},
            {"valueText", own(entry.points.last().valueCents)},
        });
    }
    return rows;
}

// ── The chart ────────────────────────────────────────────────────────────────

double SavingsForecastController::ceiling() const
{
    const Entry* entry = one();
    return entry == nullptr ? 0.0 : entry->plan.ceilingCents.value_or(0.0) / Money::kCentsPerUnit;
}

double SavingsForecastController::minTimeMs() const
{
    return msOf(m_today.addMonths(-kPastMonths));
}

double SavingsForecastController::maxTimeMs() const
{
    return msOf(QDate(m_today.year() + m_years, SavingsForecast::kMonthsPerYear, 31));
}

double SavingsForecastController::valueMax() const
{
    double highest = 0;
    for (const QVariantList& points : {pastPoints(), forecastPoints()}) {
        for (const QVariant& point : points) {
            highest = std::max(highest, point.toMap().value(QStringLiteral("value")).toDouble());
        }
    }
    // A ceiling far above the balance would flatten the lines.
    if (ceiling() <= highest * 2) {
        highest = std::max(highest, ceiling());
    }
    return highest > 0 ? highest * kAxisHeadroom : 1.0;
}

QVariantList SavingsForecastController::pastPoints() const
{
    QVariantList points;
    for (int month = kPastMonths; month >= 0; --month) {
        const QDate date = m_today.addMonths(-month);
        double cents = 0;
        for (const Entry* entry : shown()) {
            cents += amount(*entry, static_cast<double>(NetWorthCalc::valueCentsAt(entry->scope.ownHistory(), date)));
        }
        points.append(QVariantMap{{"time", msOf(date)}, {"value", cents / Money::kCentsPerUnit}});
    }
    return points;
}

QVariantList SavingsForecastController::forecastPoints() const
{
    QVariantList points;
    if (shown().isEmpty()) {
        return points;
    }
    const double start = total(0).valueCents;
    for (qsizetype month = 0; month < shown().first()->points.size(); ++month) {
        const SavingsForecast::Point point = total(month);
        points.append(QVariantMap{
            {"time", msOf(point.date)},
            {"value", point.valueCents / Money::kCentsPerUnit},
            {"paid", (start + point.paidCents) / Money::kCentsPerUnit},
        });
    }
    return points;
}
