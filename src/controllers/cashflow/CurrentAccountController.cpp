#include "CurrentAccountController.h"

#include "calc/CashFlowCalc.h"
#include "calc/SavingsCalc.h"
#include "controllers/common/KpiHelp.h"
#include "db/Database.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

using KpiHelp::explained;

namespace {

constexpr double kPercent = 100.0;
constexpr double kAxisMargin = 0.1; // 10 % of the range on each side
constexpr int kMaxMonths = 240;
constexpr int kMonthsPerYear = 12;

int toneOf(qint64 cents)
{
    if (cents > 0) {
        return 1;
    }
    return cents < 0 ? -1 : 0;
}

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

QDate monthStart(const QDate& date)
{
    return {date.year(), date.month(), 1};
}

int monthsBetween(const QDate& from, const QDate& to)
{
    return ((to.year() - from.year()) * kMonthsPerYear) + to.month() - from.month();
}

// The day of the first row or valuation; invalid with no data.
QDate firstDay(const NetWorthCalc::AccountHistory& history)
{
    const Data::Transaction* row = NetWorthCalc::firstBooked(history.rows);
    QDate first = row == nullptr ? QDate() : Data::bookingDate(*row);
    for (const Data::AccountBalanceCheckpoint& checkpoint : history.checkpoints) {
        if (checkpoint.date.isValid() && (!first.isValid() || checkpoint.date < first)) {
            first = checkpoint.date;
        }
    }
    return first;
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

} // namespace

CurrentAccountController::CurrentAccountController(QObject* parent)
    : QObject(parent)
{}

void CurrentAccountController::setAccountId(int accountId)
{
    if (accountId == m_accountId) {
        return;
    }
    m_accountId = accountId;
    reload();
}

void CurrentAccountController::setMonths(int months)
{
    const int bounded = std::clamp(months, 0, kMaxMonths);
    if (bounded == m_months) {
        return;
    }
    m_months = bounded;
    compute();
}

void CurrentAccountController::setFromZero(bool fromZero)
{
    if (fromZero == m_fromZero) {
        return;
    }
    m_fromZero = fromZero;
    computeChart();
    emit changed();
}

bool CurrentAccountController::setCustomPeriod(const QString& fromIso, const QString& toIso)
{
    const QDate from = QDate::fromString(fromIso.trimmed(), Qt::ISODate);
    const QDate to = QDate::fromString(toIso.trimmed(), Qt::ISODate);
    if (!from.isValid() || !to.isValid() || from > to || from >= QDate::currentDate()) {
        return false;
    }
    m_months = kCustom;
    m_customFrom = from;
    m_customTo = to;
    compute();
    return true;
}

QString CurrentAccountController::currencySymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(m_account.currency));
}

QString CurrentAccountController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(m_account.currency), plus);
}

bool CurrentAccountController::inPeriod(const Data::Transaction& row) const
{
    const QDate booked = Data::bookingDate(row);
    return booked.isValid() && booked >= m_from && booked <= m_to;
}

void CurrentAccountController::reload()
{
    m_account = {};
    m_history = {};
    Database& db = Database::instance();
    for (const Data::Account& account : db.loadAccounts()) {
        if (account.id == m_accountId) {
            m_account = account;
            break;
        }
    }
    if (exists()) {
        m_history.accountId = m_account.id;
        m_history.rows = db.transactionsForAccount(m_account.id);
        m_history.checkpoints = db.loadBalanceCheckpoints(m_account.id);
    }
    compute();
}

void CurrentAccountController::compute()
{
    computePeriod();
    computeKpis();
    computeChart();
    computeBars();
    computeCategories();
    computeOperations();
    emit changed();
}

void CurrentAccountController::computePeriod()
{
    const QDate today = QDate::currentDate();
    const QDate first = firstDay(m_history);
    m_to = today;
    if (m_months == kCustom) {
        m_from = m_customFrom;
        m_to = std::min(m_customTo, today);
    } else if (m_months > 0) {
        m_from = monthStart(today).addMonths(-m_months);
    } else {
        m_from = first.isValid() ? first : today;
    }
    // Nothing before the first data: the averages and the charts start there.
    if (first.isValid() && first > m_from && first <= m_to) {
        m_from = first;
    }
}

