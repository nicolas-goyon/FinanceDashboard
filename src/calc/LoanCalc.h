#ifndef FINANCEDASHBOARD_CALC_LOANCALC_H
#define FINANCEDASHBOARD_CALC_LOANCALC_H

#include "models/Project.h"

#include <QVector>

#include <cstdint>

// ── LoanCalc ─────────────────────────────────────────────────────────────────
//
// A loan with a fixed rate and equal payments each month. The rate of a month is
// the rate of the year ÷ 12. The insurance is a part of the amount borrowed, the
// same each month until the end. Amounts in the main unit, rates as fractions
// (0.039 for 3.9 %).
namespace LoanCalc {

inline constexpr int kMonthsPerYear = 12;
inline constexpr int kMaxMonths = 600;

// The payment without insurance.
[[nodiscard]] double annuity(double amount, double rate, int months);

struct Terms {
    // The field that solve() finds. Its value here does not count.
    Data::LoanUnknown unknown = Data::LoanUnknown::Payment;
    double amount = 0;
    double rate = 0;
    double insurance = 0;
    double months = 0;
    double payment = 0; // with the insurance
};

enum class Problem : std::uint8_t {
    None,
    Rate,             // the rate or the insurance is not from 0 to 100 %
    Months,           // not from 1 to kMaxMonths
    InterestNotPaid,  // the payment is less than the interest
    TooLong,          // more than kMaxMonths
    AmountNotPaid,    // the payments are less than the amount
    RateTooHigh,      // more than 100 %
    NothingToBorrow,  // no amount: every rate is right
};

struct Loan {
    Problem problem = Problem::None;
    double amount = 0;
    double rate = 0;
    double insuranceRate = 0;
    int months = 0;
    double payment = 0;
    double totalInterest = 0;
    double totalInsurance = 0;
    double monthlyInsurance = 0;
    // After 0, 1, … `months` payments: what is left to pay back, and the interest
    // paid since the start.
    QVector<double> balance;
    QVector<double> interest;

    [[nodiscard]] double balanceAfter(int month) const;
    [[nodiscard]] double interestAfter(int month) const;
    [[nodiscard]] double insuranceAfter(int month) const;
};

[[nodiscard]] Loan solve(const Terms& terms);

} // namespace LoanCalc

#endif // FINANCEDASHBOARD_CALC_LOANCALC_H
