#ifndef FINANCEDASHBOARD_CALC_PROJECTSHEET_H
#define FINANCEDASHBOARD_CALC_PROJECTSHEET_H

#include "calc/LoanCalc.h"
#include "models/Project.h"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringView>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>

// ── ProjectSheet ─────────────────────────────────────────────────────────────
//
// The small spreadsheet of a project: it reads the formulas of the lines and of
// the loans, and gives their values. No database.
//
//   250 000             a number. "3,5" and "3.5" are the same, a space groups the
//                       digits. "8 %" is 0.08
//   [House price]       the value of a line
//   [Loan 1.payment]    a field of a loan. [Loan 1] is its amount
//   [#Total costs]      a figure of the project or of the app (Figure)
//   [@Livret A]         the balance of an account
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
        MonthlySpending,
        NetWorth,
        SavingsToday,
        SavingsAtDate,
        AverageReturn, // a fraction
    };
    enum class Function : std::uint8_t {
        Min, Max, Sum, If, Round, Growth, Payment, Interest, Insurance, Remaining,
    };
    enum class LoanField : std::uint8_t { Amount, Rate, Months, Payment, Interest, Insurance, Fees, Cost };

    // The name in a formula, in the language of the app: "Total costs", "MIN".
    [[nodiscard]] static QString nameOf(Figure figure);
    [[nodiscard]] static QString nameOf(Function function);
    [[nodiscard]] static QString nameOf(LoanField field);

    static constexpr qsizetype kMaxFormula = 500; // characters

    // The figures that do not come from the project.
    struct Outside {
        double monthlyIncome = 0;
        double monthlySpending = 0;
        double netWorth = 0;
        double savingsToday = 0;
        double savingsAtDate = 0;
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

    // Another date, or another value for a line ("and if the price changed?").
    void setOutside(const Outside& outside);
    void setOverride(int lineId, double value);
    void clearOverrides();

    [[nodiscard]] Value line(int id) const;
    [[nodiscard]] Value total(Data::ProjectSection section, int step = 1) const;
    [[nodiscard]] LoanValue loan(int id) const;
    // A formula of a loan. 0 for an empty one.
    [[nodiscard]] Value cell(int loanId, const QString& formula) const;
    // The savings that a step needs: costs + loan fees − funding − loans.
    [[nodiscard]] Value ownMoney(int step = 1) const;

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
    [[nodiscard]] Value evaluate(const QString& formula) const;
    [[nodiscard]] Value once(const QString& key, const QString& label, const std::function<Value()>& compute) const;
    [[nodiscard]] const Data::ProjectLoan* loanNamed(const Node& node) const;
    // A loan without its fees: they are often a part of its amount.
    [[nodiscard]] LoanValue solved(int id) const;
    [[nodiscard]] static Value field(const LoanValue& loan, LoanField field);
    void reset();

    Data::Project m_project;
    Outside m_outside;
    QHash<QString, int> m_lineNames; // normalized name → index
    QHash<QString, int> m_loanNames;
    QHash<int, double> m_overrides;
    mutable QHash<QString, NodePtr> m_nodes; // by formula
    mutable QHash<QString, Value> m_values;
    mutable QHash<int, LoanValue> m_loans;
    mutable QSet<QString> m_running; // to find a formula that uses itself
};

#endif // FINANCEDASHBOARD_CALC_PROJECTSHEET_H
