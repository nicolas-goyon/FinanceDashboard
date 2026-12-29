#ifndef FINANCEDASHBOARD_MODELS_PROJECT_H
#define FINANCEDASHBOARD_MODELS_PROJECT_H

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtTypes>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <tuple>

// ── Data::Project ────────────────────────────────────────────────────────────
//
// A project of the Projects page. Its script (a text of the user) defines all of
// it: what to buy and to sell, when, the costs, the loans and the calculations.
// calc/ProjectScript.h reads the script and fills the other fields. The app saves
// the script, the income and the accounts only (db/tables/ProjectsTable.h).
//
// The id of a line, a loan or an event is the number of its line in the script,
// from 1. So an id can change when a line is added above it.

namespace Data {

// Where a line is, and what counts it.
enum class ProjectSection : std::uint8_t {
    Assumption,  // in no total
    Result,      // in no total, shown in the presentation
    Cost,        // of a purchase
    Funding,     // pays a part of a purchase, with no loan and no savings
    Monthly,     // what a purchase costs after, each month
    Yearly,      // the same, each year
    Sale,        // of a sale: its price first, then its costs
    Alternative, // the other solution, each month (a rent)
    ExtraSavings, // money that is on no account of the app (a gift)
    Value,        // of a purchase in the outlook, if it is not its price
    Timeline,     // of a ProjectPeriod
    Graph,        // a curve or a bar of a ProjectGraph
};

enum class ProjectUnit : std::uint8_t { Money, Percent, Months, Number };

// What the app calculates in a loan, from the other fields.
enum class LoanUnknown : std::uint8_t { Payment, Duration, Rate, Amount };

// A purchase or a sale. `step` of the lines and of the loans is its place in
// Project::events, from 1. 0 is for a line of no event.
struct ProjectEvent {
    int id = -1;
    bool sale = false; // of the purchase with the same name
    QString name;
    // When: a month, or a delay (a formula, in months) after the purchase `after`.
    // With no `after`, the delay starts today.
    QDate date;
    QString after;
    QString delay;
    // Not in the situation that is calculated (ProjectScript::inSituation()).
    bool skipped = false;
};

// A moment of the timeline. The delay is a formula, in months, or empty.
struct ProjectPoint {
    enum class From : std::uint8_t {
        None,          // not in the script
        Here,          // the purchase of the period, or today
        Month,         // `date`
        Event,         // the purchase or the sale `event`
        FirstPurchase, // of the situation
    };
    From from = From::None;
    QDate date;
    QString event;
    bool sale = false;
    QString delay;
};

// When the lines under a header count: "every month after "Flat" for 12 months".
struct ProjectPeriod {
    enum class Repeat : std::uint8_t { Monthly, Yearly, Once, Every };
    enum class Flow : std::uint8_t { Cost, Income, Budget, Savings };
    int id = -1; // the line of the header
    Flow flow = Flow::Cost;
    Repeat repeat = Repeat::Monthly;
    QString every;    // of Repeat::Every, in months
    QString text;     // the header, as the user wrote it
    int step = 0;     // the purchase that has it, or 0
    int situation = 0; // the id of the situation that has it, or 0 for all
    ProjectPoint start;
    ProjectPoint end;
    QString duration; // empty: up to the end
};

// What the presentation shows: a curve for each line over time, or a bar for each line.
struct ProjectGraph {
    int id = -1;
    QString name;
    bool bars = false;
};

struct ProjectLine {
    int id = -1;
    ProjectSection section = ProjectSection::Cost;
    int step = 0;
    QString name;
    QString formula;
    ProjectUnit unit = ProjectUnit::Money;
    int part = 0; // the id of its ProjectPeriod or of its ProjectGraph, or 0
    QString note; // the comment above it or after it
};

struct ProjectLoan {
    int id = -1;
    int step = 0;
    QString name;
    LoanUnknown unknown = LoanUnknown::Payment;
    // Formulas. Empty: not in the script. With no `amount`, the loan pays what is
    // missing after the own money.
    QString amount;
    QString own; // empty: all the savings of the date
    QString rate;
    QString insurance;
    QString months;
    QString payment;    // with the insurance
    QString fees;       // an amount, or up to 100 % of the loan
    QString maxPayment; // empty: no maximum
    QDate latestEnd;    // the first day of a month; invalid: no limit

    [[nodiscard]] bool automatic() const { return amount.isEmpty() && unknown != LoanUnknown::Amount; }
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

// What the user has after some years. The budget of a month is the same in each
// situation: the money put aside plus the other solution. What the purchases do not
// cost is put aside.
struct ProjectOutlook {
    int id = -1; // -1: not in the script
    // Formulas. Empty: 10 years, nothing, the average return of the accounts, 0 %.
    QString months; // after the first purchase of the script
    QDate until;    // or up to this month
    QString saving; // put aside each month with the other solution
    // For the home and the savings, each month from today. In place of `saving`: the
    // other solution is then in the timeline.
    QString budget;
    QString rate;         // of the savings, a year
    QString growth;       // of the price of what is bought, a year
    QString costGrowth;   // of the other costs, a year
    QString budgetGrowth; // a year

    [[nodiscard]] bool exists() const { return id > 0; }
};

// The project with some of its purchases, or with other assumptions.
struct ProjectSituation {
    struct Change {
        int id = -1;
        QString name; // of an assumption
        QString formula;
    };
    int id = -1;
    QString name;
    bool all = true;       // of the purchases
    QStringList purchases; // if not all. Empty: none
    int purchasesId = -1;  // the line that has them
    QVector<Change> changes;
};

// A line of the script that the app cannot use.
struct ProjectProblem {
    int line = 0; // from 1
    QString text;
};

struct Project {
    int id = -1;
    QString script;
    // The monthly income at that time, typed by the user. Nothing: the one of the app.
    std::optional<qint64> incomeCents;
    QVector<ProjectAccount> accounts;

    // From the script.
    QString name;
    QVector<ProjectEvent> events;
    QVector<ProjectLine> lines;
    QVector<ProjectLoan> loans;
    QString alternative; // the name of the other solution
    ProjectOutlook outlook;
    QVector<ProjectSituation> situations;
    QVector<ProjectPeriod> periods;
    QVector<ProjectGraph> graphs;
    int situation = 0; // the id of the one that is calculated (ProjectScript::inSituation())
    QVector<ProjectProblem> problems;

    friend bool operator==(const Project& a, const Project& b)
    {
        return std::tie(a.id, a.script, a.incomeCents, a.accounts) == std::tie(b.id, b.script, b.incomeCents, b.accounts);
    }
};

inline constexpr qsizetype kMaxProjectScript = 50000; // characters
inline constexpr double kMaxProjectPercent = 100.0;

[[nodiscard]] inline bool isValidProjectAccount(const ProjectAccount& account)
{
    return account.accountId >= 0 && account.keepCents >= 0 && account.monthlyCents >= 0
        && std::isfinite(account.percent) && account.percent >= 0 && account.percent <= kMaxProjectPercent;
}

// A script with errors is valid: the user can finish it later.
[[nodiscard]] inline bool isValidProject(const Project& project)
{
    return !project.script.trimmed().isEmpty() && project.script.size() <= kMaxProjectScript && project.incomeCents.value_or(0) >= 0
        && std::all_of(project.accounts.cbegin(), project.accounts.cend(), isValidProjectAccount);
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_PROJECT_H