// The income or the spending of a usual month: the average of the full months
// of the period. Empty when the period has none.
QString CurrentAccountController::monthlyAverage(bool income) const
{
    const QDate from = m_from.day() == 1 ? m_from : monthStart(m_from).addMonths(1);
    // The month of m_to counts only when it is complete.
    const QDate end = m_to == m_to.addDays(1 - m_to.day()).addMonths(1).addDays(-1) ? m_to : monthStart(m_to).addDays(-1);
    if (end < from) {
        return {};
    }
    const int count = monthsBetween(from, end) + 1;
    const NetWorthCalc::Flows flows = NetWorthCalc::flows({m_history}, from, end);
    const double average = static_cast<double>(income ? flows.incomeCents : flows.spendingCents) / count;
    return tr("%1 a month on average").arg(money(std::llround(average)));
}

void CurrentAccountController::computeKpis()
{
    m_kpis.clear();
    if (!exists()) {
        return;
    }
    const QDate today = QDate::currentDate();
    const QString period = tr("%1 to %2").arg(Fmt::dateOrDash(m_from), Fmt::dateOrDash(m_to));
    const NetWorthCalc::Flows flows = NetWorthCalc::flows({m_history}, m_from, m_to);
    const qint64 change = NetWorthCalc::valueCentsAt(m_history, m_to)
                          - NetWorthCalc::startCents(m_history, m_from, m_to);
    QDate lastDay;
    qint64 received = 0;
    qint64 sent = 0;
    for (const Data::Transaction& row : std::as_const(m_history.rows)) {
        const QDate booked = Data::bookingDate(row);
        if (booked.isValid() && booked <= today && (!lastDay.isValid() || booked > lastDay)) {
            lastDay = booked;
        }
        if (inPeriod(row) && Data::isInternalTransfer(row)) {
            received += Money::toCents(row.credit);
            sent += Money::toCents(row.debit);
        }
    }

    m_kpis.append(explained(kpi(tr("Current balance"), money(NetWorthCalc::valueCentsAt(m_history, today)),
                      lastDay.isValid() ? tr("last operation: %1").arg(Fmt::dateOrDash(lastDay)) : QString(), 0),
                  tr("What this account holds today."),
                  tr("the last balance read at the bank, plus the operations after it. With none: the balance before the first operation, plus every operation.")));
    m_kpis.append(explained(kpi(tr("Change of the balance"), money(change, change != 0), period, toneOf(change)),
                  tr("How much the balance went up or down over the period, internal transfers included."),
                  tr("balance at the end of the period − balance before its first day.")));
    const QString incomeAverage = monthlyAverage(true);
    const QString spendingAverage = monthlyAverage(false);
    m_kpis.append(explained(kpi(tr("Income"), money(flows.incomeCents), incomeAverage.isEmpty() ? period : incomeAverage, 0),
                  tr("The money that came into the account over the period, without the internal transfers."),
                  tr("the sum of the credits. The average counts the full months of the period.")));
    m_kpis.append(explained(kpi(tr("Expenses"), money(flows.spendingCents), spendingAverage.isEmpty() ? period : spendingAverage, 0),
                  tr("The money that left the account over the period, without the internal transfers."),
                  tr("the sum of the debits. The average counts the full months of the period.")));
    const qint64 left = flows.savingsCents();
    const QString share = flows.incomeCents > 0
        ? tr("%1 % of the income").arg(QLocale().toString(
              static_cast<double>(left) / static_cast<double>(flows.incomeCents) * kPercent, 'f', 0))
        : period;
    m_kpis.append(explained(kpi(tr("Left over"), money(left, left != 0), share, toneOf(left)),
                  tr("What is left of the income after the expenses. Below 0, the account spent more than it received."),
                  tr("income − expenses of the period.")));
    m_kpis.append(explained(kpi(tr("Internal transfers"), money(received - sent, received != sent),
                      tr("received %1 · sent %2").arg(money(received), money(sent)), 0),
                  tr("The money that moved between this account and your other accounts. It is neither income nor spending."),
                  tr("transfers received − transfers sent over the period.")));
}

void CurrentAccountController::computeChart()
{
    m_timestamps.clear();
    m_balances.clear();
    double lowest = 0;
    double highest = 0;
    for (const SavingsCalc::BalancePoint& point : SavingsCalc::balancePoints(m_history, m_from, m_to)) {
        const double balance = Money::fromCents(point.cents);
        lowest = m_balances.isEmpty() ? balance : std::min(lowest, balance);
        highest = m_balances.isEmpty() ? balance : std::max(highest, balance);
        m_timestamps.append(msOf(point.date));
        m_balances.append(balance);
    }
    // An axis needs a width: one day at least.
    m_minTimeMs = msOf(m_from < m_to ? m_from : m_to.addDays(-1));
    m_maxTimeMs = msOf(m_to);

    const double range = highest - lowest;
    const double margin = range > 0 ? range * kAxisMargin : std::max(std::abs(highest) * kAxisMargin, 1.0);
    m_valueMin = m_fromZero && lowest >= 0 ? 0 : lowest - margin;
    m_valueMax = m_fromZero && highest <= 0 && lowest < 0 ? 0 : highest + margin;
}

