#ifndef FINANCEDASHBOARD_CALC_PROJECTSHEET_H
#define FINANCEDASHBOARD_CALC_PROJECTSHEET_H

#include "calc/LoanCalc.h"
#include "models/Project.h"

#include <QDate>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringView>
#include <QVector>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

// ── ProjectSheet ─────────────────────────────────────────────────────────────
//
// The calculations of a project: the formulas of its lines and of its loans, its
// purchases and sales in the order of their dates, and the savings that each one
// leaves for the next. ProjectScript reads the project. No database.
//
//   250 000             a number. "3,5" and "3.5" are the same, a space groups the
//                       digits. "8 %" is 0.08
//   24 months, 2 years  a duration, in months
//   [House price]       a line of the same purchase, or the only one with this name
//   [Flat 1.price]      a line of a purchase, [sale Flat 1.price] of its sale
//   [Flat 1.total]      a figure of a purchase (EventField)
//   [Loan 1.payment]    a field of a loan. [Loan 1] is its amount
//   [#Total costs]      a figure of the project or of the app (Figure)
//   [@Livret A]         the balance of an account
//   [outlook.savings]   what the outlook gives at its end (OutlookField)
//   [Rent.savings]      the same in the situation "Rent"
//   + - * / ( )         and < > <= >= = <>, which give 1 or 0
//   MIN(1; 2)           a function (Function). ";" is between its values
//
// The names do not depend on the case or on the accents. The figures, the fields
// and the functions have an English and a French name. Both always work, so a
// change of language does not break a saved formula. A line in ProjectUnit::Money
// is rounded to the cent.
class ProjectSheet
{
public:
    enum class Figure : std::uint8_t {
        TotalCosts,
        TotalCosts2,
        TotalFunding,
        TotalFunding2,
        MonthlyIncome,
        MonthlySpending, // not known any more: an old formula with it gets an error
        NetWorth,
        SavingsToday,
        SavingsAtDate,
        AverageReturn, // a fraction
    };
    enum class EventField : std::uint8_t { Total, MonthsKept, Sale, Left, Month };
    enum class Function : std::uint8_t {
        Min, Max, Sum, If, Round, Growth, Payment, Interest, Insurance, Remaining, At,
    };
    // Of an outlook. Each one is a sum since its start, or an amount at its end.
    enum class OutlookField : std::uint8_t { Savings, Goods, Debt, NetWorth, Paid, Cost, PutAside, Gains };
    enum class LoanField : std::uint8_t { Amount, Rate, Months, Payment, Interest, Insurance, Fees, Cost, LeftToPay };

    // The name in a formula, in the language of the app: "Total costs", "MIN".
    [[nodiscard]] static QString nameOf(Figure figure);
    [[nodiscard]] static QString nameOf(Function function);
    [[nodiscard]] static QString nameOf(LoanField field);
    [[nodiscard]] static QString nameOf(EventField field);
    [[nodiscard]] static QString nameOf(OutlookField field);

    static constexpr qsizetype kMaxFormula = 500; // characters

    // The figures that do not come from the project.
    struct Outside {
        QDate today;
        QVector<double> savings; // of the accounts, after 0, 1, 2… months. The last one stays
        double monthlyIncome = 0; // typed by the user
        double netWorth = 0;
        double averageReturn = 0;
        QHash<QString, double> accounts; // balance, by normalized(name)
    };

    // A number, or why there is none (a text for the user).
    struct Value {
        double number = 0;
        QString error;
        [[nodiscard]] bool ok() const { return error.isEmpty(); }
    };
    struct LoanValue {
        LoanCalc::Loan loan;
        double fees = 0;
        double cost = 0; // interest + insurance + fees
        QString error;
        [[nodiscard]] bool ok() const { return error.isEmpty(); }
    };

    ProjectSheet(const Data::Project& project, const Outside& outside);
    ~ProjectSheet();
    ProjectSheet(ProjectSheet&&) noexcept;
    ProjectSheet& operator=(ProjectSheet&&) noexcept;
    ProjectSheet(const ProjectSheet&) = delete;
    ProjectSheet& operator=(const ProjectSheet&) = delete;

    // Buying then selling, against the other solution, over the months of the sale.
    struct Part {
        QString name;
        double value = 0;
    };
    struct Comparison {
        int sale = 0; // its step, 0: no sale or no other solution
        int months = 0;
        QVector<Part> parts; // of the cost of buying
        double buy = 0;
        double other = 0;
        QString error;
    };

