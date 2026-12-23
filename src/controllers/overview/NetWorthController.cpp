#include "NetWorthController.h"

#include "calc/NetWorthCalc.h"
#include "controllers/common/KpiHelp.h"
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

#include <QHash>

#include <algorithm>
#include <array>

using KpiHelp::explained;

namespace {

QVariantMap kpi(const QString& label, const QString& value, const QString& sub = {},
                const QString& color = QStringLiteral("#cdd6f4"))
{
    return { { "label", label }, { "value", value }, { "sub", sub }, { "color", color } };
}

constexpr int kMonthsShown = 12;
constexpr double kAxisHeadroom = 1.12;       // 12% headroom above the max total for the chart axis
constexpr double kNetChangeAxisScale = 1.2;  // scales the net-change axis bounds past the actual min/max
constexpr double kNetChangeAxisPadding = 1;  // extra flat padding on the net-change axis bounds
constexpr double kPercent = 100.0;

const QString kGreen = QStringLiteral("#a6e3a1"); // Theme.green
const QString kRed = QStringLiteral("#f38ba8");   // Theme.red
const QString kBlue = QStringLiteral("#89b4fa");  // Theme.blue
const QString kMauve = QStringLiteral("#cba6f7"); // Theme.mauve

QString signedPercent(qint64 change, qint64 base)
{
    if (base <= 0) {
        return QString();
    }
    const double pct = static_cast<double>(change) / static_cast<double>(base) * kPercent;
    return QStringLiteral("%1%2 %").arg(pct >= 0 ? QStringLiteral("+") : QString()).arg(QLocale().toString(pct, 'f', 1));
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

void NetWorthController::reload()
{
    const QVector<NetWorthScope::ScopeAccount> all = NetWorthScope::load();
    // An account with no exchange rate has a card, but no part in the totals.
    const QVector<NetWorthScope::ScopeAccount> scope = NetWorthScope::counted(all);
    m_hasData = !all.isEmpty();
    m_rateNote = NetWorthScope::note(all);

    const QDate today = QDate::currentDate();
    const QDate thisMonth(today.year(), today.month(), 1);
    const QDate firstMonth = thisMonth.addMonths(-(kMonthsShown - 1));
    // The end of each month shown; the last one is today. One more point
    // before the first month gives the change of the first month.
    QVector<QDate> ends;
    ends.append(firstMonth.addDays(-1));
    for (int i = 0; i < kMonthsShown; ++i) {
        const QDate month = firstMonth.addMonths(i);
        ends.append(i == kMonthsShown - 1 ? today : month.addMonths(1).addDays(-1));
    }

    // Values in cents: [point][group].
    QVector<std::array<qint64, 3>> values(ends.size(), {0, 0, 0});
    for (const NetWorthScope::ScopeAccount& account : scope) {
        const auto group = static_cast<std::size_t>(account.group);
        for (qsizetype p = 0; p < ends.size(); ++p) {
            values[p].at(group) += NetWorthCalc::valueCentsAt(account.history, ends.at(p));
        }
    }
    const auto total = [&values](qsizetype p) { return values.at(p)[0] + values.at(p)[1] + values.at(p)[2]; };

    // ── One card for each account, day-to-day first, then savings, then
    // investments ─────────────────────────────────────────────────────────────
    m_accountCards.clear();
    for (const NetWorthScope::Group group :
         {NetWorthScope::Group::DayToDay, NetWorthScope::Group::Savings, NetWorthScope::Group::Investments}) {
        for (const NetWorthScope::ScopeAccount& account : all) {
            if (account.group != group) {
                continue;
            }
            const NetWorthCalc::AccountHistory history = account.ownHistory();
            const Fmt::Currency unit = Fmt::currencyFromCode(account.account.currency);
            QVariantList points;
            for (qsizetype p = 1; p < ends.size(); ++p) {
                points.append(Money::fromCents(NetWorthCalc::valueCentsAt(history, ends.at(p))));
            }
            const qint64 now = NetWorthCalc::valueCentsAt(history, ends.last());
            const qint64 change = now - NetWorthCalc::startCents(history, thisMonth, today);
            m_accountCards.append(QVariantMap{
                {"name", account.account.name},
                {"type", account.account.type},
                {"group", static_cast<int>(group)},
                {"balanceText", Fmt::money(Money::fromCents(now), unit)},
                {"changeText", tr("%1 this month").arg(Fmt::money(Money::fromCents(change), unit, true))},
                {"changeColor", change >= 0 ? kGreen : kRed},
                {"points", points},
            });
        }
    }

    m_timestamps.clear();
    m_dayToDayBound.clear();
    m_savingsBound.clear();
    m_investmentsBound.clear();
    m_monthLabels.clear();
    m_netGains.clear();
    m_netLosses.clear();
    m_minTotal = 0;
    m_maxTotal = 0;
    m_netChangeMax = 0;
    m_netChangeMin = 0;
    for (int i = 0; i < kMonthsShown; ++i) {
        const qsizetype p = i + 1;
        const QDate month = firstMonth.addMonths(i);
        const double dayToDay = Money::fromCents(values.at(p)[0]);
        const double savings = dayToDay + Money::fromCents(values.at(p)[1]);
        const double investments = savings + Money::fromCents(values.at(p)[2]);
        m_timestamps.append(static_cast<double>(month.startOfDay().toMSecsSinceEpoch()));
        m_dayToDayBound.append(dayToDay);
        m_savingsBound.append(savings);
        m_investmentsBound.append(investments);
        m_monthLabels.append(QLocale().toString(month, QStringLiteral("MMM yy")));
        m_maxTotal = qMax(m_maxTotal, qMax(investments, qMax(savings, dayToDay)));
        m_minTotal = qMin(m_minTotal, qMin(dayToDay, qMin(savings, investments)));

        const double diff = Money::fromCents(total(p) - total(p - 1));
        m_netGains.append(diff >= 0 ? diff : 0.0);
        m_netLosses.append(diff < 0 ? diff : 0.0);
        m_netChangeMax = qMax(m_netChangeMax, diff);
        m_netChangeMin = qMin(m_netChangeMin, diff);
    }
    m_maxTotal = m_maxTotal > 0 ? m_maxTotal * kAxisHeadroom : 1.0;
    m_minTotal = m_minTotal < 0 ? m_minTotal * kAxisHeadroom : 0.0;
    m_netChangeMax = (m_netChangeMax * kNetChangeAxisScale) + kNetChangeAxisPadding;
    m_netChangeMin = (m_netChangeMin * kNetChangeAxisScale) - kNetChangeAxisPadding;
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();

    // ── KPIs ──────────────────────────────────────────────────────────────────
    const qsizetype last = ends.size() - 1;
    const qint64 netToday = total(last);
    // Money that was already on an account when its data begins is in the start
    // value: the change is only what really moved.
    qint64 monthStart = 0;
    qint64 yearAgo = 0;
    for (const NetWorthScope::ScopeAccount& account : scope) {
        monthStart += NetWorthCalc::startCents(account.history, thisMonth, today);
        yearAgo += NetWorthCalc::startCents(account.history, today.addYears(-1).addDays(1), today);
    }
    const qint64 monthChange = netToday - monthStart;
    const qint64 yearChange = netToday - yearAgo;
    const NetWorthCalc::Flows month =
        NetWorthCalc::flows(NetWorthScope::histories(scope), thisMonth, today);
    const QString savingsRate =
        month.incomeCents > 0
            ? QStringLiteral("%1 %").arg(QLocale().toString(static_cast<double>(month.savingsCents())
                                                                / static_cast<double>(month.incomeCents) * kPercent,
                                                            'f', 1))
            : QStringLiteral("—");

    m_kpis = {
        explained(kpi(tr("Total Net Worth"), Fmt::money(Money::fromCents(netToday)),
            tr("%1 account(s)").arg(scope.size())),
                  tr("What the accounts of your net worth are worth today, all together."),
                  tr("the balances of the current and savings accounts, plus the value of the investments. An account in another currency is converted at the last known rate.")),
        explained(kpi(tr("This Month"), changeText(monthChange, monthStart),
            tr("since %1").arg(Fmt::dateOrDash(ends.at(last - 1))), monthChange >= 0 ? kGreen : kRed),
                  tr("How much your net worth changed since the end of last month. The money already on an account when its data begins does not count as a gain."),
                  tr("net worth today − net worth at the end of last month (or the first balance of an account that starts this month). In %: this change ÷ that start value.")),
        explained(kpi(tr("Over 12 Months"), changeText(yearChange, yearAgo),
            tr("since %1").arg(Fmt::dateOrDash(today.addYears(-1))), yearChange >= 0 ? kGreen : kRed),
                  tr("How much your net worth changed in one year. The money already on an account when its data begins does not count as a gain."),
                  tr("net worth today − net worth one year ago (or the first balance of an account that starts later). In %: this change ÷ that start value.")),
        explained(kpi(tr("Savings Rate"), savingsRate,
            tr("saved %1 this month").arg(Fmt::money(Money::fromCents(month.savingsCents()))),
            month.savingsCents() >= 0 ? kGreen : kRed),
                  tr("The part of the income of this month that you did not spend. It moves until the end of the month."),
                  tr("(income − spending) ÷ income of the month, without the internal transfers.")),
    };

    // ── Allocation today (only the groups with a positive value) ────────────
    m_allocation.clear();
    const std::array<QString, 3> names = {tr("Day-to-day"), tr("Savings"), tr("Investments")};
    const std::array<QString, 3> colors = {kBlue, kGreen, kMauve};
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

    const auto row = [&periods](const QString& label, const auto& valueOf, bool signedColors) {
        QVariantList texts;
        QVariantList colors;
        for (const NetWorthCalc::Period& period : periods) {
            const qint64 cents = valueOf(period);
            texts.append(Fmt::money(Money::fromCents(cents), signedColors));
            colors.append(!signedColors ? QStringLiteral("#cdd6f4") : (cents >= 0 ? kGreen : kRed));
        }
        return QVariantMap{{"label", label}, {"values", texts}, {"colors", colors}};
    };
    m_yearRows = {
        row(tr("Income"), [](const NetWorthCalc::Period& p) { return p.flows.incomeCents; }, false),
        row(tr("Spending"), [](const NetWorthCalc::Period& p) { return p.flows.spendingCents; }, false),
        row(tr("Savings"), [](const NetWorthCalc::Period& p) { return p.flows.savingsCents(); }, true),
        row(tr("Gains, losses and other changes"), [](const NetWorthCalc::Period& p) { return p.gainsCents(); }, true),
        row(tr("Change of the net worth"), [](const NetWorthCalc::Period& p) { return p.changeCents(); },
            true),
        row(tr("Net worth at the end"), [](const NetWorthCalc::Period& p) { return p.endValueCents; },
            false),
    };
    // The savings rate: savings / income.
    QVariantList rates;
    QVariantList rateColors;
    for (const NetWorthCalc::Period& period : periods) {
        if (period.flows.incomeCents > 0) {
            const double rate = static_cast<double>(period.flows.savingsCents())
                                / static_cast<double>(period.flows.incomeCents) * kPercent;
            rates.append(QStringLiteral("%1 %").arg(QLocale().toString(rate, 'f', 1)));
            rateColors.append(rate >= 0 ? kGreen : kRed);
        } else {
            rates.append(QStringLiteral("—"));
            rateColors.append(QStringLiteral("#cdd6f4"));
        }
    }
    m_yearRows.insert(3, QVariantMap{{"label", tr("Savings rate")}, {"values", rates}, {"colors", rateColors}});

    // Spending by category: this year (to date) against the same days of last
    // year.
    const QDate sameDay = today.addYears(-1);
    const QString dayFormat = QStringLiteral("d MMM");
    m_thisYearLabel = tr("%1, TO %2").arg(today.year()).arg(QLocale().toString(today, dayFormat).toUpper());
    m_lastYearLabel = tr("%1, TO %2").arg(sameDay.year()).arg(QLocale().toString(sameDay, dayFormat).toUpper());
    QHash<QString, qint64> thisYear;
    QHash<QString, qint64> lastYear;
    for (const NetWorthScope::ScopeAccount& account : scope) {
        for (const Data::Transaction& transaction : NetWorthScope::convertedRows(account)) {
            const QDate booked = Data::bookingDate(transaction);
            if (!booked.isValid() || booked > today || Data::isInternalTransfer(transaction) || transaction.debit <= 0.0) {
                continue;
            }
            const QString category = transaction.category.isEmpty() ? tr("Uncategorized") : transaction.category;
            if (booked.year() == today.year()) {
                thisYear[category] += Money::toCents(transaction.debit);
            } else if (booked.year() == sameDay.year() && booked <= sameDay) {
                lastYear[category] += Money::toCents(transaction.debit);
            }
        }
    }
    QStringList categories = thisYear.keys();
    for (const QString& category : lastYear.keys()) {
        if (!categories.contains(category)) {
            categories.append(category);
        }
    }
    std::sort(categories.begin(), categories.end(), [&](const QString& a, const QString& b) {
        const qint64 va = qMax(thisYear.value(a), lastYear.value(a));
        const qint64 vb = qMax(thisYear.value(b), lastYear.value(b));
        return va != vb ? va > vb : a < b;
    });
    m_categoryComparison.clear();
    for (const QString& category : std::as_const(categories)) {
        const qint64 diff = thisYear.value(category) - lastYear.value(category);
        m_categoryComparison.append(QVariantMap{
            {"category", category},
            {"thisYearText", Fmt::money(Money::fromCents(thisYear.value(category)))},
            {"lastYearText", Fmt::money(Money::fromCents(lastYear.value(category)))},
            {"diffText", Fmt::money(Money::fromCents(diff), true)},
            // Less spending is green.
            {"diffColor", diff <= 0 ? kGreen : kRed},
        });
    }
}
