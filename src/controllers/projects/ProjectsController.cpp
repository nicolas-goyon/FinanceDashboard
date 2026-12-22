#include "ProjectsController.h"

#include "controllers/common/KpiHelp.h"
#include "utils/Formatter.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtMinMax>
#include <QtNumeric>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)
#include <cmath>
#include <cstdint>

using KpiHelp::explained;

namespace {

QVariantMap kpi(const QString& label, const QString& value,
                const QString& sub = {}, const QString& color = "#cdd6f4")
{
    return { { "label", label }, { "value", value },
             { "sub", sub }, { "color", color } };
}

// Standard annuity formula: monthly payment for principal P, annual rate r
// (fraction), n monthly payments. r == 0 → simple division.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — private helper, both
// call sites below pass local variables already named principal/rate matching
// these params, so a swap isn't a realistic mistake in practice.
double annuityMonthly(double principal, double annualRate, int months)
{
    if (months <= 0) { return 0.0; }
    const double monthlyRate = annualRate / 12.0;
    if (monthlyRate <= 0.0) { return principal / months; }
    return principal * monthlyRate / (1.0 - std::pow(1.0 + monthlyRate, -months));
}

// MOCK seed projects (user can add real ones via addProject(), not persisted).
constexpr double kHouseDepositTarget = 40000;
constexpr double kHouseDepositEarmarked = 12500;
constexpr double kHouseDepositMonthly = 600;
constexpr int    kHouseDepositTargetYears = 3;
constexpr double kCarTarget = 15000;
constexpr int    kCarTargetMonths = 15;
constexpr double kCarEarmarked = 6200;
constexpr double kCarMonthly = 300;
constexpr double kChartMaxHeadroom = 1.15; // 15% headroom above the target/projection for the chart axis
constexpr double kSampleLoan = 10000.0;    // the loan of the simulator when there is no gap
// A contribution below half a cent shows as "0,00 €": it counts as none.
constexpr double kMinContribution = 0.005;
// 100 years. A later completion counts as never, and the month counts stay
// far from the range of int (#41).
constexpr int kMaxMonths = 1200;

bool hasContribution(double monthly)
{
    return monthly >= kMinContribution;
}

// When a project reaches its target at its monthly contribution (#41).
struct Completion {
    enum class State : std::uint8_t { Reached, Never, OnDate };
    State state;
    QDate date; // OnDate only: the first day of that month
};

Completion completionOf(double target, double earmarked, double monthly, const QDate& today)
{
    const double remaining = target - earmarked;
    if (remaining <= 0.0) {
        return {Completion::State::Reached, {}};
    }
    if (!hasContribution(monthly)) {
        return {Completion::State::Never, {}}; // no contribution: the target is never reached
    }
    const double months = std::ceil(remaining / monthly);
    if (months > kMaxMonths) {
        return {Completion::State::Never, {}};
    }
    return {Completion::State::OnDate, QDate(today.year(), today.month(), 1).addMonths(static_cast<int>(months))};
}

QString completionText(const Completion& completion, const QString& dateFormat)
{
    switch (completion.state) {
        case Completion::State::Reached: return QCoreApplication::translate("ProjectsController", "Reached");
        case Completion::State::Never:   return QCoreApplication::translate("ProjectsController", "Never");
        case Completion::State::OnDate:  break;
    }
    return QLocale().toString(completion.date, dateFormat);
}

} // namespace

ProjectsController::ProjectsController(QObject* parent)
    : QObject(parent)
{
    const QDate today = QDate::currentDate();

    // MOCK: seed projects (user can add real ones via addProject(), not persisted)
    m_projects = {
        { tr("House deposit"), kHouseDepositTarget, today.addYears(kHouseDepositTargetYears),
          kHouseDepositEarmarked, kHouseDepositMonthly },
        { tr("New car"),       kCarTarget, today.addMonths(kCarTargetMonths), kCarEarmarked, kCarMonthly },
    };
    for (const Project& project : m_projects) {
        m_projectNames.append(project.name);
    }

    rebuildCards();
    recomputeProject();
}

