#include "NetWorthReviewController.h"

#include "calc/NetWorthCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr int kMinAxisDays = 7;
constexpr int kMinYearDays = 183; // a younger year opens on the last 12 months
constexpr double kMargin = 0.08;  // of the height of the chart
constexpr double kPercent = 100.0;
constexpr int kDaysPerYear = 365;
constexpr int kMonthsPerYear = 12;

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

int toneOf(qint64 cents)
{
    if (cents == 0) {
        return 0;
    }
    return cents > 0 ? 1 : -1;
}

QString money(qint64 cents, bool plus = false)
{
    return Fmt::money(Money::fromCents(cents), plus);
}

QString percentText(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(value > 0 ? QStringLiteral("+") : QString(), QLocale().toString(value, 'f', 1));
}

} // namespace

NetWorthReviewController::NetWorthReviewController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QVariantList NetWorthReviewController::periodOptions() const
{
    return PeriodText::choices(LookBackPeriod::choices(m_firstDate, QDate::currentDate()));
}

LookBackPeriod::Range NetWorthReviewController::range() const
{
    LookBackPeriod::Range range = LookBackPeriod::rangeOf(m_period, m_own, QDate::currentDate());
    if (!range.from.isValid()) {
        range.from = m_firstDate;
    }
    return range;
}

void NetWorthReviewController::setPeriod(int period)
{
    if (period < LookBackPeriod::kLastYear || period > LookBackPeriod::kLongest) {
        return;
    }
    m_periodChosen = true;
    if (period == m_period) {
        return;
    }
    if (period == LookBackPeriod::kOwn) {
        // The dates on the page do not move until the user writes other ones.
        m_own = range();
    }
    m_period = period;
    compute();
}

void NetWorthReviewController::setStartText(const QString& text)
{
    setOwnRange({QDate::fromString(text.trimmed(), Qt::ISODate), range().to});
}

void NetWorthReviewController::setEndText(const QString& text)
{
    setOwnRange({range().from, QDate::fromString(text.trimmed(), Qt::ISODate)});
}

// A date that is not complete yet changes nothing. Dates in the wrong order are
// kept: the user may write the other one next (compute() gives a message).
void NetWorthReviewController::setOwnRange(const LookBackPeriod::Range& own)
{
    if (!own.from.isValid() || !own.to.isValid() || (ownPeriod() && own == range())) {
        return;
    }
    m_period = LookBackPeriod::kOwn;
    m_periodChosen = true;
    m_own = own;
    compute();
}

void NetWorthReviewController::reload()
{
    const QVector<NetWorthScope::ScopeAccount> all = NetWorthScope::load();
    m_rateNote = NetWorthScope::note(all);
    m_accounts = NetWorthScope::counted(all);
    // Savings first, as on the Overview.
    std::stable_sort(m_accounts.begin(), m_accounts.end(),
                     [](const NetWorthScope::ScopeAccount& a, const NetWorthScope::ScopeAccount& b) { return a.group < b.group; });
    m_firstDate = NetWorthCalc::firstDate(NetWorthScope::histories(m_accounts));
    if (!m_periodChosen) {
        m_period = LookBackPeriod::usual(m_firstDate, QDate::currentDate(), kMinYearDays);
    }
    compute();
}

void NetWorthReviewController::compute()
{
    m_errorText.clear();
    m_parts.clear();
    m_total = {};
    m_before = {};
    m_beforeRange = {};
    m_points.clear();
    m_steps.clear();
    m_valueMin = 0;
    m_valueMax = 1;
    m_range = range();
    if (!hasData()) {
        emit changed();
        return;
    }
    if (m_range.from > m_range.to) {
        m_errorText = tr("The first date must be before the last date.");
        emit changed();
        return;
    }
    if (m_range.to < m_firstDate) {
        m_errorText = tr("Your data begins on %1, after this period. Choose a later last date.").arg(Fmt::dateOrDash(m_firstDate));
        emit changed();
        return;
    }
    const QVector<NetWorthCalc::AccountHistory> histories = NetWorthScope::histories(m_accounts);
    // Only a period before that has data from its first day.
    const LookBackPeriod::Range before = LookBackPeriod::before(m_period, m_range);
    if (before.from.isValid() && before.from >= m_firstDate) {
        m_beforeRange = before;
        m_before = NetWorthReview::totalOf(histories, before.from, before.to);
    }
    m_range.from = std::max(m_range.from, m_firstDate);
    for (const NetWorthCalc::AccountHistory& history : histories) {
        m_parts.append(NetWorthReview::partOf(history, m_range.from, m_range.to));
        m_total += m_parts.last();
    }
    m_points = NetWorthReview::points(histories, m_range.from, m_range.to);
    m_steps = NetWorthReview::steps(histories, m_range.from, m_range.to);
    m_stepsAreMonths = NetWorthReview::stepsAreMonths(m_range.from, m_range.to);

    // Not from 0: the gains would be a thin line on a large net worth.
    qint64 low = m_points.first().valueCents;
    qint64 high = low;
    for (const NetWorthReview::Point& point : std::as_const(m_points)) {
        low = std::min({low, point.valueCents, point.withoutGainsCents});
        high = std::max({high, point.valueCents, point.withoutGainsCents});
    }
    const double margin = std::max(1.0, Money::fromCents(high - low) * kMargin);
    m_valueMin = Money::fromCents(low) - margin;
    if (low >= 0) {
        m_valueMin = std::max(0.0, m_valueMin);
    }
    m_valueMax = Money::fromCents(high) + margin;
    emit changed();
}

