#include "calc/NetWorthCalc.h"

#include "calc/InvestmentCalc.h"
#include "calc/SavingsCalc.h"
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

qint64 gainsCents(const AccountHistory& account, const QDate& from, const QDate& to)
{
    if (account.assets.isEmpty()) {
        return converted(account, SavingsCalc::gainCents(account, SavingsCalc::paidIn(account), from, to));
    }
    // What the assets are worth, less the money put in them, fees included.
    const auto gainAt = [&account](const QDate& date) {
        const InvestmentCalc::Totals totals = InvestmentCalc::totalsAt(account.assets, date);
        return totals.valueCents - totals.investedCents;
    };
    return converted(account, gainAt(to) - gainAt(from.addDays(-1)));
}

Period period(const QVector<AccountHistory>& accounts, const QDate& from, const QDate& to)
{
    Period result;
    for (const AccountHistory& account : accounts) {
        result.startValueCents += valueCentsAt(account, from.addDays(-1));
        result.endValueCents += valueCentsAt(account, to);
        result.gainsCents += gainsCents(account, from, to);
    }
    return result;
}

QDate firstDate(const QVector<AccountHistory>& accounts)
{
    QDate first;
    const auto add = [&first](const QDate& date) {
        if (date.isValid() && (!first.isValid() || date < first)) {
            first = date;
        }
    };
    for (const AccountHistory& account : accounts) {
        for (const Data::Transaction& row : account.rows) {
            add(Data::bookingDate(row));
        }
        for (const Data::AccountBalanceCheckpoint& checkpoint : account.checkpoints) {
            add(checkpoint.date);
        }
        add(InvestmentCalc::firstDate(account.assets));
    }
    return first;
}

} // namespace NetWorthCalc