    // What the user has at the end of a month of the outlook.
    struct Wealth {
        double savings = 0;
        double goods = 0; // the value of what is bought and not sold
        double debt = 0;  // of the loans
        // Since the start.
        double paid = 0;  // all of it, less the income and the money of the sales
        // What is lost: the rent, the interest, the fees, the loss on the prices… It is
        // what the net worth does not have.
        double cost = 0;
        double saved = 0; // put aside: the budget less the costs of each month
        double once = 0;  // the costs that do not come each month
        double monthly = 0; // the costs of each month, less the income
        double gains = 0;   // the return of the savings
        [[nodiscard]] double net() const { return savings + goods - debt; }
    };
    struct Outlook {
        int start = 0;          // months from today, of months.first()
        QVector<Wealth> months; // empty: no outlook, or an error
        double rate = 0;
        double budget = 0;      // of the first month
        QVector<int> marks;     // the months from today where the costs of a month change
        double lowest = 0; // of the savings, at any time
        int lowestMonth = 0;
        QString error;
    };

    // Another value for a line, or another month for an event ("and if…?").
    void setOutside(const Outside& outside);
    void setOverride(int lineId, double value);
    void setMonth(int step, int month);
    // The months of the comparison.
    void setHolding(int months);
    void clearOverrides();

    [[nodiscard]] Value line(int id) const;
    [[nodiscard]] Value total(Data::ProjectSection section, int step) const;
    [[nodiscard]] LoanValue loan(int id) const;
    // A formula of a loan. 0 for an empty one.
    [[nodiscard]] Value cell(int loanId, const QString& formula) const;

    // ── The purchases and the sales ───────────────────────────────────────────
    // Months from today. 0 for a date that is past.
    [[nodiscard]] Value month(int step) const;
    // The steps, in the order of their dates. A sale is before a purchase of the
    // same month: it can pay for it. Empty when a date has an error.
    [[nodiscard]] QVector<int> order() const;
    // The savings when the event comes: less what the purchases before it took, and
    // with the money of the sales.
    [[nodiscard]] Value available(int step) const;
    // The accounts and the extra savings that came until then, with no purchase.
    [[nodiscard]] Value savingsAt(int month) const;
    // The savings that a purchase needs: costs + loan fees − funding − loans.
    [[nodiscard]] Value ownMoney(int step) const;
    // The savings after the event.
    [[nodiscard]] Value left(int step) const;
    // What a sale gives: its price less its costs and the rest of the loans.
    [[nodiscard]] Value saleMoney(int step) const;
    // What is left to pay back at the sale.
    [[nodiscard]] Value saleDebt(int step) const;
    // What a purchase costs each month after, with no loan.
    [[nodiscard]] Value running(int step) const;
    // True for an event that is not in the situation of the project.
    [[nodiscard]] bool isSkipped(int step) const;
    // The step of the sale of a purchase, of the purchase of a sale, or 0.
    [[nodiscard]] int otherSide(int step) const;
    [[nodiscard]] Comparison comparison() const;
    // The savings, month after month, with the budget of the outlook of the project.
    // available() uses them too when the project has an outlook.
    [[nodiscard]] Outlook outlook() const;
    // The month of the end of the outlook, from today.
    [[nodiscard]] Value outlookEnd() const;
    // The outlook starts today, and its budget replaces the payments of the accounts.
    [[nodiscard]] bool fromToday() const;
    // As the outlook, with the savings only: no purchase is paid.
    [[nodiscard]] Outlook savingsOnly(int months) const;
    // The project in one of its situations, with the same first and last months as the
    // other ones.
    [[nodiscard]] const ProjectSheet& situation(int index) const;
    // A line, with the outlooks as they are at this month from today.
    [[nodiscard]] Value lineAt(int id, int month) const;
    // Why the time of a period has no value, or an empty text.
    [[nodiscard]] QString periodError(const Data::ProjectPeriod& period) const;
    // The line that has the time before the sale of the comparison, or -1: the time
    // is in the sale itself.
    [[nodiscard]] int holdingLine() const;

    // Lower case, with no accent and no space around.
    [[nodiscard]] static QString normalized(QStringView name);
    // `name` without the characters that a reference cannot have.
    [[nodiscard]] static QString cleanName(const QString& name);
    // True when `formula` is only a number (or a percentage).
    [[nodiscard]] static bool isPlainNumber(const QString& formula);
    // `formula` with the references to the line or loan `from` changed to `to`.
    [[nodiscard]] static QString renamed(const QString& formula, const QString& from, const QString& to);

private:
    struct Node;
    using NodePtr = std::shared_ptr<const Node>;
    class Parser;

