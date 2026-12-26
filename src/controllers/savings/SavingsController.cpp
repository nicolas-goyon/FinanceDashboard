#include "SavingsController.h"

#include "calc/InvestmentCalc.h"
#include "calc/NetWorthCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/NetWorthScope.h"
#include "controllers/savings/SavingsText.h"
#include "db/Database.h"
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
#include <optional>

using KpiHelp::explained;

namespace {
constexpr double kBalanceAxisHeadroom = 1.15; // 15% headroom above the max balance for the chart axis
constexpr double kPercent = 100.0;
// Theme.blue, green, yellow, peach: the colours of the slots.
const std::array<const char*, SavingsController::kSlots> kSlotColors = {"#89b4fa", "#a6e3a1", "#f9e2af", "#fab387"};
const QString kKpiText = QStringLiteral("#cdd6f4");
const QString kGreen = QStringLiteral("#a6e3a1");
const QString kRed = QStringLiteral("#f38ba8");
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
    qint64 paidCents = 0;
    qint64 addedThisYear = 0;
    qint64 gain = 0;
    qint64 gainThisYear = 0;
    QVector<InvestmentCalc::CashFlow> flows;
    QVector<SavingsCalc::PaidIn> paidIn;
    const QDate yearStart(today.year(), 1, 1);
    for (const NetWorthScope::ScopeAccount& account : savings) {
        const NetWorthCalc::AccountHistory& history = account.history;
        const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(history);
        totalCents += NetWorthCalc::valueCentsAt(history, today);
        paidCents += NetWorthCalc::converted(history, paid.centsAt(today));
        addedThisYear += NetWorthCalc::converted(history, paid.addedCents(yearStart, today));
        gain += NetWorthCalc::converted(history, SavingsCalc::gainCents(history, paid, QDate(), today));
        gainThisYear += NetWorthCalc::converted(history, SavingsCalc::gainCents(history, paid, yearStart, today));
        for (const InvestmentCalc::CashFlow& flow : paid.flows(today)) {
            flows.append({flow.date, NetWorthCalc::converted(history, flow.cents)});
        }
        paidIn.append(paid);
    }
    const double gainPct = InvestmentCalc::gainPercent(gain, paidCents);
    const double annualPct = InvestmentCalc::annualizedReturnPercent(flows, today, totalCents);
    const QString gainColor = gain > 0 ? kGreen : (gain < 0 ? kRed : kKpiText);
    const QString gainThisYearText = tr("%1 this year").arg(Fmt::money(Money::fromCents(gainThisYear), gainThisYear != 0));
    m_kpis = {
        explained(QVariantMap{{"label", tr("Total Savings")}, {"value", Fmt::money(Money::fromCents(totalCents))},
                    {"sub", tr("%1 account(s)").arg(savings.size())}, {"color", kKpiText}},
                  tr("What the savings accounts of your net worth hold today, with what they earned."),
                  tr("the sum of the balances. A balance is the last valuation of the account, plus the operations after it.")),
        explained(QVariantMap{{"label", tr("Money Paid In")}, {"value", Fmt::money(Money::fromCents(paidCents))},
                    {"sub", tr("%1 this year").arg(Fmt::money(Money::fromCents(addedThisYear), true))},
                    {"color", kKpiText}},
                  tr("The money that you put in your savings and that is still there, without what it earned."),
                  tr("deposits − withdrawals, without the interest. The money already on an account when its data begins counts as paid in.")),
        explained(QVariantMap{{"label", tr("Gains")}, {"value", Fmt::money(Money::fromCents(gain), gain != 0)},
                    {"sub", std::isfinite(gainPct) ? tr("%1 · %2").arg(SavingsText::percent(gainPct), gainThisYearText)
                                                   : gainThisYearText},
                    {"color", gainColor}},
                  tr("What your savings earned (or lost) since their first data: the interest, and the part of the valuations that no operation explains."),
                  tr("total savings − money paid in. In %: gains ÷ money paid in.")),
        explained(QVariantMap{{"label", tr("Return per Year")}, {"value", SavingsText::percent(annualPct)},
                    {"sub", tr("all the accounts together")},
                    {"color", std::isfinite(annualPct) ? gainColor : kKpiText}},
                  tr("The rate of a year that gives the same result. It shows after %1 days of data.")
                      .arg(InvestmentCalc::kMinAnnualizedDays),
                  tr("the yearly rate at which each deposit, from its date to today, grows to the total savings (money-weighted return).")),
    };

    // ── Ceilings ─────────────────────────────────────────────────────────────
    m_goals.clear();
    for (qsizetype i = 0; i < savings.size(); ++i) {
        const qint64 ceiling = SavingsCalc::ceilingCents(savings.at(i).account);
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

    // ── Slots: balance lines ─────────────────────────────────────────────────
    const QDate firstMonth = QDate(today.year(), today.month(), 1).addMonths(-(kMonths - 1));
    m_timestamps.clear();
    for (int m = 0; m < kMonths; ++m) {
        m_timestamps.append(static_cast<double>(firstMonth.addMonths(m).startOfDay().toMSecsSinceEpoch()));
    }
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();
    m_slots.clear();
    m_balances = QVector<QVariantList>(kSlots);
    m_balanceMax = 0;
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
    }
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

void SavingsController::buildAccountRows(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today)
{
    m_accountRows.clear();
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
        m_accountRows.append(QVariantMap{
            {"accountId", account.account.id},
            {"name", account.account.name},
            {"type", account.account.type},
            {"balanceText", Fmt::money(Money::fromCents(value), unit)},
            {"paidInText", Fmt::money(Money::fromCents(paid.centsAt(today)), unit)},
            {"gainText", Fmt::money(Money::fromCents(gain), unit, gain != 0)},
            {"gainPctText", std::isfinite(gainPct) ? SavingsText::percent(gainPct) : QString()},
            {"gainTone", gain > 0 ? 1 : (gain < 0 ? -1 : 0)},
            {"annualText", SavingsText::percent(annualPct)},
            {"ceilingText", ceiling > 0 ? QStringLiteral("%1 %").arg(QLocale().toString(std::floor(pct), 'f', 0)) : QString()},
            {"rateText", rate ? SavingsText::rate(*rate) : QString()},
            {"inNetWorth", account.account.inNetWorth},
        });
    }
}

QVariantList SavingsController::accountValues(int index) const
{
    return index >= 0 && index < m_balances.size() ? m_balances.at(index) : QVariantList();
}
