#include "NetWorthController.h"

#include "calc/NetWorthCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "controllers/common/NetWorthScope.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QtMinMax>

#include <algorithm>
#include <array>
#include <utility>

using KpiHelp::explained;

namespace {

QVariantMap kpi(const QString& label, const QString& value, const QString& sub = {},
                const QString& color = QStringLiteral("#cdd6f4"))
{
    return { { "label", label }, { "value", value }, { "sub", sub }, { "color", color } };
}

constexpr double kAxisHeadroom = 1.12;       // 12% headroom above the max total for the chart axis
constexpr double kPercent = 100.0;

const QString kGreen = QStringLiteral("#a6e3a1"); // Theme.green
const QString kRed = QStringLiteral("#f38ba8");   // Theme.red
const QString kMauve = QStringLiteral("#cba6f7"); // Theme.mauve

// Green above 0, red below; the colour of the text for no change.
QString colorOf(qint64 cents)
{
    return cents > 0 ? kGreen : cents < 0 ? kRed : QStringLiteral("#cdd6f4");
}

QString signedPercent(qint64 change, qint64 base)
{
    if (base <= 0) {
        return QString();
    }
    const double pct = static_cast<double>(change) / static_cast<double>(base) * kPercent;
    return QStringLiteral("%1%2 %").arg(pct > 0 ? QStringLiteral("+") : QString()).arg(QLocale().toString(pct, 'f', 1));
}

QString changeText(qint64 change, qint64 base)
{
    const QString pct = signedPercent(change, base);
    const QString money = Fmt::money(Money::fromCents(change), true);
    return pct.isEmpty() ? money : QStringLiteral("%1  (%2)").arg(money, pct);
}

} // namespace

NetWorthController::NetWorthController(QObject* parent)
    : QObject(parent)
{
    reload();
}

void NetWorthController::setMonths(int months)
{
    months = std::max(Periods::bounded(months, kMaxMonths), Periods::kThisYear); // one point a month: no "this month"
    if (months != m_months) {
        m_months = months;
        reload();
    }
}

void NetWorthController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        reload();
    }
}

