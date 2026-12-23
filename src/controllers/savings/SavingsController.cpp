#include "SavingsController.h"

#include "calc/NetWorthCalc.h"
#include "calc/SavingsCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/NetWorthScope.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QVariantMap>
#include <QtMinMax>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

using KpiHelp::explained;

namespace {
constexpr double kBalanceAxisHeadroom = 1.15;  // 15% headroom above the max balance for the chart axis
constexpr double kInterestAxisHeadroom = 1.25; // 25% headroom above the max interest for the chart axis
constexpr double kPercent = 100.0;
// Theme.blue, green, yellow, peach: the colours of the slots.
const std::array<const char*, SavingsController::kSlots> kSlotColors = {"#89b4fa", "#a6e3a1", "#f9e2af", "#fab387"};
const QString kKpiText = QStringLiteral("#cdd6f4");
const QString kGreen = QStringLiteral("#a6e3a1");
} // namespace

SavingsController::SavingsController(QObject* parent)
    : QObject(parent)
{
    reload();
}

void SavingsController::reload()
{
    // Every savings account, the highest balance first; the figures and the
    // charts of the page take those of the net worth.
    QVector<NetWorthScope::ScopeAccount> all;
    for (const NetWorthScope::ScopeAccount& account : NetWorthScope::load(true)) {
        if (account.group == NetWorthScope::Group::Savings) {
            all.append(account);
        }
    }
    const QDate today = QDate::currentDate();
    std::sort(all.begin(), all.end(), [&today](const auto& a, const auto& b) {
        return NetWorthCalc::valueCentsAt(a.history, today) > NetWorthCalc::valueCentsAt(b.history, today);
    });
    buildAccountRows(all, today);
    QVector<NetWorthScope::ScopeAccount> savings;
    std::copy_if(all.cbegin(), all.cend(), std::back_inserter(savings),
                 [](const NetWorthScope::ScopeAccount& account) { return account.account.inNetWorth; });
    m_hasData = !savings.isEmpty();
    m_rateNote = NetWorthScope::note(savings);
    savings = NetWorthScope::counted(savings);

    // ── KPIs ──────────────────────────────────────────────────────────────────
    qint64 totalCents = 0;
    qint64 interestThisYear = 0;
    // Money that was already on an account when its data begins is not added.
    qint64 startOfYear = 0;
    const QDate yearStart(today.year(), 1, 1);
    for (const NetWorthScope::ScopeAccount& account : savings) {
        totalCents += NetWorthCalc::valueCentsAt(account.history, today);
        interestThisYear += NetWorthCalc::converted(
            account.history, SavingsCalc::interestCents(account.history.rows, yearStart, today));
        startOfYear += NetWorthCalc::startCents(account.history, yearStart, today);
    }
    const qint64 added = totalCents - startOfYear - interestThisYear;
    m_kpis = {
        explained(QVariantMap{{"label", tr("Total Savings")}, {"value", Fmt::money(Money::fromCents(totalCents))},
                    {"sub", tr("%1 account(s)").arg(savings.size())}, {"color", kKpiText}},
                  tr("What the savings accounts of your net worth hold today."),
                  tr("the sum of the balances. A balance is the last valuation of the account, plus the operations after it.")),
        explained(QVariantMap{{"label", tr("Added This Year")}, {"value", Fmt::money(Money::fromCents(added), true)},
                    {"sub", tr("deposits − withdrawals since 1 January")},
                    {"color", added >= 0 ? kGreen : QStringLiteral("#f38ba8")}},
                  tr("How much your savings grew this year without the interest. The money already on an account when its data begins does not count; the gap between a valuation and your operations does."),
                  tr("balance today − balance on 1 January (or the first balance of an account that starts later) − interest of the year.")),
        explained(QVariantMap{{"label", tr("Interest This Year")},
                    {"value", Fmt::money(Money::fromCents(interestThisYear))},
                    {"sub", tr("the rows of interest")}, {"color", kGreen}},
                  tr("The interest that your savings accounts received this year."),
                  tr("the sum of the credits since 1 January whose category, name or description says \"interest\".")),
    };

    // ── Ceilings ─────────────────────────────────────────────────────────────
    m_goals.clear();
    for (qsizetype i = 0; i < savings.size(); ++i) {
        const qint64 ceiling = SavingsCalc::ceilingCents(savings.at(i).account.type);
        if (ceiling <= 0) {
            continue;
        }
        const qint64 value = NetWorthCalc::valueCentsAt(savings.at(i).history, today);
        const double pct = qBound(0.0, static_cast<double>(value) / static_cast<double>(ceiling), 1.0);
        m_goals.append(QVariantMap{
            {"label", QStringLiteral("%1 (%2 %)").arg(savings.at(i).account.name).arg(QLocale().toString(std::floor(pct * kPercent), 'f', 0))},
            {"currentText", Fmt::money(Money::fromCents(value))},
            {"targetText", Fmt::money(Money::fromCents(ceiling))},
            {"pct", pct},
            {"color", QString::fromLatin1(kSlotColors.at(static_cast<std::size_t>(i % kSlots)))},
        });
    }

    // ── Slots: balance lines and interest bars ───────────────────────────────
    const QDate firstMonth = QDate(today.year(), today.month(), 1).addMonths(-(kMonths - 1));
    m_timestamps.clear();
    for (int m = 0; m < kMonths; ++m) {
        m_timestamps.append(static_cast<double>(firstMonth.addMonths(m).startOfDay().toMSecsSinceEpoch()));
    }
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();
    m_yearLabels.clear();
    for (int y = kYears - 1; y >= 0; --y) {
        m_yearLabels.append(QString::number(today.year() - y));
    }
    m_slots.clear();
    m_balances = QVector<QVariantList>(kSlots);
    m_interest = QVector<QVariantList>(kSlots);
    m_balanceMax = 0;
    m_interestMax = 0;
    for (int slot = 0; slot < kSlots; ++slot) {
        if (slot >= savings.size()) {
            m_slots.append(QVariantMap{{"name", QString()}, {"color", QString::fromLatin1(kSlotColors.at(slot))}});
            continue;
        }
        const NetWorthScope::ScopeAccount& account = savings.at(slot);
        m_slots.append(QVariantMap{{"name", account.account.name}, {"color", QString::fromLatin1(kSlotColors.at(slot))}});
        for (int m = 0; m < kMonths; ++m) {
            const QDate month = firstMonth.addMonths(m);
            const QDate end = m == kMonths - 1 ? today : month.addMonths(1).addDays(-1);
            const double value = Money::fromCents(NetWorthCalc::valueCentsAt(account.history, end));
            m_balances[slot].append(value);
            m_balanceMax = qMax(m_balanceMax, value);
        }
        for (int y = kYears - 1; y >= 0; --y) {
            const int year = today.year() - y;
            const qint64 cents =
                NetWorthCalc::converted(
                    account.history, SavingsCalc::interestCents(account.history.rows, QDate(year, 1, 1), QDate(year, 12, 31)));
            m_interest[slot].append(Money::fromCents(cents));
            m_interestMax = qMax(m_interestMax, Money::fromCents(cents));
        }
    }
    m_balanceMax = m_balanceMax > 0 ? m_balanceMax * kBalanceAxisHeadroom : 1.0;
    m_interestMax = m_interestMax > 0 ? m_interestMax * kInterestAxisHeadroom : 1.0;
    emit changed();
}

