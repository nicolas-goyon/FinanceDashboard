#include "Periods.h"

#include <algorithm>

namespace {

// How many months between a day and the day it is compared with.
int shift(int months)
{
    constexpr int kMonthsPerYear = 12;
    switch (months) {
    case Periods::kThisYear: return kMonthsPerYear;
    case Periods::kThisMonth: return 1;
    default: return months;
    }
}

} // namespace

namespace Periods {

int bounded(int months, int highest)
{
    return std::clamp(months, kThisMonth, highest);
}

QDate firstDay(int months, const QDate& today)
{
    switch (months) {
    case kAll: return {};
    case kThisYear: return {today.year(), 1, 1};
    case kThisMonth: return {today.year(), today.month(), 1};
    default: return today.addMonths(-months);
    }
}

QDate eve(int months, const QDate& today)
{
    const QDate first = firstDay(months, today);
    return months == kThisYear || months == kThisMonth ? first.addDays(-1) : first;
}

QDate before(int months, const QDate& day)
{
    return months == kAll ? QDate() : day.addMonths(-shift(months));
}

QDate after(int months, const QDate& day)
{
    return months == kAll ? QDate() : day.addMonths(shift(months));
}

} // namespace Periods
