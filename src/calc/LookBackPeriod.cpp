#include "calc/LookBackPeriod.h"

#include <algorithm>

namespace LookBackPeriod {

namespace {

constexpr int kDaysPerWeek = 7;
constexpr int kLastMonth = 12;
constexpr int kLastDay = 31;
constexpr int kDailyDays = 92;  // a point a day up to 3 months
constexpr int kMaxPoints = 260; // a weekly point for 5 years, then fewer

} // namespace

Range rangeOf(int period, const Range& own, const QDate& today)
{
    switch (period) {
    case kWhole: return {{}, today};
    case kOwn: return {own.from, own.to.isValid() ? std::min(own.to, today) : today};
    case kThisYear: return {QDate(today.year(), 1, 1), today};
    case kLastYear: return {QDate(today.year() - 1, 1, 1), QDate(today.year() - 1, kLastMonth, kLastDay)};
    default: return {today.addYears(-period), today};
    }
}

Range before(int period, const Range& range)
{
    if (!range.from.isValid() || range.from > range.to) {
        return {};
    }
    switch (period) {
    case kWhole: return {};
    case kOwn: {
        const QDate to = range.from.addDays(-1);
        return {to.addDays(-range.from.daysTo(range.to)), to};
    }
    case kThisYear:
    case kLastYear: return {range.from.addYears(-1), range.to.addYears(-1)};
    default: return {range.from.addYears(-period), range.from.addDays(-1)};
    }
}

QVector<int> choices(const QDate& first, const QDate& today)
{
    QVector<int> periods{kWhole};
    for (int years = kLongest; years > 0; --years) {
        if (first.isValid() && first < today.addYears(-years)) {
            periods.append(years);
        }
    }
    if (first.isValid() && first < QDate(today.year(), 1, 1)) {
        periods.append(kThisYear);
        periods.append(kLastYear);
    }
    periods.append(kOwn);
    return periods;
}

int usual(const QDate& first, const QDate& today, int minDays)
{
    const QDate startOfYear(today.year(), 1, 1);
    if (!first.isValid()) {
        return kWhole;
    }
    if (startOfYear.daysTo(today) >= minDays) {
        return first < startOfYear ? kThisYear : kWhole;
    }
    return first < today.addYears(-1) ? 1 : kWhole;
}

QVector<QDate> pointDates(const QDate& first, const QDate& end)
{
    const qint64 days = first.daysTo(end);
    const qint64 step = std::max<qint64>(days <= kDailyDays ? 1 : kDaysPerWeek, (days / kMaxPoints) + 1);
    QVector<QDate> dates;
    for (QDate date = first; date < end; date = date.addDays(step)) {
        dates.append(date);
    }
    dates.append(end);
    return dates;
}

} // namespace LookBackPeriod
