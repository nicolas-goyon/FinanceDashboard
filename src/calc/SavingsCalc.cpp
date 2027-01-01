#include "calc/SavingsCalc.h"

#include "utils/Money.h"

#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <iterator>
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

qint64 ceilingCents(const Data::Account& account)
{
    return account.ceilingCents ? *account.ceilingCents : ceilingCents(account.type);
}

bool isInterest(const Data::Transaction& row)
{
    if (row.credit <= 0.0 || Data::isStartingBalance(row)) {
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

qint64 PaidIn::centsAt(const QDate& date) const
{
    if (!firstDate.isValid() || date < firstDate) {
        return 0;
    }
    qint64 cents = openingCents + addedCents(firstDate, date);
    for (const InvestmentCalc::CashFlow& balance : startingBalances) {
        cents += balance.date <= date ? balance.cents : 0;
    }
    return cents;
}

qint64 PaidIn::addedCents(const QDate& from, const QDate& to) const
{
    qint64 cents = 0;
    for (const InvestmentCalc::CashFlow& move : moves) {
        if (move.date >= from && move.date <= to) {
            cents += move.cents;
        }
    }
    return cents;
}

QVector<InvestmentCalc::CashFlow> PaidIn::flows(const QDate& to) const
{
    QVector<InvestmentCalc::CashFlow> result;
    if (openingCents != 0 && firstDate <= to) {
        result.append({firstDate, openingCents});
    }
    for (const QVector<InvestmentCalc::CashFlow>& part : {startingBalances, moves}) {
        std::copy_if(part.cbegin(), part.cend(), std::back_inserter(result),
                     [&to](const InvestmentCalc::CashFlow& move) { return move.date <= to; });
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const InvestmentCalc::CashFlow& a, const InvestmentCalc::CashFlow& b) { return a.date < b.date; });
    return result;
}

PaidIn paidIn(const NetWorthCalc::AccountHistory& account)
{
    PaidIn result;
    for (const Data::Transaction& row : account.rows) {
        const QDate booked = Data::bookingDate(row);
        if (!booked.isValid()) {
            continue;
        }
        if (!result.firstDate.isValid() || booked < result.firstDate) {
            result.firstDate = booked;
        }
        const qint64 cents = Money::toCents(row.credit) - Money::toCents(row.debit);
        if (Data::isStartingBalance(row)) {
            result.startingBalances.append({booked, cents});
        } else if (cents != 0 && !isInterest(row)) {
            result.moves.append({booked, cents});
        }
    }
    for (const Data::AccountBalanceCheckpoint& checkpoint : account.checkpoints) {
        if (checkpoint.date.isValid() && (!result.firstDate.isValid() || checkpoint.date < result.firstDate)) {
            result.firstDate = checkpoint.date;
        }
    }
    std::stable_sort(result.moves.begin(), result.moves.end(),
                     [](const InvestmentCalc::CashFlow& a, const InvestmentCalc::CashFlow& b) { return a.date < b.date; });
    if (result.firstDate.isValid()) {
        NetWorthCalc::AccountHistory own = account;
        own.rate = 1.0;
        result.openingCents = NetWorthCalc::startCents(own, result.firstDate, result.firstDate);
        // startCents() counts the starting balances of the first day.
        result.startingBalances.removeIf(
            [&result](const InvestmentCalc::CashFlow& balance) { return balance.date == result.firstDate; });
    }
    return result;
}

qint64 gainCents(const NetWorthCalc::AccountHistory& account, const PaidIn& paid, const QDate& from, const QDate& to)
{
    NetWorthCalc::AccountHistory own = account;
    own.rate = 1.0;
    const auto gainAt = [&](const QDate& date) { return NetWorthCalc::valueCentsAt(own, date) - paid.centsAt(date); };
    return gainAt(to) - (from.isValid() ? gainAt(from.addDays(-1)) : 0);
}

double returnPercent(qint64 endValueCents, qint64 gainCents, qint64 addedCents)
{
    const qint64 startCents = endValueCents - gainCents - addedCents;
    return InvestmentCalc::gainPercent(gainCents, startCents + std::max<qint64>(addedCents, 0));
}

} // namespace SavingsCalc