void ProjectsController::rebuildCards()
{
    const QDate today = QDate::currentDate();
    m_projectCards.clear();

    for (const Project& project : m_projects) {
        const int monthsToTarget =
            qMax(1, ((project.targetDate.year() - today.year()) * 12)
                        + project.targetDate.month() - today.month());
        const double projectedAtTarget = project.earmarked + (project.monthly * monthsToTarget);
        const double gap = qMax(0.0, project.target - projectedAtTarget);
        const Completion completion = completionOf(project.target, project.earmarked, project.monthly, today);

        m_projectCards.append(QVariantMap{
            { "name",           project.name },
            { "targetText",     Fmt::money(project.target) },
            { "earmarkedText",  Fmt::money(project.earmarked) },
            { "monthlyText",    tr("%1/mo").arg(Fmt::money(project.monthly)) },
            { "completionText", completionText(completion, QStringLiteral("MMM yyyy")) },
            { "targetDateText", QLocale().toString(project.targetDate, QStringLiteral("MMM yyyy")) },
            { "progressPct",    qBound(0.0, project.earmarked / project.target, 1.0) },
            { "gapText",        gap > 0 ? Fmt::money(gap) : QStringLiteral("—") },
            { "onTrack",        gap <= 0 },
        });
    }

    emit projectsChanged();
}

bool ProjectsController::addProject(const QString& name, double target,
                                    int monthsToTarget, double earmarked,
                                    double monthly)
{
    // Not a number or an infinity ("Infinity" is a number for parseFloat()),
    // and a target date more than 100 years away, are refused too (#41).
    if (name.trimmed().isEmpty() || !std::isfinite(target) || target <= 0 || monthsToTarget < 1
        || monthsToTarget > kMaxMonths || !std::isfinite(earmarked) || !std::isfinite(monthly)) {
        return false;
    }

    const QDate today = QDate::currentDate();
    m_projects.append(Project{
        name.trimmed(), target,
        QDate(today.year(), today.month(), 1).addMonths(monthsToTarget),
        qMax(0.0, earmarked), qMax(0.0, monthly),
    });
    m_projectNames.append(name.trimmed());

    rebuildCards();

    // Select the new project so the detail view shows it.
    m_currentProject = static_cast<int>(m_projects.size()) - 1;
    recomputeProject();
    return true;
}

void ProjectsController::setCurrentProject(int index)
{
    if (index < 0 || index >= m_projects.size() || index == m_currentProject) {
        return;
    }
    m_currentProject = index;
    recomputeProject();
}

void ProjectsController::setLoanRatePct(double pct)
{
    if (pct < 0 || qFuzzyCompare(pct, m_loanRatePct)) { return; }
    m_loanRatePct = pct;
    recomputeLoan();
}

void ProjectsController::recomputeProject()
{
    const Project& project = m_projects.at(m_currentProject);
    const QDate today = QDate::currentDate();

    // ── Projection: current earmarked + monthly contribution until target date
    m_projTimestamps.clear();
    m_projValues.clear();

    const int monthsToTarget =
        qMax(1, ((project.targetDate.year() - today.year()) * 12)
                    + project.targetDate.month() - today.month());

    double amount = project.earmarked;
    const double projectedAtTarget = project.earmarked + (project.monthly * monthsToTarget);
    for (int monthIdx = 0; monthIdx <= monthsToTarget; ++monthIdx) {
        const QDate month = QDate(today.year(), today.month(), 1).addMonths(monthIdx);
        m_projTimestamps.append(static_cast<double>(month.startOfDay().toMSecsSinceEpoch()));
        m_projValues.append(amount);
        amount += project.monthly;
    }

    m_targetAmount = project.target;
    m_chartMax   = qMax(project.target, projectedAtTarget) * kChartMaxHeadroom;
    m_minTimeMs  = m_projTimestamps.first().toDouble();
    m_maxTimeMs  = m_projTimestamps.last().toDouble();
    m_fundingGap = qMax(0.0, project.target - projectedAtTarget);

    // Projected completion date at current rate (ignoring the target date)
    const Completion completion = completionOf(project.target, project.earmarked, project.monthly, today);
    m_targetReached  = completion.state == Completion::State::Reached;
    m_completionText = completionText(completion, QStringLiteral("MMMM yyyy"));

    m_kpis = {
        // Earmarked above the target: nothing is needed, not a negative amount (#41).
        explained(kpi(tr("Still Needed"), Fmt::money(qMax(0.0, project.target - project.earmarked)),
            tr("of %1").arg(Fmt::money(project.target))),
                  tr("What you still have to save to reach the target."),
                  tr("target − amount already saved, never below 0.")),
        explained(kpi(tr("Projected Completion"), m_completionText,
            tr("at %1 / month").arg(Fmt::money(project.monthly))),
                  tr("The month when you reach the target if you keep the same monthly contribution."),
                  tr("amount still needed ÷ monthly contribution, rounded up to a whole number of months.")),
        explained(kpi(tr("Gap at Target Date"),
            m_fundingGap > 0 ? Fmt::money(m_fundingGap) : tr("None"),
            QLocale().toString(project.targetDate, QStringLiteral("MMMM yyyy")),
            m_fundingGap > 0 ? "#f38ba8" : "#a6e3a1"),
                  tr("What you will still miss on the target date with the same monthly contribution."),
                  tr("target − (amount already saved + monthly contribution × months until the target date).")),
    };

    emit projectChanged();
    recomputeLoan();
}

