#ifndef FINANCEDASHBOARD_CALC_ROUNDUPS_H
#define FINANCEDASHBOARD_CALC_ROUNDUPS_H

#include <QDate>
#include <QSet>
#include <QString>
#include <QVector>

// ── RoundUps ─────────────────────────────────────────────────────────────────
//
// Some banks round each payment up to the next euro and move the difference to
// another account: a payment of 12.40, then a debit of 0.60. These debits are
// internal transfers. No label is needed to find them: a debit below 1 that
// completes a payment of the days around it to a whole amount.
namespace RoundUps {

// The largest gap in days between a payment and its round-up: the bank can
// book the payment some days after.
inline constexpr int kMaxDays = 3;

struct Row {
    QDate   date;
    qint64  debitCents = 0; // 0 for a credit: it is not looked at
    QString name;
};

// The indexes of the round-ups in `rows`. Each payment has one round-up at
// most, and the closest date wins, then the closest row. Two debits below 1
// that complete each other (0.65 and 0.35) do not tell which one is the
// payment: the second pass takes the one that has the name of a round-up
// already found.
[[nodiscard]] QSet<int> find(const QVector<Row>& rows);

} // namespace RoundUps

#endif // FINANCEDASHBOARD_CALC_ROUNDUPS_H
