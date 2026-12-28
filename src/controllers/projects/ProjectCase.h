#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCASE_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCASE_H

#include "calc/ProjectSavings.h"
#include "calc/ProjectSheet.h"
#include "models/Project.h"

#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

// What a project reads in the rest of the app, in the main currency
// (Fmt::currency()). An account in another currency is converted
// (NetWorthScope). It is left out when the app has no rate for it.
struct ProjectContext {
    struct Account {
        int id = -1;
        QString name;
        double balance = 0;
        double ceiling = 0;      // of a savings account; 0: none
        double percent = 0;      // the rate of today of a savings account, or 0
        double usualMonthly = 0; // the usual payment on a savings account, or 0
    };
    QDate today;
    QVector<Account> accounts;
    // The average of the full months of the last year, without the internal
    // transfers.
    double monthlyIncome = 0;
    double monthlySpending = 0;
    double netWorth = 0;

    [[nodiscard]] static ProjectContext load();
    [[nodiscard]] const Account* account(int id) const;
};

// ── ProjectCase ──────────────────────────────────────────────────────────────
//
// A project with the money of its accounts over time, and its sheet at the date of
// the purchase.
class ProjectCase
{
public:
    static constexpr int kMaxMonths = 600;

    // `returns` false: as if every account earned nothing.
    ProjectCase(const Data::Project& project, const ProjectContext& context, bool returns = true);

    [[nodiscard]] const Data::Project& project() const { return m_project; }
    [[nodiscard]] ProjectSheet& sheet() { return m_sheet; }

    // From today to the purchase, 0 for a date that is past.
    [[nodiscard]] int months() const { return m_months; }
    // Moves the purchase, to compare two dates.
    void setMonths(int months);

    [[nodiscard]] double accountAt(int accountId, int month) const;
    // What does not fit under the ceiling of the account.
    [[nodiscard]] double outsideAt(int accountId, int month) const;
    [[nodiscard]] double savingsAt(int month) const;
    // The income that the user typed for this project, or the one of the app.
    [[nodiscard]] double monthlyIncome() const;
    [[nodiscard]] double monthlyPayments() const;
    // The first month when the savings are enough, for the sheet of the date of the
    // purchase.
    [[nodiscard]] std::optional<int> readyMonth() const;

private:
    struct Series {
        int accountId = -1;
        double percent = 0;
        QVector<ProjectSavings::Point> points;
    };
    [[nodiscard]] const Series* seriesOf(int accountId) const;
    [[nodiscard]] ProjectSheet::Outside outside() const;

    Data::Project m_project;
    ProjectContext m_context;
    QVector<Series> m_series;
    int m_months = 0;
    ProjectSheet m_sheet;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCASE_H