void SavingsController::buildAccountRows(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today)
{
    m_accountRows.clear();
    const QDate yearStart(today.year(), 1, 1);
    for (const NetWorthScope::ScopeAccount& account : accounts) {
        const Fmt::Currency unit = Fmt::currencyFromCode(account.account.currency);
        const NetWorthCalc::AccountHistory history = account.ownHistory();
        const qint64 value = NetWorthCalc::valueCentsAt(history, today);
        const qint64 change = value - NetWorthCalc::startCents(history, yearStart, today);
        const qint64 ceiling = SavingsCalc::ceilingCents(account.account.type);
        const double pct = ceiling > 0 ? static_cast<double>(value) / static_cast<double>(ceiling) * kPercent : 0.0;
        m_accountRows.append(QVariantMap{
            {"accountId", account.account.id},
            {"name", account.account.name},
            {"type", account.account.type},
            {"balanceText", Fmt::money(Money::fromCents(value), unit)},
            {"changeText", Fmt::money(Money::fromCents(change), unit, true)},
            {"changeTone", change > 0 ? 1 : (change < 0 ? -1 : 0)},
            {"interestText", Fmt::money(Money::fromCents(
                                 SavingsCalc::interestCents(account.history.rows, yearStart, today)), unit)},
            {"ceilingText", ceiling > 0 ? QStringLiteral("%1 %").arg(QLocale().toString(std::floor(pct), 'f', 0)) : QString()},
            {"inNetWorth", account.account.inNetWorth},
        });
    }
}

QVariantList SavingsController::accountValues(int index) const
{
    return index >= 0 && index < m_balances.size() ? m_balances.at(index) : QVariantList();
}

QVariantList SavingsController::interestValues(int index) const
{
    return index >= 0 && index < m_interest.size() ? m_interest.at(index) : QVariantList();
}