QString NetWorthReviewController::periodText() const
{
    if (!hasResult()) {
        return {};
    }
    const QString from = Fmt::dateOrDash(m_range.from);
    if (m_range.to < QDate::currentDate()) {
        return tr("From %1 to %2").arg(from, Fmt::dateOrDash(m_range.to));
    }
    return m_range.from == m_firstDate ? tr("Since your first data, on %1").arg(from) : tr("Since %1").arg(from);
}

QString NetWorthReviewController::headline() const
{
    if (!hasResult()) {
        return {};
    }
    const qint64 change = m_total.changeCents();
    if (change == 0) {
        return tr("Your net worth did not change");
    }
    return (change > 0 ? tr("Your net worth grew by %1") : tr("Your net worth fell by %1")).arg(money(std::abs(change)));
}

QString NetWorthReviewController::summary() const
{
    if (!hasResult()) {
        return {};
    }
    const qint64 added = m_total.addedCents;
    const qint64 gains = m_total.gainsCents;
    QStringList sentences{tr("It went from %1 to %2.").arg(money(m_total.startCents), money(m_total.endCents()))};
    if (added != 0) {
        sentences.append((added > 0 ? tr("You added %1.") : tr("You took out %1.")).arg(money(std::abs(added))));
    } else {
        sentences.append(tr("You added no money."));
    }
    if (gains != 0) {
        sentences.append((gains > 0 ? tr("Your accounts earned %1.") : tr("Your accounts lost %1.")).arg(money(std::abs(gains))));
    } else {
        sentences.append(tr("Your accounts earned nothing."));
    }
    if (added > 0 && gains > 0) {
        const double share = static_cast<double>(gains) / static_cast<double>(added + gains) * kPercent;
        sentences.append(tr("The gains are %1 % of the growth.").arg(QLocale().toString(share, 'f', 0)));
    }
    return sentences.join(QLatin1Char(' '));
}

QString NetWorthReviewController::comparedText() const
{
    if (!hasResult() || !m_beforeRange.from.isValid()) {
        return {};
    }
    return tr("%1: %2, with %3 of money added and %4 of gains.")
        .arg(PeriodText::lookBackBefore(m_period, m_beforeRange), money(m_before.changeCents(), true),
             money(m_before.addedCents, true), money(m_before.gainsCents, true));
}

QString NetWorthReviewController::stepName(const NetWorthReview::Step& step) const
{
    return m_stepsAreMonths ? QLocale().toString(step.from, QStringLiteral("MMM yy")) : QString::number(step.from.year());
}