    [[nodiscard]] NodePtr parsed(const QString& formula) const;
    [[nodiscard]] Value run(const Node& node) const;
    [[nodiscard]] Value runBinary(const Node& node) const;
    [[nodiscard]] Value runFunction(const Node& node) const;
    [[nodiscard]] Value reference(const Node& node) const;
    // `step`: the event of the formula. Its names are the lines of this event first.
    [[nodiscard]] Value evaluate(const QString& formula, int step) const;
    [[nodiscard]] Value eventReference(const QString& typed) const;
    [[nodiscard]] Value eventField(int step, EventField field) const;
    [[nodiscard]] Value automaticAmount(const Data::ProjectLoan& loan) const;
    [[nodiscard]] Value loanFees(const Data::ProjectLoan& loan, double amount) const;
    [[nodiscard]] int stepOf(const QString& normalizedName, bool sale) const;
    [[nodiscard]] int purchase(int number) const; // the first one is 1. Its step, or 0
    // From `start` (not in it) to `end`, in months from today. Infinite: it never comes.
    struct Window {
        double start = 0;
        double end = 0;
        int every = 0; // of Repeat::Every
        QString error;
    };
    [[nodiscard]] Window windowOf(const Data::ProjectPeriod& period) const;
    [[nodiscard]] Value monthOf(const Data::ProjectPoint& point, int step) const;
    [[nodiscard]] bool counts(const Data::ProjectPeriod& period) const; // in this situation
    // The part of its amount that a period costs in this month.
    [[nodiscard]] static double shareOf(const Data::ProjectPeriod& period, const Window& window, int month);
    [[nodiscard]] Value amountOf(const Data::ProjectPeriod& period) const;
    [[nodiscard]] Value extraAt(int month) const; // the extra savings that came until then
    [[nodiscard]] Value outlookReference(const QString& typed) const;
    [[nodiscard]] QString atKey() const;
    [[nodiscard]] double accountsAt(int month) const;
    // The month of the first event, also a skipped one.
    [[nodiscard]] Value firstEvent() const;
    // Of the outlook: this one, or today.
    [[nodiscard]] Value firstMonth() const;
    [[nodiscard]] int monthsTo(const QDate& date) const; // from today, 0 for a past date
    [[nodiscard]] Outlook computeOutlook() const;
    // The value of a purchase in the outlook, and its change a year if it has its own.
    [[nodiscard]] Value valueOf(int step, double& growth) const;
    // Runs the outlook up to `end`, or up to just before the event `stop`. The value
    // is the savings.
    [[nodiscard]] Value follow(int end, int stop, Outlook* result, bool purchases = true) const;
    [[nodiscard]] Value outlookRate() const;
    [[nodiscard]] double firstCost(int step, QString& error) const; // the price
    [[nodiscard]] int comparedSale() const;
    [[nodiscard]] Value once(const QString& key, const QString& label, const std::function<Value()>& compute) const;
    [[nodiscard]] const Data::ProjectLoan* loanNamed(const Node& node) const;
    // A loan without its fees: they are often a part of its amount.
    [[nodiscard]] LoanValue solved(int id) const;
    [[nodiscard]] Value field(const LoanValue& loan, LoanField field, const Data::ProjectLoan& entry) const;
    void reset();

    Data::Project m_project;
    Outside m_outside;
    QMultiHash<QString, int> m_lineNames; // normalized name → index
    QHash<QString, int> m_loanNames;
    QHash<int, double> m_overrides;
    QHash<int, int> m_months;
    QHash<int, int> m_delays;
    int m_start = LoanCalc::kMaxMonths;
    int m_end = -1; // of the outlook. -1: the one of the script
    bool m_nested = false; // a sheet of situation()
    mutable int m_at = -1; // the month of the outlooks in a formula. -1: their end
    mutable std::optional<Outlook> m_outlook;
    mutable std::vector<ProjectSheet> m_situations;
    mutable int m_step = 0; // of the formula that runs
    mutable QHash<QString, NodePtr> m_nodes; // by formula
    mutable QHash<QString, Value> m_values;
    mutable QHash<int, LoanValue> m_loans;
    mutable QSet<QString> m_running; // to find a formula that uses itself
};

#endif // FINANCEDASHBOARD_CALC_PROJECTSHEET_H
