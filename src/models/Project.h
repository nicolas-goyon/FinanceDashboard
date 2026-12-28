#ifndef FINANCEDASHBOARD_MODELS_PROJECT_H
#define FINANCEDASHBOARD_MODELS_PROJECT_H

#include <QDate>
#include <QString>
#include <QVector>
#include <QtTypes>

#include <cmath>
#include <cstdint>
#include <optional>
#include <tuple>

// ── Data::Project ────────────────────────────────────────────────────────────
//
// A project of the Projects page: a small sheet (lines with formulas), the loans,
// and the accounts that pay for it. The rows of the tables `projects`,
// `project_lines`, `project_loans` and `project_accounts`
// (db/tables/ProjectsTable.h). The formulas are the text that the user typed
// (calc/ProjectSheet.h reads them).

namespace Data {

// The style gives the first lines of a project (ProjectTemplates). After that it
// is only a label.
enum class ProjectStyle : std::uint8_t { Generic, Small, Large, TwoSteps };

// Where a line is, and what counts it.
enum class ProjectSection : std::uint8_t {
    Assumption, // in no total
    Cost,       // in the total of the costs
    Funding,    // pays a part of the costs, with no loan and no savings
    Result,     // in no total, shown in the presentation
    Buy,        // what buying costs, for the comparison with a rent
    Rent,       // what renting costs
};

enum class ProjectUnit : std::uint8_t { Money, Percent, Months, Number };

// What the app calculates in a loan, from the other fields.
enum class LoanUnknown : std::uint8_t { Payment, Duration, Rate, Amount };

struct ProjectLine {
    // Unique in its project, for the lines and the loans together. Not saved: the
    // table gives it when it reads the project.
    int id = -1;
    ProjectSection section = ProjectSection::Cost;
    int step = 1; // 2: the second purchase of ProjectStyle::TwoSteps
    QString name;
    QString formula;
    ProjectUnit unit = ProjectUnit::Money;
    bool holding = false; // the months before the resale: the comparison moves this line

    friend bool operator==(const ProjectLine& a, const ProjectLine& b)
    {
        return std::tie(a.id, a.section, a.step, a.name, a.formula, a.unit, a.holding)
            == std::tie(b.id, b.section, b.step, b.name, b.formula, b.unit, b.holding);
    }
};

struct ProjectLoan {
    int id = -1; // as ProjectLine::id
    int step = 1;
    QString name;
    LoanUnknown unknown = LoanUnknown::Payment;
    // Formulas. The one of `unknown` does not count.
    QString amount;
    QString rate;
    QString insurance;
    QString months;
    QString payment; // with the insurance
    QString fees;
    QString maxPayment; // empty: no maximum
    QDate latestEnd;    // the first day of a month; invalid: no limit

    friend bool operator==(const ProjectLoan& a, const ProjectLoan& b)
    {
        return std::tie(a.id, a.step, a.name, a.unknown, a.amount, a.rate, a.insurance, a.months, a.payment, a.fees, a.maxPayment, a.latestEnd)
            == std::tie(b.id, b.step, b.name, b.unknown, b.amount, b.rate, b.insurance, b.months, b.payment, b.fees, b.maxPayment, b.latestEnd);
    }
};

struct ProjectAccount {
    int accountId = -1;
    qint64 keepCents = 0;    // stays on the account
    double percent = 0;      // return a year
    qint64 monthlyCents = 0; // payment at the end of each month

    friend bool operator==(const ProjectAccount& a, const ProjectAccount& b)
    {
        return std::tie(a.accountId, a.keepCents, a.percent, a.monthlyCents)
            == std::tie(b.accountId, b.keepCents, b.percent, b.monthlyCents);
    }
};

struct Project {
    int id = -1;
    QString name;
    ProjectStyle style = ProjectStyle::Generic;
    QDate date; // of the purchase: the first day of a month
    // The monthly income at that time, typed by the user. Nothing: the one of the app.
    std::optional<qint64> incomeCents;
    QVector<ProjectLine> lines;
    QVector<ProjectLoan> loans;
    QVector<ProjectAccount> accounts;

    friend bool operator==(const Project& a, const Project& b)
    {
        return std::tie(a.id, a.name, a.style, a.date, a.incomeCents, a.lines, a.loans, a.accounts)
            == std::tie(b.id, b.name, b.style, b.date, b.incomeCents, b.lines, b.loans, b.accounts);
    }
};

inline constexpr double kMaxProjectPercent = 100.0;

[[nodiscard]] inline bool isValidProjectAccount(const ProjectAccount& account)
{
    return account.accountId >= 0 && account.keepCents >= 0 && account.monthlyCents >= 0
        && std::isfinite(account.percent) && account.percent >= 0 && account.percent <= kMaxProjectPercent;
}

[[nodiscard]] inline bool isValidProject(const Project& project)
{
    if (project.name.trimmed().isEmpty() || !project.date.isValid() || project.incomeCents.value_or(0) < 0) {
        return false;
    }
    for (const ProjectLine& line : project.lines) {
        if (line.name.trimmed().isEmpty()) {
            return false;
        }
    }
    for (const ProjectLoan& loan : project.loans) {
        if (loan.name.trimmed().isEmpty()) {
            return false;
        }
    }
    for (const ProjectAccount& account : project.accounts) {
        if (!isValidProjectAccount(account)) {
            return false;
        }
    }
    return true;
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_PROJECT_H