void ProjectsController::recomputeLoan()
{
    // Simulate borrowing the funding gap (or a nominal 10 k€ if there is none,
    // so the simulator stays usable).
    const double principal = m_fundingGap > 0 ? m_fundingGap : kSampleLoan;
    const double rate = m_loanRatePct / 100.0;

    m_loanScenarios.clear();
    for (const int years : { 10, 15, 20 }) {
        const int numPayments = years * 12;
        const double monthly = annuityMonthly(principal, rate, numPayments);
        const double totalCost = monthly * numPayments;
        m_loanScenarios.append(QVariantMap{
            { "label", tr("%1 years @ %2 %").arg(years).arg(QLocale().toString(m_loanRatePct, 'f', 2)) },
            { "monthly",       Fmt::money(monthly) },
            { "totalInterest", Fmt::money(totalCost - principal) },
            { "totalCost",     Fmt::money(totalCost) },
        });
    }

    // "Save longer vs borrow now" — months needed to save the gap vs the
    // interest cost of the middle (15-year) scenario. With no gap, or no
    // monthly contribution, a text of its own: not "the 10 000 € gap" or
    // "~0 more months" (#41).
    const Project& project = m_projects.at(m_currentProject);
    const double interest15y =
        (annuityMonthly(principal, rate, 180) * 180) - principal;

    if (m_fundingGap <= 0) {
        const QString reached = m_targetReached
            ? tr("The earmarked amount already covers the target.")
            : tr("At %1/month, the target is reached in %2.").arg(Fmt::money(project.monthly), m_completionText);
        m_saveVsBorrowText =
            tr("There is no gap. %1 The loan scenarios borrow a sample amount of %2.")
                .arg(reached, Fmt::money(principal));
    } else if (!hasContribution(project.monthly)) {
        m_saveVsBorrowText =
            tr("With no monthly contribution, saving does not close the %1 gap. "
               "Borrowing it today over 15 years costs %2 in interest.")
                .arg(Fmt::money(principal), Fmt::money(interest15y));
    } else if (std::ceil(principal / project.monthly) > kMaxMonths) {
        m_saveVsBorrowText =
            tr("Saving the %1 gap at %2/month takes more than %3 years. "
               "Borrowing it today over 15 years costs %4 in interest.")
                .arg(Fmt::money(principal), Fmt::money(project.monthly))
                .arg(kMaxMonths / 12)
                .arg(Fmt::money(interest15y));
    } else {
        const auto monthsToSaveGap = static_cast<int>(std::ceil(principal / project.monthly));
        m_saveVsBorrowText =
            tr("Saving the %1 gap at %2/month takes ~%3 more months. "
               "Borrowing it today over 15 years costs %4 in interest.")
                .arg(Fmt::money(principal))
                .arg(Fmt::money(project.monthly))
                .arg(monthsToSaveGap)
                .arg(Fmt::money(interest15y));
    }

    emit loanChanged();
}