void CurrentAccountController::computeBars()
{
    m_barLabels.clear();
    m_barIncome.clear();
    m_barSpending.clear();
    const bool byYear = monthsBetween(m_from, m_to) + 1 > kMaxMonthBars;
    const QLocale locale;
    QDate start = byYear ? QDate(m_from.year(), 1, 1) : monthStart(m_from);
    while (start <= m_to) {
        const QDate next = byYear ? start.addYears(1) : start.addMonths(1);
        const NetWorthCalc::Flows flows = NetWorthCalc::flows({m_history}, std::max(start, m_from),
                                                              std::min(next.addDays(-1), m_to));
        m_barLabels.append(byYear ? QString::number(start.year()) : locale.toString(start, QStringLiteral("MMM yy")));
        m_barIncome.append(Money::fromCents(flows.incomeCents));
        m_barSpending.append(Money::fromCents(flows.spendingCents));
        start = next;
    }
}

void CurrentAccountController::computeCategories()
{
    using Totals = QHash<QString, qint64>;
    // Category -> subcategory -> total.
    QHash<QString, Totals> income;
    QHash<QString, Totals> spending;
    for (const Data::Transaction& row : std::as_const(m_history.rows)) {
        if (!inPeriod(row) || Data::isInternalTransfer(row)) {
            continue;
        }
        const QString category = row.category.isEmpty() ? CashFlowCalc::uncategorized() : row.category;
        income[category][row.subcategory] += Money::toCents(row.credit);
        spending[category][row.subcategory] += Money::toCents(row.debit);
    }
    // The amounts above 0, the largest first.
    const auto ranked = [](const Totals& totals) {
        QVector<std::pair<QString, qint64>> list;
        for (auto it = totals.cbegin(); it != totals.cend(); ++it) {
            if (it.value() > 0) {
                list.append({it.key(), it.value()});
            }
        }
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
        return list;
    };
    const auto items = [&](const QHash<QString, Totals>& categories) {
        Totals sums;
        for (auto it = categories.cbegin(); it != categories.cend(); ++it) {
            for (const qint64 cents : it.value()) {
                sums[it.key()] += cents;
            }
        }
        QVariantList result;
        for (const auto& [name, cents] : ranked(sums)) {
            QStringList parts;
            for (const auto& [subcategory, part] : ranked(categories.value(name))) {
                parts.append(QStringLiteral("%1 %2").arg(subcategory.isEmpty() ? tr("No subcategory") : subcategory,
                                                         money(part)));
            }
            result.append(QVariantMap{{"label", name}, {"value", Money::fromCents(cents)},
                                      {"detail", parts.join(QStringLiteral(" · "))}});
        }
        return result;
    };
    m_incomeCategories = items(income);
    m_spendingCategories = items(spending);
}

void CurrentAccountController::computeOperations()
{
    m_operations.clear();
    const QHash<int, qint64> balances = SavingsCalc::balancesAfter(m_history);
    QVector<Data::Transaction> rows;
    for (const Data::Transaction& row : std::as_const(m_history.rows)) {
        if (inPeriod(row) || (m_months == 0 && !Data::bookingDate(row).isValid())) {
            rows.append(row);
        }
    }
    // Newest first. An invalid date is before every date, so it comes last.
    std::sort(rows.begin(), rows.end(), [](const Data::Transaction& a, const Data::Transaction& b) {
        const QDate dateA = Data::bookingDate(a);
        const QDate dateB = Data::bookingDate(b);
        return dateA != dateB ? dateA > dateB : a.id > b.id;
    });
    for (const Data::Transaction& row : std::as_const(rows)) {
        const qint64 net = Money::toCents(row.credit) - Money::toCents(row.debit);
        const auto balance = balances.constFind(row.id);
        QString category = row.category;
        if (Data::isInternalTransfer(row)) {
            category = tr("⇄ Internal transfer");
        } else if (!row.subcategory.isEmpty()) {
            category += QStringLiteral(" › ") + row.subcategory;
        }
        m_operations.append(QVariantMap{
            {"dateText", Fmt::dateOrDash(Data::bookingDate(row))},
            {"name", row.name.isEmpty() ? row.description : row.name},
            {"category", category.isEmpty() ? QStringLiteral("—") : category},
            {"amountText", money(net, true)},
            {"tone", net > 0 ? 1 : 0},
            {"balanceText", balance == balances.cend() ? QStringLiteral("—") : money(*balance)},
        });
    }
}