void NetWorthController::reload()
{
    const QVector<NetWorthScope::ScopeAccount> all = NetWorthScope::load();
    // An account with no exchange rate has a card, but no part in the totals.
    const QVector<NetWorthScope::ScopeAccount> scope = NetWorthScope::counted(all);
    m_hasData = !all.isEmpty();
    m_rateNote = NetWorthScope::note(all);

    const QDate today = QDate::currentDate();
    const QDate thisMonth(today.year(), today.month(), 1);
    const QDate firstData = NetWorthCalc::firstDate(NetWorthScope::histories(scope));
    QDate firstMonth = m_months == Periods::kThisYear ? Periods::firstDay(m_months, today)
                                                      : thisMonth.addMonths(-(std::max(m_months, 2) - 1));
    if (m_months == Periods::kAll && firstData.isValid()) {
        firstMonth = std::clamp(QDate(firstData.year(), firstData.month(), 1), thisMonth.addMonths(-kMaxMonths), firstMonth);
    }
    const int shown = ((thisMonth.year() - firstMonth.year()) * 12) + thisMonth.month() - firstMonth.month() + 1; // NOLINT(readability-magic-numbers)
    // The year starts from the end of December: a point more on the chart.
    const int firstPoint = m_months == Periods::kThisYear ? 0 : 1;
    // The end of each month shown; the last one is today. One more point
    // before the first month gives the change of the first month.
    QVector<QDate> ends;
    ends.append(firstMonth.addDays(-1));
    for (int i = 0; i < shown; ++i) {
        const QDate month = firstMonth.addMonths(i);
        ends.append(i == shown - 1 ? today : month.addMonths(1).addDays(-1));
    }

    // Values in cents: [point][group].
    QVector<std::array<qint64, 2>> values(ends.size(), {0, 0});
    for (const NetWorthScope::ScopeAccount& account : scope) {
        const auto group = static_cast<std::size_t>(account.group);
        for (qsizetype p = 0; p < ends.size(); ++p) {
            values[p].at(group) += NetWorthCalc::valueCentsAt(account.history, ends.at(p));
        }
    }
    const auto total = [&values](qsizetype p) { return values.at(p)[0] + values.at(p)[1]; };

    // ── One card for each account, savings first, then investments ───────────
    m_accountCards.clear();
    const QDate eve = Periods::eve(m_months, today);
    for (const NetWorthScope::Group group : {NetWorthScope::Group::Savings, NetWorthScope::Group::Investments}) {
        for (const NetWorthScope::ScopeAccount& account : all) {
            if (account.group != group) {
                continue;
            }
            const NetWorthCalc::AccountHistory history = account.ownHistory();
            const Fmt::Currency unit = Fmt::currencyFromCode(account.account.currency);
            QVariantList points;
            for (qsizetype p = firstPoint; p < ends.size(); ++p) {
                points.append(Money::fromCents(NetWorthCalc::valueCentsAt(history, ends.at(p))));
            }
            const qint64 now = NetWorthCalc::valueCentsAt(history, ends.last());
            const QDate first = NetWorthCalc::firstDate({history});
            const bool whole = !eve.isValid() || (first.isValid() && eve < first);
            const qint64 change = now - NetWorthCalc::startCents(history, whole ? first : eve.addDays(1), today);
            m_accountCards.append(QVariantMap{
                {"accountId", account.account.id},
                {"name", account.account.name},
                {"type", account.account.type},
                {"group", static_cast<int>(group)},
                {"balanceText", Fmt::money(Money::fromCents(now), unit)},
                {"changeText", QStringLiteral("%1 %2").arg(Fmt::money(Money::fromCents(change), unit, true),
                                              whole ? PeriodText::since(first) : PeriodText::during(m_months))},
                {"changeColor", colorOf(change)},
                {"points", points},
            });
        }
    }

    m_timestamps.clear();
    m_savingsBound.clear();
    m_investmentsBound.clear();
    m_monthLabels.clear();
    m_netChanges.clear();
    m_comparedPoints.clear();
    m_comparedChanges.clear();
    // The same months of the period before, when the data begins before their end.
    const QDate comparedToday = Periods::before(m_months, today);
    const bool compared = comparedToday.isValid() && firstData.isValid() && firstData < comparedToday;
    m_comparedText = compared ? PeriodText::before(m_months, today) : QString();
    QVector<qint64> comparedTotals;
    for (qsizetype p = 0; compared && m_compare && p < ends.size(); ++p) {
        const QDate day = Periods::before(m_months, ends.at(p));
        const QDate end = p == ends.size() - 1 ? comparedToday : QDate(day.year(), day.month(), day.daysInMonth());
        qint64 cents = 0;
        for (const NetWorthScope::ScopeAccount& account : scope) {
            cents += NetWorthCalc::valueCentsAt(account.history, end);
        }
        comparedTotals.append(cents);
        if (p > 0) {
            m_comparedChanges.append(Money::fromCents(cents - comparedTotals.at(p - 1)));
        }
        if (p >= firstPoint && end >= firstData) {
            const QDate shownAt = firstMonth.addMonths(static_cast<int>(p) - 1);
            m_comparedPoints.append(QVariantMap{{"t", static_cast<double>(shownAt.startOfDay().toMSecsSinceEpoch())},
                                                {"realT", static_cast<double>(end.startOfDay().toMSecsSinceEpoch())},
                                                {"value", Money::fromCents(cents)}});
        }
    }
    m_minTotal = 0;
    m_maxTotal = 0;
    for (qsizetype p = firstPoint; p < ends.size(); ++p) {
        const QDate month = firstMonth.addMonths(static_cast<int>(p) - 1);
        const double savings = Money::fromCents(values.at(p)[0]);
        const double investments = savings + Money::fromCents(values.at(p)[1]);
        m_timestamps.append(static_cast<double>(month.startOfDay().toMSecsSinceEpoch()));
        m_savingsBound.append(savings);
        m_investmentsBound.append(investments);
        m_maxTotal = qMax(m_maxTotal, qMax(investments, savings));
        m_minTotal = qMin(m_minTotal, qMin(savings, investments));

        if (p > 0) {
            m_monthLabels.append(QLocale().toString(month, QStringLiteral("MMM yy")));
            m_netChanges.append(Money::fromCents(total(p) - total(p - 1)));
        }
    }
    for (const QVariant& point : std::as_const(m_comparedPoints)) {
        const double value = point.toMap().value(QStringLiteral("value")).toDouble();
        m_maxTotal = qMax(m_maxTotal, value);
        m_minTotal = qMin(m_minTotal, value);
    }
    m_maxTotal = m_maxTotal > 0 ? m_maxTotal * kAxisHeadroom : 1.0;
    m_minTotal = m_minTotal < 0 ? m_minTotal * kAxisHeadroom : 0.0;
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();

    const qsizetype last = ends.size() - 1;
    buildKpis(scope, total(last), today);

    // ── Allocation today (only the groups with a positive value) ────────────
    m_allocation.clear();
    const std::array<QString, 2> names = {tr("Savings"), tr("Investments")};
    const std::array<QString, 2> colors = {kGreen, kMauve};
    for (std::size_t g = 0; g < names.size(); ++g) {
        const qint64 value = values.at(last).at(g);
        if (value > 0) {
            m_allocation.append(QVariantMap{
                {"label", names.at(g)}, {"value", Money::fromCents(value)}, {"color", colors.at(g)},
                {"group", static_cast<int>(g)}});
        }
    }
    buildYearSummary(scope, today);
    emit changed();
}

