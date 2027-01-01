#include "calc/NetWorthReview.h"

#include "calc/LookBackPeriod.h"

#include <algorithm>
#include <cmath>

namespace NetWorthReview {

namespace {

constexpr double kPercent = 100.0;
constexpr int kMonthsPerYear = 12;

} // namespace

double Part::returnPercent() const
{
    const qint64 base = startCents + std::max<qint64>(addedCents, 0);
    return base > 0 ? static_cast<double>(gainsCents) / static_cast<double>(base) * kPercent : std::nan("");
}

Part& Part::operator+=(const Part& other)
{
    startCents += other.startCents;
    addedCents += other.addedCents;
    gainsCents += other.gainsCents;
    return *this;
}

Part partOf(const NetWorthCalc::AccountHistory& account, const QDate& from, const QDate& to)
{
    Part part;
    part.startCents = NetWorthCalc::startCents(account, from, to);
    part.gainsCents = NetWorthCalc::gainsCents(account, from, to);
    part.addedCents = NetWorthCalc::valueCentsAt(account, to) - part.startCents - part.gainsCents;
    return part;
}

Part totalOf(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    Part total;
    for (const NetWorthCalc::AccountHistory& account : accounts) {
        total += partOf(account, from, to);
    }
    return total;
}

QVector<Point> points(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    const QDate first = NetWorthCalc::firstDate(accounts);
    if (!first.isValid() || !from.isValid() || from > to) {
        return {};
    }
    QVector<Point> result;
    for (const QDate& date : LookBackPeriod::pointDates(from > first ? from.addDays(-1) : from, to)) {
        Point point{date, 0, 0};
        for (const NetWorthCalc::AccountHistory& account : accounts) {
            const qint64 value = NetWorthCalc::valueCentsAt(account, date);
            point.valueCents += value;
            point.withoutGainsCents += value - (date < from ? 0 : NetWorthCalc::gainsCents(account, from, date));
        }
        result.append(point);
    }
    return result;
}

bool stepsAreMonths(const QDate& from, const QDate& to)
{
    return ((to.year() - from.year()) * kMonthsPerYear) + to.month() - from.month() < kMaxMonthSteps;
}

QVector<Step> steps(const QVector<NetWorthCalc::AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    QVector<Step> result;
    if (!from.isValid()) {
        return result;
    }
    const bool months = stepsAreMonths(from, to);
    for (QDate start = from; start <= to;) {
        const QDate next = months ? QDate(start.year(), start.month(), 1).addMonths(1) : QDate(start.year() + 1, 1, 1);
        const QDate end = std::min(next.addDays(-1), to);
        result.append(Step{start, end, totalOf(accounts, start, end)});
        start = next;
    }
    return result;
}

} // namespace NetWorthReview
