#include "Forecast.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr double kPercent = 100.0;
constexpr int kSearchSteps = 60;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

} // namespace

namespace Forecast {

double valueAfter(double startCents, double monthlyCents, double annualPercent, int months)
{
    const double growth = std::pow(1.0 + (annualPercent / kPercent), 1.0 / kMonthsPerYear);
    double value = startCents;
    for (int month = 0; month < months; ++month) {
        value = (value * growth) + monthlyCents;
    }
    return value;
}

double rateFor(double startCents, double monthlyCents, int months, double endCents)
{
    // The last payment has no return: one month of payments alone has no rate.
    if (months <= 0 || (startCents <= 0 && (monthlyCents <= 0 || months < 2))) {
        return kNaN;
    }
    double low = kMinRate;
    double high = kMaxRate;
    for (int step = 0; step < kSearchSteps; ++step) {
        const double middle = (low + high) / 2.0;
        (valueAfter(startCents, monthlyCents, middle, months) < endCents ? low : high) = middle;
    }
    return (low + high) / 2.0;
}

double paymentFor(double startCents, double annualPercent, int months, double endCents)
{
    if (months <= 0) {
        return kNaN;
    }
    // The value moves in a straight line with the payment.
    const double without = valueAfter(startCents, 0, annualPercent, months);
    const double each = valueAfter(0, 1, annualPercent, months);
    return std::max(0.0, (endCents - without) / each);
}

double percentile(const QVector<double>& sorted, double share)
{
    const double place = std::clamp(share, 0.0, 1.0) * static_cast<double>(sorted.size() - 1);
    const auto before = static_cast<qsizetype>(place);
    const qsizetype after = std::min(before + 1, sorted.size() - 1);
    return sorted.at(before) + ((sorted.at(after) - sorted.at(before)) * (place - static_cast<double>(before)));
}

double Replay::shareUnder(double cents) const
{
    if (ends.isEmpty()) {
        return 0;
    }
    const auto under = std::lower_bound(ends.cbegin(), ends.cend(), cents) - ends.cbegin();
    return static_cast<double>(under) / static_cast<double>(ends.size());
}

Replay replay(double startCents, double monthlyCents, int months, const QVector<double>& monthlyPrices)
{
    Replay result;
    const qsizetype periods = monthlyPrices.size() - months;
    if (months < 0 || periods <= 0) {
        return result;
    }
    result.periods = static_cast<int>(periods);
    // The value of each period, moved on by one month at each step.
    QVector<double> values(periods, startCents);
    QVector<double> sorted;
    for (int month = 0; month <= months; ++month) {
        if (month > 0) {
            for (qsizetype start = 0; start < periods; ++start) {
                const double change = monthlyPrices.at(start + month) / monthlyPrices.at(start + month - 1);
                values[start] = (values.at(start) * change) + monthlyCents;
            }
        }
        sorted = values;
        std::sort(sorted.begin(), sorted.end());
        result.worse.append(percentile(sorted, kWorseShare));
        result.better.append(percentile(sorted, kBetterShare));
    }
    result.ends = sorted;
    return result;
}

double longTermPercent(const QVector<double>& monthlyPrices)
{
    constexpr int kMonths = kLongTermYears * kMonthsPerYear;
    QVector<double> rates;
    for (qsizetype start = 0; start + kMonths < monthlyPrices.size(); ++start) {
        const double change = monthlyPrices.at(start + kMonths) / monthlyPrices.at(start);
        rates.append((std::pow(change, 1.0 / kLongTermYears) - 1.0) * kPercent);
    }
    if (rates.isEmpty()) {
        return kNaN;
    }
    std::sort(rates.begin(), rates.end());
    return percentile(rates, 0.5);
}

SameAsNow sameAsNow(double marketPercent, double yourPercent, double indexPercent, int ageDays)
{
    SameAsNow result;
    result.marketPercent = marketPercent;
    if (std::isfinite(yourPercent) && std::isfinite(indexPercent)) {
        result.leadPoints = yourPercent - indexPercent;
        result.leadShare = std::clamp(static_cast<double>(ageDays) / kFullLeadDays, 0.0, 1.0);
    }
    return result;
}

} // namespace Forecast
