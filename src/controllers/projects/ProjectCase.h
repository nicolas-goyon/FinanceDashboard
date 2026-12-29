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
// A project with the money of its accounts over time, and its sheet.
class ProjectCase
{
public:
    static constexpr int kMaxMonths = 600;

    // The project in the situation number `index` of its script, or as it is when it has none.
    [[nodiscard]] static Data::Project inSituation(const Data::Project& project, int index);

    // `returns` false: as if every account earned nothing.
    ProjectCase(const Data::Project& project, const ProjectContext& context, bool returns = true);

    [[nodiscard]] const Data::Project& project() const { return m_project; }
    [[nodiscard]] ProjectSheet& sheet() { return m_sheet; }
    [[nodiscard]] const ProjectSheet& sheet() const { return m_sheet; }

    // The step of the first purchase of the script that is in the situation, or 0.
    [[nodiscard]] int firstPurchase() const { return m_first; }
    // From today to the first purchase, 0 for a date that is past.
    [[nodiscard]] int months() const { return m_months; }
    // Moves the first purchase, and what comes after it, to compare two dates.
    void setMonths(int months);

    [[nodiscard]] double accountAt(int accountId, int month) const;
    // What does not fit under the ceiling of the account.
    [[nodiscard]] double outsideAt(int accountId, int month) const;
    // The accounts and the extra savings of the script, with no purchase. When the outlook
    // starts today, its budget replaces the monthly payments of the accounts.
    [[nodiscard]] double savingsAt(int month) const;
    [[nodiscard]] double extraAt(int month) const; // the extra savings that came until then
    // The return of the savings until this month. 0 when the outlook does not start today.
    [[nodiscard]] double gainsAt(int month) const;
    // The income that the user typed for this project, or the one of the app.
    [[nodiscard]] double monthlyIncome() const;
    [[nodiscard]] double monthlyPayments() const;
    // What the user must correct, in the order of the script: the lines that it cannot
    // read, then the formulas with no value. An error that comes from another line is
    // there once.
    [[nodiscard]] QVector<Data::ProjectProblem> problems() const;
    // The months when a loan is paid, from its first payment to the last one, or to
    // the sale. Both are months from today.
    struct Span {
        int first = 0;
        int last = -1;
    };
    [[nodiscard]] Span paidMonths(const Data::ProjectLoan& loan) const;
    // The highest sum of the payments of the loans in one month.
    [[nodiscard]] double highestPayment() const;
    // The first month when the savings are enough for the first purchase.
    [[nodiscard]] std::optional<int> readyMonth() const;

private:
    [[nodiscard]] double accountsAt(int month) const;
    // Only when the outlook starts today.
    [[nodiscard]] const ProjectSheet::Wealth* plannedAt(int month) const;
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
    int m_first = 0;
    int m_months = 0;
    ProjectSheet m_sheet;
    mutable std::optional<ProjectSheet::Outlook> m_planned;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCASE_H
