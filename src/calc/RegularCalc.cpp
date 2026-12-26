#include "calc/RegularCalc.h"

#include "predict/LabelNormalizer.h"
#include "utils/Money.h"

#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <tuple>

namespace RegularCalc {

namespace {

constexpr qint64 kSimilarCents = 100;
constexpr qint64 kSimilarPercent = 20;
constexpr qint64 kPercent = 100;
constexpr int kMonthsPerYear = 12;
constexpr qsizetype kMinPayments = 3;
constexpr qsizetype kMinSamePayments = 2; // the same amount each month, or a yearly payment
// One other payment is allowed for so many payments of the series.
constexpr qsizetype kPaymentsForOneOther = 3;
// A price must stay for so many payments, on average, to be a fixed price.
constexpr qsizetype kPaymentsForOnePrice = 3;

bool sameMerchant(const Data::RegularOperation& operation, const Payment& payment)
{
    return payment.accountId == operation.accountId && payment.credit == operation.credit
           && payment.key == operation.pattern;
}

// The payment of `group` near `expected`, between `after` and `before`
// (excluded), with an amount similar to `cents`: the closest amount, then the
// closest date. -1: none.
qsizetype closest(const QVector<Payment>& group, const QSet<int>& used, const QDate& expected, int slack, qint64 cents,
                  const QDate& after = {}, const QDate& before = {})
{
    qsizetype best = -1;
    std::tuple<qint64, qint64> bestGap;
    for (qsizetype i = 0; i < group.size(); ++i) {
        const Payment& payment = group.at(i);
        const qint64 days = std::llabs(expected.daysTo(payment.date));
        if (days > slack || used.contains(payment.id) || !similarAmounts(payment.cents, cents)
            || (after.isValid() && payment.date <= after) || (before.isValid() && payment.date >= before)) {
            continue;
        }
        const std::tuple<qint64, qint64> gap(std::llabs(payment.cents - cents), days);
        if (best < 0 || gap < bestGap) {
            best = i;
            bestGap = gap;
        }
    }
    return best;
}

// Fills the end of a series. `dataEnd`: the last date of the account.
void finish(Series& series, const QDate& dataEnd)
{
    const QDate last = series.payments.isEmpty() ? series.operation.date : series.payments.constLast().date;
    series.nextDate = last.addMonths(series.operation.periodMonths);
    series.active = !series.payments.isEmpty()
                    && dataEnd <= series.nextDate.addDays(slackDays(series.operation.periodMonths));
}

QDate dataEndOf(const QVector<Payment>& payments, int accountId)
{
    QDate end;
    for (const Payment& payment : payments) {
        if (payment.accountId == accountId && (!end.isValid() || payment.date > end)) {
            end = payment.date;
        }
    }
    return end;
}

// The series of `periodMonths` that ends with group[last], with no missing
// payment.
QVector<Payment> seriesBefore(const QVector<Payment>& group, const QSet<int>& used, qsizetype last, int periodMonths)
{
    QVector<Payment> series{group.at(last)};
    for (;;) {
        const Payment& first = series.constFirst();
        const qsizetype found = closest(group, used, first.date.addMonths(-periodMonths), slackDays(periodMonths),
                                        first.cents, {}, first.date);
        if (found < 0) {
            return series;
        }
        series.prepend(group.at(found));
    }
}

bool isRegular(const QVector<Payment>& series, const QVector<Payment>& group, int periodMonths)
{
    QSet<qint64> amounts;
    for (const Payment& payment : series) {
        amounts.insert(payment.cents);
    }
    const bool fewAreEnough = periodMonths == kMonthsPerYear || (periodMonths == 1 && amounts.size() == 1);
    if (series.size() < (fewAreEnough ? kMinSamePayments : kMinPayments)) {
        return false;
    }
    // A fixed price, with a rise from time to time: the user can also buy other
    // things at this merchant, so only the payments of these prices count. An
    // amount that often changes is regular only when the merchant has few other
    // payments: the energy bill, not the bakery.
    const bool fixedPrice = amounts.size() == 1 || amounts.size() <= series.size() / kPaymentsForOnePrice;
    const qsizetype alike = std::count_if(group.cbegin(), group.cend(), [&](const Payment& payment) {
        return payment.date >= series.constFirst().date && payment.date <= series.constLast().date
               && (!fixedPrice || amounts.contains(payment.cents));
    });
    return alike - series.size() <= series.size() / kPaymentsForOneOther;
}

} // namespace

QVector<Payment> paymentsOf(const QVector<Data::Transaction>& rows)
{
    QVector<Payment> payments;
    payments.reserve(rows.size());
    for (const Data::Transaction& row : rows) {
        Payment payment;
        payment.id = row.id;
        payment.accountId = row.accountId;
        payment.date = Data::bookingDate(row);
        payment.credit = row.credit > 0.0;
        payment.cents = Money::toCents(payment.credit ? row.credit : row.debit);
        if (!payment.date.isValid() || payment.cents <= 0 || Data::isRoundUp(row)
            || (payment.credit && !Data::isIncomeOrSpending(row))) {
            continue;
        }
        payment.key = Predict::LabelNormalizer::normalize(row.name, row.description).key;
        if (!payment.key.isEmpty()) {
            payments.append(payment);
        }
    }
    std::sort(payments.begin(), payments.end(), [](const Payment& a, const Payment& b) {
        return std::tie(a.date, a.id) < std::tie(b.date, b.id);
    });
    return payments;
}

bool similarAmounts(qint64 a, qint64 b)
{
    return std::llabs(a - b) <= std::max(kSimilarCents, std::max(a, b) * kSimilarPercent / kPercent);
}

int slackDays(int periodMonths)
{
    // Two payments can move in opposite directions: one after a long weekend,
    // the next one before a weekend.
    constexpr int kMonthlySlack = 6;
    constexpr int kSlack = 10;
    constexpr int kYearlySlack = 20;
    if (periodMonths == 1) {
        return kMonthlySlack;
    }
    return periodMonths == kMonthsPerYear ? kYearlySlack : kSlack;
}

Series follow(const Data::RegularOperation& operation, const QVector<Payment>& payments)
{
    Series series;
    series.operation = operation;
    QVector<Payment> group;
    std::copy_if(payments.cbegin(), payments.cend(), std::back_inserter(group),
                 [&](const Payment& payment) { return sameMerchant(operation, payment); });
    const QDate dataEnd = dataEndOf(payments, operation.accountId);
    if (group.isEmpty()) {
        finish(series, dataEnd);
        return series;
    }

    const int slack = slackDays(operation.periodMonths);
    QSet<int> used;
    Payment anchor;
    anchor.date = operation.date;
    anchor.cents = operation.amountCents;
    if (const qsizetype found = closest(group, used, anchor.date, slack, anchor.cents); found >= 0) {
        anchor = group.at(found);
        used.insert(anchor.id);
        series.payments.append(anchor);
    }
    for (const int direction : {1, -1}) {
        Payment current = anchor;
        const QDate end = direction > 0 ? group.constLast().date : group.constFirst().date;
        for (int step = 1;; ++step) {
            const QDate expected = current.date.addMonths(direction * step * operation.periodMonths);
            if (direction > 0 ? expected.addDays(-slack) > end : expected.addDays(slack) < end) {
                break;
            }
            const qsizetype found = direction > 0
                ? closest(group, used, expected, slack, current.cents, current.date)
                : closest(group, used, expected, slack, current.cents, {}, current.date);
            if (found >= 0) {
                current = group.at(found);
                used.insert(current.id);
                series.payments.append(current);
                step = 0;
            }
        }
    }
    std::sort(series.payments.begin(), series.payments.end(), [](const Payment& a, const Payment& b) {
        return std::tie(a.date, a.id) < std::tie(b.date, b.id);
    });
    finish(series, dataEnd);
    return series;
}

QVector<Series> detect(const QVector<Payment>& payments, const QVector<Data::RegularOperation>& known)
{
    QSet<int> used;
    QVector<Series> knownSeries;
    for (const Data::RegularOperation& operation : known) {
        const Series series = follow(operation, payments);
        for (const Payment& payment : series.payments) {
            used.insert(payment.id);
        }
        knownSeries.append(series);
    }
    const auto isKnown = [&](const Payment& last) {
        return std::any_of(knownSeries.cbegin(), knownSeries.cend(), [&](const Series& series) {
            return sameMerchant(series.operation, last)
                   && (similarAmounts(series.operation.amountCents, last.cents)
                       || (!series.payments.isEmpty() && similarAmounts(series.payments.constLast().cents, last.cents)));
        });
    };

    QMap<std::tuple<int, bool, QString>, QVector<Payment>> groups;
    QHash<int, QDate> dataEnds; // payments are oldest first
    for (const Payment& payment : payments) {
        groups[{payment.accountId, payment.credit, payment.key}].append(payment);
        dataEnds.insert(payment.accountId, payment.date);
    }

    QVector<Series> found;
    for (const QVector<Payment>& group : std::as_const(groups)) {
        for (const int periodMonths : Data::kRegularPeriods) {
            for (qsizetype last = group.size() - 1; last >= 0; --last) {
                if (used.contains(group.at(last).id) || isKnown(group.at(last))) {
                    continue;
                }
                Series series;
                series.operation.periodMonths = periodMonths;
                series.payments = seriesBefore(group, used, last, periodMonths);
                finish(series, dataEnds.value(group.at(last).accountId));
                if (!series.active) {
                    break; // the older payments ended even earlier
                }
                if (!isRegular(series.payments, group, periodMonths)) {
                    continue;
                }
                const Payment& newest = series.payments.constLast();
                series.operation.accountId = newest.accountId;
                series.operation.pattern = newest.key;
                series.operation.credit = newest.credit;
                series.operation.amountCents = newest.cents;
                series.operation.date = newest.date;
                series.operation.kind = newest.credit ? Data::RegularKind::Income : Data::RegularKind::Bill;
                for (const Payment& payment : std::as_const(series.payments)) {
                    used.insert(payment.id);
                }
                found.append(series);
            }
        }
    }
    std::sort(found.begin(), found.end(), [](const Series& a, const Series& b) {
        const qint64 first = monthlyCents(a.operation.amountCents, a.operation.periodMonths);
        const qint64 second = monthlyCents(b.operation.amountCents, b.operation.periodMonths);
        return first != second ? first > second : a.payments.constLast().id < b.payments.constLast().id;
    });
    return found;
}

qint64 monthlyCents(qint64 cents, int periodMonths)
{
    return (cents + periodMonths / 2) / std::max(1, periodMonths);
}

} // namespace RegularCalc