void NetWorthController::buildKpis(const QVector<NetWorthScope::ScopeAccount>& scope, qint64 netToday, const QDate& today)
{
    // Money that was already on an account when its data begins is in the start
    // value: the change is only what really moved.
    struct Change {
        qint64 cents = 0;
        qint64 start = 0;
    };
    const QVector<NetWorthCalc::AccountHistory> histories = NetWorthScope::histories(scope);
    const auto changeOf = [&histories](const QDate& from, const QDate& to) {
        Change change;
        for (const NetWorthCalc::AccountHistory& history : histories) {
            const qint64 start = NetWorthCalc::startCents(history, from, to);
            change.start += start;
            change.cents += NetWorthCalc::valueCentsAt(history, to) - start;
        }
        return change;
    };
    const QDate firstData = NetWorthCalc::firstDate(histories);
    // The period, from the day after its eve. One that begins before the data
    // begins with it.
    const auto isWhole = [&](const QDate& eve) { return !eve.isValid() || (firstData.isValid() && eve < firstData); };
    // The change of a period, and of the same dates of the period before.
    const auto card = [&](int months, const QString& label) {
        const QDate eve = Periods::eve(months, today);
        const bool whole = isWhole(eve);
        const Change change = changeOf(whole ? firstData : eve.addDays(1), today);
        const QDate earlier = Periods::before(months, today);
        QString compared;
        if (!whole && firstData.isValid() && firstData < earlier) {
            const Change then = changeOf(Periods::eve(months, earlier).addDays(1), earlier);
            compared = changeText(then.cents, then.start);
        }
        QVariantMap entry = explained(kpi(label, changeText(change.cents, change.start),
                                          PeriodText::since(whole ? firstData : eve),
                                          colorOf(change.cents)),
            tr("How much your net worth changed since this date. The money already on an account when its data begins does not count as a gain."),
            tr("net worth today − net worth on the evening of this date (or the first balance of an account that starts later). In %: this change ÷ that start value."));
        entry.insert(QStringLiteral("tone"), change.cents > 0 ? 1 : change.cents < 0 ? -1 : 0);
        entry.insert(QStringLiteral("compared"), PeriodText::figure(PeriodText::before(months, today), compared));
        return entry;
    };
    const QDate eve = Periods::eve(m_months, today);
    const bool whole = isWhole(eve);
    const QDate from = whole ? firstData : eve.addDays(1);
    const qint64 gains = NetWorthCalc::period(histories, from, today).gainsCents;
    const qint64 added = changeOf(from, today).cents - gains;
    const QDate earlier = Periods::before(m_months, today);
    QString gainsBefore;
    if (!whole && firstData.isValid() && firstData < earlier) {
        const NetWorthCalc::Period then =
            NetWorthCalc::period(histories, Periods::eve(m_months, earlier).addDays(1), earlier);
        gainsBefore = Fmt::money(Money::fromCents(then.gainsCents), true);
    }

    m_kpis = {
        explained(kpi(tr("Total Net Worth"), Fmt::money(Money::fromCents(netToday)),
            tr("%1 account(s)").arg(scope.size())),
                  tr("What the accounts of your net worth are worth today, all together."),
                  tr("the balances of the savings accounts, plus the value of the investments. An account in another currency is converted at the last known rate.")),
        explained(kpi(tr("Gains of the period"), Fmt::money(Money::fromCents(gains), true),
            PeriodText::withFigure(tr("%1 · %2 added").arg(whole ? PeriodText::since(firstData) : PeriodText::during(m_months),
                                                           Fmt::money(Money::fromCents(added), true)),
                                   PeriodText::before(m_months, today), gainsBefore),
            colorOf(gains)),
                  tr("What your savings and your investments earned (or lost) during the period chosen above, without the money that you put in."),
                  tr("change of the net worth over the period − money added. The money already on an account when its data begins does not count as added.")),
    };
    // The chosen period first, then the usual ones.
    constexpr int kYear = 12;
    QVector<int> changes = {m_months};
    for (const int months : {Periods::kThisMonth, Periods::kThisYear, kYear}) {
        if (months != m_months) {
            changes.append(months);
        }
    }
    for (const int months : std::as_const(changes)) {
        // The name of the period is the title of the figure: "This year".
        QString title = months == Periods::kAll ? tr("in all") : PeriodText::during(months);
        title.replace(0, 1, title.left(1).toUpper());
        m_kpis.append(card(months, title));
    }
}

