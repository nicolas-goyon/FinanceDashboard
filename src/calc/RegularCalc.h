#ifndef FINANCEDASHBOARD_CALC_REGULARCALC_H
#define FINANCEDASHBOARD_CALC_REGULARCALC_H

#include "models/RegularOperation.h"
#include "models/Transaction.h"

#include <QDate>
#include <QString>
#include <QVector>

// ── RegularCalc ──────────────────────────────────────────────────────────────
//
// Finds the payments that come back: subscriptions, rents, salaries, automatic
// transfers. No database. The payments of one regular operation have:
//   - the same account and the same side (debit or credit);
//   - the same merchant key (Predict::LabelNormalizer);
//   - similar amounts, each against the one before it (similarAmounts()), so
//     a price that goes up a little stays in the series;
//   - a rhythm of 1, 2, 3, 6 or 12 months. A payment can be some days early or
//     late (slackDays()): a bank moves a payment due on a weekend or on a
//     public holiday.
//
// detect() only suggests. The user confirms or refuses each suggestion
// (RegularOperationsController).
namespace RegularCalc {

// A payment, with its merchant key. The rows with no date, no amount or no
// key are left out, and so is the credit side of an internal transfer: its
// debit side is already there.
struct Payment {
    int id = -1;
    int accountId = -1;
    QDate date;
    qint64 cents = 0;
    bool credit = false;
    QString key;
};

// The payments of `rows`, oldest first. The round-ups, the starting balances and
// the credit side of the internal transfers are not payments.
[[nodiscard]] QVector<Payment> paymentsOf(const QVector<Data::Transaction>& rows);

// At most 20 % or 1 apart: the larger of the two limits.
[[nodiscard]] bool similarAmounts(qint64 a, qint64 b);

// How many days a payment can be from its expected date.
[[nodiscard]] int slackDays(int periodMonths);

struct Series {
    Data::RegularOperation operation;
    QVector<Payment> payments; // oldest first
    QDate nextDate;            // the last payment + the rhythm
    // False: a payment is missing in the data of the account, so the
    // operation has probably stopped.
    bool active = false;
};

// The payments of a known operation. A missing payment does not stop the
// search. A payment that is found is in one place of the series only.
[[nodiscard]] Series follow(const Data::RegularOperation& operation, const QVector<Payment>& payments);

// The operations that still run and that are not in `known` (confirmed or
// refused), the largest amount a month first. To be suggested, a series needs:
//   - every month: 3 payments, or 2 with the same amount to the cent;
//   - every 2, 3 or 6 months: 3 payments;
//   - every year: 2 payments;
//   - few other payments to the same merchant between its first and its last
//     payment: the weekly shopping is not regular. With a fixed price, only the
//     other payments of the same amount count, so a subscription at a shop
//     where the user also buys other things is found.
// `kind` is Income for a credit, else Bill: the controller knows more.
[[nodiscard]] QVector<Series> detect(const QVector<Payment>& payments, const QVector<Data::RegularOperation>& known);

// What `cents` paid each `periodMonths` is for one month, to the cent.
[[nodiscard]] qint64 monthlyCents(qint64 cents, int periodMonths);

} // namespace RegularCalc

#endif // FINANCEDASHBOARD_CALC_REGULARCALC_H
