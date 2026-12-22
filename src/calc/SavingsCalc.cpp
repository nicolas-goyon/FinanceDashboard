#include "calc/SavingsCalc.h"

#include "utils/Money.h"

#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <set>
#include <utility>

namespace SavingsCalc {

qint64 ceilingCents(const QString& type)
{
    static const std::array<std::pair<const char*, qint64>, 6> kCeilings = {{
        {"Livret A", 2295000},
        {"LDDS", 1200000},
        {"LEP", 1000000},
        {"PEL", 6120000},
        {"CEL", 1530000},
        {"Livret Jeune", 160000},
    }};
    for (const auto& [name, cents] : kCeilings) {
        if (type.compare(QLatin1String(name), Qt::CaseInsensitive) == 0) {
            return cents;
        }
    }
    return 0;
}

bool isInterest(const Data::Transaction& row)
{
    if (row.credit <= 0.0) {
        return false;
    }
    static const QRegularExpression kInterest(QStringLiteral("\\b(interest|int\u00e9r\u00eats?|interets?)\\b"),
                                              QRegularExpression::CaseInsensitiveOption
                                                  | QRegularExpression::UseUnicodePropertiesOption);
    return kInterest.match(row.category).hasMatch() || kInterest.match(row.subcategory).hasMatch()
           || kInterest.match(row.name).hasMatch() || kInterest.match(row.description).hasMatch();
}

qint64 interestCents(const QVector<Data::Transaction>& rows, const QDate& from, const QDate& to)
{
    qint64 cents = 0;
    for (const Data::Transaction& row : rows) {
        const QDate booked = Data::bookingDate(row);
        if (booked.isValid() && booked >= from && booked <= to && isInterest(row)) {
            cents += Money::toCents(row.credit);
        }
    }
    return cents;
}

QHash<int, qint64> balancesAfter(const NetWorthCalc::AccountHistory& account)
{
    QVector<Data::Transaction> rows;
    for (const Data::Transaction& row : account.rows) {
        if (Data::bookingDate(row).isValid()) {
            rows.append(row);
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Data::Transaction& a, const Data::Transaction& b) {
        const QDate dateA = Data::bookingDate(a);
        const QDate dateB = Data::bookingDate(b);
        return dateA != dateB ? dateA < dateB : a.id < b.id;
    });

    QHash<int, qint64> result;
    QDate day;
    qint64 running = NetWorthCalc::openingCents(rows);
    for (const Data::Transaction& row : rows) {
        const QDate booked = Data::bookingDate(row);
        // A new day: a valuation since the last row replaces the balance.
        if (booked != day) {
            const bool valued = std::any_of(account.checkpoints.cbegin(), account.checkpoints.cend(),
                                            [&](const Data::AccountBalanceCheckpoint& checkpoint) {
                                                return checkpoint.date.isValid() && checkpoint.date < booked
                                                       && (!day.isValid() || checkpoint.date >= day);
                                            });
            if (valued) {
                running = NetWorthCalc::valueCentsAt(account, booked.addDays(-1));
            }
            day = booked;
        }
        running += Money::toCents(row.credit) - Money::toCents(row.debit);
        result.insert(row.id, running);
    }
    return result;
}

std::optional<qint64> expectedCents(const NetWorthCalc::AccountHistory& account,
                                    const Data::AccountBalanceCheckpoint& valuation)
{
    NetWorthCalc::AccountHistory without = account;
    without.checkpoints.removeIf([&](const Data::AccountBalanceCheckpoint& checkpoint) {
        return checkpoint.id == valuation.id || checkpoint.date == valuation.date;
    });
    const bool valued = std::any_of(without.checkpoints.cbegin(), without.checkpoints.cend(),
                                    [&](const Data::AccountBalanceCheckpoint& checkpoint) {
                                        return checkpoint.date.isValid() && checkpoint.date < valuation.date;
                                    });
    const Data::Transaction* first = NetWorthCalc::firstBooked(without.rows);
    if (!valued && (first == nullptr || Data::bookingDate(*first) > valuation.date)) {
        return std::nullopt;
    }
    return NetWorthCalc::valueCentsAt(without, valuation.date);
}

QVector<BalancePoint> balancePoints(const NetWorthCalc::AccountHistory& account, const QDate& from, const QDate& to)
{
    // The days with data.
    std::set<QDate> days;
    for (const Data::Transaction& row : account.rows) {
        if (Data::bookingDate(row).isValid() && Data::bookingDate(row) <= to) {
            days.insert(Data::bookingDate(row));
        }
    }
    for (const Data::AccountBalanceCheckpoint& checkpoint : account.checkpoints) {
        if (checkpoint.date.isValid() && checkpoint.date <= to) {
            days.insert(checkpoint.date);
        }
    }
    if (days.empty()) {
        return {};
    }
    const QDate start = from.isValid() ? std::max(from, *days.begin()) : *days.begin();
    std::set<QDate> dates = {start, to};
    for (const QDate& day : days) {
        if (day > start) {
            dates.insert(day.addDays(-1));
            dates.insert(day);
        }
    }
    QVector<BalancePoint> points;
    points.reserve(static_cast<qsizetype>(dates.size()));
    for (const QDate& date : dates) {
        points.append({date, NetWorthCalc::valueCentsAt(account, date)});
    }
    return points;
}

} // namespace SavingsCalc