void NetWorthController::buildYearSummary(const QVector<NetWorthScope::ScopeAccount>& scope, const QDate& today)
{
    constexpr int kYears = 3;
    const QVector<NetWorthCalc::AccountHistory> histories = NetWorthScope::histories(scope);
    QVector<NetWorthCalc::Period> periods;
    m_yearLabels.clear();
    for (int y = kYears - 1; y >= 0; --y) {
        const int year = today.year() - y;
        const QDate end = y == 0 ? today : QDate(year, 12, 31);
        periods.append(NetWorthCalc::period(histories, QDate(year, 1, 1), end));
        m_yearLabels.append(y == 0 ? tr("%1 (to date)").arg(year) : QString::number(year));
    }

    m_yearAdded.clear();
    m_yearGains.clear();
    for (const NetWorthCalc::Period& period : std::as_const(periods)) {
        m_yearAdded.append(Money::fromCents(period.addedCents()));
        m_yearGains.append(Money::fromCents(period.gainsCents));
    }

    const auto row = [&periods](const QString& label, const auto& valueOf, bool signedColors) {
        QVariantList texts;
        QVariantList colors;
        for (const NetWorthCalc::Period& period : periods) {
            const qint64 cents = valueOf(period);
            texts.append(Fmt::money(Money::fromCents(cents), signedColors));
            colors.append(!signedColors ? QStringLiteral("#cdd6f4") : colorOf(cents));
        }
        return QVariantMap{{"label", label}, {"values", texts}, {"colors", colors}};
    };
    m_yearRows = {
        row(tr("Money added"), [](const NetWorthCalc::Period& p) { return p.addedCents(); }, true),
        row(tr("Gains and losses"), [](const NetWorthCalc::Period& p) { return p.gainsCents; }, true),
        row(tr("Change of the net worth"), [](const NetWorthCalc::Period& p) { return p.changeCents(); },
            true),
        row(tr("Net worth at the end"), [](const NetWorthCalc::Period& p) { return p.endValueCents; },
            false),
    };
}
