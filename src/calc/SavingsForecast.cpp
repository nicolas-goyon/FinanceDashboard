#include "calc/SavingsForecast.h"

#include "calc/SavingsCalc.h"
#include "utils/Money.h"

#include <algorithm>

namespace {

constexpr double kPercent = 100.0;
constexpr int kSecondFortnight = 16; // its first day

double interestOf(double cents, double percent)
{
    return cents * percent / kPercent / SavingsForecast::kFortnightsPerYear;
}

QDate monthEnd(const QDate& date)
{
    return {date.year(), date.month(), date.daysInMonth()};
}

} // namespace

namespace SavingsForecast {

std::optional<double> percentAt(const QVector<Data::SavingsRate>& rates, const QDate& date)
{
    const Data::SavingsRate* found = nullptr;
    for (const Data::SavingsRate& rate : rates) {
        if (rate.since <= date && (found == nullptr || rate.since > found->since)) {
            found = &rate;
        }
    }
    return found == nullptr ? std::nullopt : std::optional(found->percent);
}

QDate fortnightStart(const QDate& date)
{
    return {date.year(), date.month(), date.day() < kSecondFortnight ? 1 : kSecondFortnight};
}

qint64 earningCents(const NetWorthCalc::AccountHistory& account, const QDate& date)
{
    NetWorthCalc::AccountHistory own = account;
    own.rate = 1.0;
    const QDate start = fortnightStart(date);
    qint64 lowest = NetWorthCalc::valueCentsAt(own, start.addDays(-1));
    const auto look = [&](const QDate& day) {
        if (day.isValid() && day >= start && day <= date) {
            lowest = std::min(lowest, NetWorthCalc::valueCentsAt(own, day));
        }
    };
    for (const Data::Transaction& row : own.rows) {
        look(Data::bookingDate(row));
    }
    for (const Data::AccountBalanceCheckpoint& checkpoint : own.checkpoints) {
        look(checkpoint.date);
    }
    return std::max<qint64>(0, lowest);
}

double pendingInterestCents(const NetWorthCalc::AccountHistory& account, const QVector<Data::SavingsRate>& rates,
                            const QDate& today)
{
    double cents = 0;
    QDate start(today.year(), 1, 1);
    while (start < fortnightStart(today)) {
        const QDate next = start.day() == 1 ? QDate(start.year(), start.month(), kSecondFortnight)
                                            : monthEnd(start).addDays(1);
        if (const std::optional<double> percent = percentAt(rates, start)) {
            cents += interestOf(static_cast<double>(earningCents(account, next.addDays(-1))), *percent);
        }
        start = next;
    }
    const qint64 booked = SavingsCalc::interestCents(account.rows, QDate(today.year(), 2, 1), today);
    return std::max(0.0, cents - static_cast<double>(booked));
}

Plan planOf(const NetWorthCalc::AccountHistory& account, const QVector<Data::SavingsRate>& rates, qint64 ceilingCents,
            const QDate& today)
{
    NetWorthCalc::AccountHistory own = account;
    own.rate = 1.0;
    Plan plan;
    plan.today = today;
    plan.startCents = static_cast<double>(NetWorthCalc::valueCentsAt(own, today));
    plan.earningCents = static_cast<double>(earningCents(own, today));
    plan.pendingCents = pendingInterestCents(own, rates, today);
    plan.payThisMonth = SavingsCalc::paidIn(own).addedCents(QDate(today.year(), today.month(), 1), today) <= 0;
    if (ceilingCents > 0) {
        plan.ceilingCents = static_cast<double>(ceilingCents);
    }
    plan.rates = rates;
    return plan;
}

double usualMonthlyCents(const NetWorthCalc::AccountHistory& account, const QDate& today)
{
    const qint64 added = SavingsCalc::paidIn(account).addedCents(today.addYears(-1).addDays(1), today);
    return std::max(0.0, static_cast<double>(added) / kMonthsPerYear);
}

QVector<Point> project(const Plan& plan, int months)
{
    const auto percentOn = [&plan](const QDate& date) {
        return plan.percent ? *plan.percent : percentAt(plan.rates, date).value_or(0.0);
    };
    QVector<Point> points;
    points.reserve(months + 1);
    Point now;
    now.date = plan.today;
    now.valueCents = plan.startCents;
    points.append(now);

    double pending = plan.pendingCents;
    QDate month(plan.today.year(), plan.today.month(), 1);
    for (int index = 0; index < months; ++index) {
        // The payments come at the end of the month: the balance is the same
        // for its two fortnights.
        for (const int day : {1, kSecondFortnight}) {
            const QDate start(month.year(), month.month(), day);
            const QDate current = fortnightStart(plan.today);
            if (start >= current) {
                pending += interestOf(start == current ? plan.earningCents : now.valueCents,
                                      percentOn(std::max(start, plan.today)));
            }
        }
        if (index > 0 || plan.payThisMonth) {
            const double room = plan.ceilingCents ? std::max(0.0, *plan.ceilingCents - now.valueCents) : plan.monthlyCents;
            const double paid = std::min(plan.monthlyCents, room);
            now.valueCents += paid;
            now.paidCents += paid;
            now.refusedCents += plan.monthlyCents - paid;
        }
        if (month.month() == kMonthsPerYear) {
            now.valueCents += pending;
            now.interestCents += pending;
            pending = 0;
        }
        now.date = monthEnd(month);
        points.append(now);
        month = month.addMonths(1);
    }
    return points;
}

int monthsToEndOf(int year, const QDate& today)
{
    return ((year - today.year()) * kMonthsPerYear) + kMonthsPerYear - today.month() + 1;
}

} // namespace SavingsForecast
