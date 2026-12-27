#include "LoanCalc.h"

#include <algorithm>
#include <cmath>

using Data::LoanUnknown;

namespace LoanCalc {

namespace {

constexpr double kTiny = 1e-9;
constexpr int kRateSteps = 80; // halvings of 0…100 %: far below a rounding of the text

bool isShare(double value)
{
    return std::isfinite(value) && value >= 0 && value <= 1;
}

Loan failed(Problem problem)
{
    Loan loan;
    loan.problem = problem;
    return loan;
}

void fillSchedule(Loan& loan)
{
    const double credit = loan.payment - loan.monthlyInsurance;
    double left = loan.amount;
    double paid = 0;
    loan.balance = {left};
    loan.interest = {0.0};
    loan.balance.reserve(loan.months + 1);
    loan.interest.reserve(loan.months + 1);
    for (int month = 1; month <= loan.months; ++month) {
        const double interest = left * loan.rate / kMonthsPerYear;
        paid += interest;
        // The last payment is what is left.
        left = month == loan.months ? 0.0 : std::max(0.0, left + interest - credit);
        loan.balance.append(left);
        loan.interest.append(paid);
    }
    loan.totalInterest = paid;
    loan.totalInsurance = loan.monthlyInsurance * loan.months;
}

} // namespace

double annuity(double amount, double rate, int months)
{
    if (months <= 0) {
        return 0;
    }
    const double monthly = rate / kMonthsPerYear;
    if (monthly <= kTiny) {
        return amount / months;
    }
    return amount * monthly / (1.0 - std::pow(1.0 + monthly, -months));
}

double Loan::balanceAfter(int month) const
{
    return balance.isEmpty() ? 0 : balance.at(std::clamp<qsizetype>(month, 0, balance.size() - 1));
}

double Loan::interestAfter(int month) const
{
    return interest.isEmpty() ? 0 : interest.at(std::clamp<qsizetype>(month, 0, interest.size() - 1));
}

double Loan::insuranceAfter(int month) const
{
    return monthlyInsurance * std::clamp(month, 0, months);
}

Loan solve(const Terms& terms)
{
    Loan loan;
    loan.amount = std::max(0.0, terms.amount);
    loan.rate = terms.rate;
    loan.insuranceRate = terms.insurance;
    loan.payment = terms.payment;
    if (!isShare(terms.insurance) || (terms.unknown != LoanUnknown::Rate && !isShare(terms.rate))) {
        return failed(Problem::Rate);
    }
    if (terms.unknown != LoanUnknown::Duration) {
        const double months = std::round(terms.months);
        if (!(months >= 1 && months <= kMaxMonths)) {
            return failed(Problem::Months);
        }
        loan.months = static_cast<int>(months);
    }
    const double insurance = terms.insurance / kMonthsPerYear;

    switch (terms.unknown) {
    case LoanUnknown::Payment:
        loan.payment = annuity(loan.amount, loan.rate, loan.months) + (loan.amount * insurance);
        break;
    case LoanUnknown::Amount:
        loan.amount = std::max(0.0, terms.payment) / (annuity(1.0, loan.rate, loan.months) + insurance);
        loan.payment = std::max(0.0, terms.payment);
        break;
    case LoanUnknown::Duration: {
        const double credit = terms.payment - (loan.amount * insurance);
        const double interest = loan.amount * loan.rate / kMonthsPerYear;
        if (credit <= interest) {
            return failed(Problem::InterestNotPaid);
        }
        const double months = loan.rate / kMonthsPerYear > kTiny
            ? -std::log(1.0 - (interest / credit)) / std::log(1.0 + (loan.rate / kMonthsPerYear))
            : loan.amount / credit;
        if (months > kMaxMonths) {
            return failed(Problem::TooLong);
        }
        loan.months = std::max(1, static_cast<int>(std::ceil(months - kTiny)));
        break;
    }
    case LoanUnknown::Rate: {
        const double credit = terms.payment - (loan.amount * insurance);
        if (loan.amount <= 0) {
            return failed(Problem::NothingToBorrow);
        }
        if (credit * loan.months < loan.amount - kTiny) {
            return failed(Problem::AmountNotPaid);
        }
        if (annuity(loan.amount, 1.0, loan.months) < credit) {
            return failed(Problem::RateTooHigh);
        }
        double low = 0;
        double high = 1;
        for (int step = 0; step < kRateSteps; ++step) {
            const double middle = (low + high) / 2;
            (annuity(loan.amount, middle, loan.months) < credit ? low : high) = middle;
        }
        loan.rate = (low + high) / 2;
        break;
    }
    }
    loan.monthlyInsurance = loan.amount * insurance;
    fillSchedule(loan);
    return loan;
}

} // namespace LoanCalc
