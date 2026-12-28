#include "calc/NetWorthCalc.h"

#include "calc/InvestmentCalc.h"
#include "utils/Money.h"

#include <algorithm>
#include <optional>

namespace NetWorthCalc {

namespace {

qint64 netCents(const Data::Transaction& row)
{
    return Money::toCents(row.credit) - Money::toCents(row.debit);
}

// The start of a bank statement: the balance is the one before the first row
// of its day, so the rows of that day come after it.
bool isBeforeItsDay(const Data::AccountBalanceCheckpoint& checkpoint, const QVector<Data::Transaction>& rows)
{
    QVector<Data::Transaction> ofTheDay;
    for (const Data::Transaction& row : rows) {
        if (Data::bookingDate(row) == checkpoint.date) {
            ofTheDay.append(row);
        }
    }
    return !ofTheDay.isEmpty() && openingCents(ofTheDay) == Money::toCents(checkpoint.balance);
}

// The value in the currency of the account.
qint64 ownValueCentsAt(const AccountHistory& account, const QDate& date)
{
    if (!date.isValid()) {
        return 0;
    }
    if (!account.assets.isEmpty()) {
        return InvestmentCalc::valueCentsAt(account.assets, date);
    }
    std::optional<Data::AccountBalanceCheckpoint> checkpoint;
    for (const Data::AccountBalanceCheckpoint& candidate : account.checkpoints) {
        if (candidate.date.isValid() && candidate.date <= date && (!checkpoint || candidate.date > checkpoint->date)) {
            checkpoint = candidate;
        }
    }
    if (checkpoint) {
        const bool withItsDay = isBeforeItsDay(*checkpoint, account.rows);
        qint64 value = Money::toCents(checkpoint->balance);
        for (const Data::Transaction& row : account.rows) {
            const QDate booked = Data::bookingDate(row);
            if (booked.isValid() && booked <= date
                && (booked > checkpoint->date || (withItsDay && booked == checkpoint->date))) {
                value += netCents(row);
            }
        }
        return value;
    }

    // No checkpoint: start from the balance before the first row.
    const Data::Transaction* first = firstBooked(account.rows);
    if (first == nullptr || Data::bookingDate(*first) > date) {
        return 0;
    }
    qint64 value = openingCents(account.rows);
    for (const Data::Transaction& row : account.rows) {
        const QDate booked = Data::bookingDate(row);
        if (booked.isValid() && booked <= date) {
            value += netCents(row);
        }
    }
    return value;
}

} // namespace

const Data::Transaction* firstBooked(const QVector<Data::Transaction>& rows)
{
    const Data::Transaction* first = nullptr;
    for (const Data::Transaction& row : rows) {
        const QDate booked = Data::bookingDate(row);
        if (!booked.isValid()) {
            continue;
        }
        if (first == nullptr || booked < Data::bookingDate(*first)
            || (booked == Data::bookingDate(*first) && row.id < first->id)) {
            first = &row;
        }
    }
    return first;
}

qint64 openingCents(const QVector<Data::Transaction>& rows)
{
    const Data::Transaction* first = firstBooked(rows);
    return first == nullptr ? 0 : Money::toCents(first->balanceAfter) - netCents(*first);
}

QHash<int, qint64> balancesAfterChange(const QVector<Data::Transaction>& rows,
                                       const QVector<Data::AccountBalanceCheckpoint>& checkpoints,
                                       const Data::Transaction& before, const Data::Transaction& after)
{
    const QDate oldDate = Data::bookingDate(before);
    const QDate newDate = Data::bookingDate(after);
    // A checkpoint is between a change on `from` and a row booked on `date`.
    const auto anchored = [&](const QDate& from, const QDate& date) {
        return std::any_of(checkpoints.cbegin(), checkpoints.cend(), [&](const Data::AccountBalanceCheckpoint& checkpoint) {
            if (!checkpoint.date.isValid()) {
                return false;
            }
            return isBeforeItsDay(checkpoint, rows) ? checkpoint.date > from && date >= checkpoint.date
                                                    : checkpoint.date >= from && date > checkpoint.date;
        });
    };
    // The row booked on `date` comes after the changed row when that one is on `from`.
    const auto moves = [&](const Data::Transaction& row, const QDate& date, const QDate& from) {
        return from.isValid() && (date > from || (date == from && row.id > before.id)) && !anchored(from, date);
    };

    QHash<int, qint64> changed;
    const Data::Transaction* previous = nullptr; // the row just before the new place of the changed row
    for (const Data::Transaction& row : rows) {
        const QDate date = Data::bookingDate(row);
        if (row.id == before.id || !date.isValid()) {
            continue;
        }
        const qint64 delta = (moves(row, date, newDate) ? netCents(after) : 0)
            - (moves(row, date, oldDate) ? netCents(before) : 0);
        if (delta != 0) {
            changed.insert(row.id, Money::toCents(row.balanceAfter) + delta);
        }
        const bool isBefore = newDate.isValid() && (date < newDate || (date == newDate && row.id < before.id));
        if (isBefore
            && (previous == nullptr || date > Data::bookingDate(*previous)
                || (date == Data::bookingDate(*previous) && row.id > previous->id))) {
            previous = &row;
        }
    }

    const qint64 oldBalance = Money::toCents(before.balanceAfter);
    qint64 balance = oldBalance;
    if (oldDate == newDate) {
        balance += netCents(after) - netCents(before);
    } else if (newDate.isValid()) {
        balance = netCents(after)
            + (previous == nullptr ? openingCents(rows)
                                   : changed.value(previous->id, Money::toCents(previous->balanceAfter)));
    }
    if (balance != oldBalance) {
        changed.insert(before.id, balance);
    }
    return changed;
}

qint64 converted(const AccountHistory& account, qint64 cents)
{
    return account.rate == 1.0 ? cents : Money::toCents(Money::fromCents(cents) * account.rate);
}

qint64 valueCentsAt(const AccountHistory& account, const QDate& date)
{
    return converted(account, ownValueCentsAt(account, date));
}

qint64 startCents(const AccountHistory& account, const QDate& from, const QDate& to)
{
    // The starting balances of the period: that money was already there.
    qint64 startingCents = 0;
    if (account.assets.isEmpty()) {
        for (const Data::Transaction& row : account.rows) {
            const QDate booked = Data::bookingDate(row);
            if (Data::isStartingBalance(row) && booked.isValid() && booked >= from && booked <= to) {
                startingCents += netCents(row);
            }
        }
    }
    const Data::Transaction* firstRow = firstBooked(account.rows);
    QDate first = firstRow == nullptr ? QDate() : Data::bookingDate(*firstRow);
    for (const Data::AccountBalanceCheckpoint& checkpoint : account.checkpoints) {
        if (checkpoint.date.isValid() && (!first.isValid() || checkpoint.date < first)) {
            first = checkpoint.date;
        }
    }
    if (!account.assets.isEmpty() || !first.isValid() || first < from) {
        return converted(account, ownValueCentsAt(account, from.addDays(-1)) + startingCents);
    }
    if (first > to) {
        return 0;
    }
    // The end of the first day, without the rows of that day.
    qint64 opening = ownValueCentsAt(account, first);
    for (const Data::Transaction& row : account.rows) {
        if (Data::bookingDate(row) == first) {
            opening -= netCents(row);
        }
    }
    return converted(account, opening + startingCents);
}

Flows flows(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    Flows result;
    for (const AccountHistory& account : accounts) {
        qint64 incomeCents = 0;
        qint64 spendingCents = 0;
        for (const Data::Transaction& row : account.rows) {
            const QDate booked = Data::bookingDate(row);
            if (!booked.isValid() || booked < from || booked > to || !Data::isIncomeOrSpending(row)) {
                continue;
            }
            incomeCents += Money::toCents(row.credit);
            spendingCents += Money::toCents(row.debit);
        }
        result.incomeCents += converted(account, incomeCents);
        result.spendingCents += converted(account, spendingCents);
    }
    return result;
}

Period period(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    Period result;
    result.flows = flows(accounts, from, to);
    for (const AccountHistory& account : accounts) {
        result.startValueCents += valueCentsAt(account, from.addDays(-1));
        result.endValueCents += valueCentsAt(account, to);
    }
    return result;
}

} // namespace NetWorthCalc