QVariantList NetWorthReviewController::kpis() const
{
    if (!hasResult()) {
        return {};
    }
    const auto card = [](const QString& label, const QString& value, const QString& sub, int tone, const QString& info,
                         const QString& method) {
        return KpiHelp::explained({{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}}, info, method);
    };
    NetWorthReview::Part savings;
    NetWorthReview::Part investments;
    for (qsizetype i = 0; i < m_parts.size(); ++i) {
        (m_accounts.at(i).group == NetWorthScope::Group::Savings ? savings : investments) += m_parts.at(i);
    }
    const qint64 days = m_range.from.daysTo(m_range.to) + 1;
    const double months = static_cast<double>(days) * kMonthsPerYear / kDaysPerYear;
    QVariantList cards{
        card(tr("Money added"), money(m_total.addedCents, true),
             months >= 2 ? tr("%1 a month on average")
                               .arg(money(std::llround(static_cast<double>(m_total.addedCents) / months), true))
                         : QString(),
             0, tr("The money that you put in your accounts, less the money that you took out."),
             tr("net worth at the end − net worth at the start − gains. The money that an account already had when its data "
                "begins is in the start.")),
        card(tr("Gains and losses"), money(m_total.gainsCents, true),
             tr("%1 over the period").arg(percentText(m_total.returnPercent())), toneOf(m_total.gainsCents),
             tr("What your accounts earned or lost: the interest, the valuations and the change of the prices, less the fees."),
             tr("in %: gains ÷ (net worth at the start + money added).")),
        card(tr("Gains of the savings"), money(savings.gainsCents, true),
             tr("%1 over the period").arg(percentText(savings.returnPercent())), toneOf(savings.gainsCents),
             tr("The interest of your savings accounts, and the gaps of their valuations."),
             tr("in %: gains ÷ (value at the start + money added).")),
        card(tr("Gains of the investments"), money(investments.gainsCents, true),
             tr("%1 over the period").arg(percentText(investments.returnPercent())), toneOf(investments.gainsCents),
             tr("The change of the prices of your lines, less the fees. A dividend paid on another account is not in it."),
             tr("in %: gains ÷ (value at the start + money added).")),
    };
    if (m_steps.size() >= 2) {
        const auto [worst, best] = std::minmax_element(m_steps.cbegin(), m_steps.cend(),
            [](const NetWorthReview::Step& a, const NetWorthReview::Step& b) { return a.part.gainsCents < b.part.gainsCents; });
        cards.append(card(m_stepsAreMonths ? tr("Best month") : tr("Best year"),
                          QStringLiteral("%1 · %2").arg(stepName(*best), money(best->part.gainsCents, true)),
                          tr("the worst: %1 · %2").arg(stepName(*worst), money(worst->part.gainsCents, true)), 0,
                          tr("When your accounts earned the most and the least, without the money added."), QString()));
    }
    return cards;
}

QStringList NetWorthReviewController::stepLabels() const
{
    QStringList labels;
    for (const NetWorthReview::Step& step : m_steps) {
        labels.append(stepName(step));
    }
    return labels;
}

QVariantList NetWorthReviewController::stepAdded() const
{
    QVariantList values;
    for (const NetWorthReview::Step& step : m_steps) {
        values.append(Money::fromCents(step.part.addedCents));
    }
    return values;
}

QVariantList NetWorthReviewController::stepGains() const
{
    QVariantList values;
    for (const NetWorthReview::Step& step : m_steps) {
        values.append(Money::fromCents(step.part.gainsCents));
    }
    return values;
}

QVariantList NetWorthReviewController::accountRows() const
{
    QVariantList rows;
    if (!hasResult()) {
        return rows;
    }
    const auto add = [&rows](const QString& name, const NetWorthReview::Part& part, int accountId, int group) {
        rows.append(QVariantMap{{"name", name},
                                {"startText", money(part.startCents)},
                                {"addedText", money(part.addedCents, true)},
                                {"gainsText", money(part.gainsCents, true)},
                                {"gainsTone", toneOf(part.gainsCents)},
                                {"returnText", percentText(part.returnPercent())},
                                {"endText", money(part.endCents())},
                                {"accountId", accountId},
                                {"group", group},
                                {"bold", accountId < 0}});
    };
    for (const NetWorthScope::Group group : {NetWorthScope::Group::Savings, NetWorthScope::Group::Investments}) {
        const int number = static_cast<int>(group);
        NetWorthReview::Part total;
        int shown = 0;
        for (qsizetype i = 0; i < m_parts.size(); ++i) {
            if (m_accounts.at(i).group != group || m_parts.at(i).empty()) {
                continue;
            }
            add(m_accounts.at(i).account.name, m_parts.at(i), m_accounts.at(i).account.id, number);
            total += m_parts.at(i);
            ++shown;
        }
        if (shown > 1) {
            add(group == NetWorthScope::Group::Savings ? tr("Savings, together") : tr("Investments, together"), total, -1, number);
        }
    }
    if (rows.size() > 1) {
        add(tr("All the accounts"), m_total, -1, -1);
    }
    return rows;
}

double NetWorthReviewController::minTimeMs() const
{
    return hasResult() ? msOf(m_points.first().date) : 0.0;
}

double NetWorthReviewController::maxTimeMs() const
{
    // At least kMinAxisDays, also with no result: see RetrospectiveController::maxTimeMs().
    const QDate first = hasResult() ? m_points.first().date : QDateTime::fromMSecsSinceEpoch(0).date();
    const QDate last = first.addDays(kMinAxisDays);
    return msOf(hasResult() ? std::max(m_points.last().date, last) : last);
}

QVariantList NetWorthReviewController::points() const
{
    QVariantList list;
    for (const NetWorthReview::Point& point : m_points) {
        list.append(QVariantMap{{"time", msOf(point.date)},
                                {"value", Money::fromCents(point.valueCents)},
                                {"withoutGains", Money::fromCents(point.withoutGainsCents)}});
    }
    return list;
}
