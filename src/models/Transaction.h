#ifndef FINANCEDASHBOARD_MODELS_TRANSACTION_H
#define FINANCEDASHBOARD_MODELS_TRANSACTION_H

#include <QString>
#include <QDate>

// ── Data::Transaction ────────────────────────────────────────────────────────
//
// A persisted, categorized transaction linked to an account (`transactions`
// table — see db/tables/TransactionsTable.h): an operation of a savings
// account, typed by hand. A database of before v0.3.3 also has the rows of the
// bank statements, with their categories. The app keeps them, and shows those
// of the savings accounts.

namespace Data {

struct Transaction {
    int     id = -1;
    int     accountId = -1;
    QDate   confirmationDate;
    QDate   operationDate;
    QString name;
    QString description;
    double  debit{0.0};        // magnitude, 0 if this row is a credit
    double  credit{0.0};       // magnitude, 0 if this row is a debit
    double  balanceAfter{0.0};
    QString category;
    QString subcategory;
    QString sourceTemplate;    // the statement format of an imported row, or "" if manual
    QString bankReference;     // in memory only, never stored: the reference of the bank
                                 // that the import read from the raw text (#202). The
                                 // fingerprint uses it; when empty, it reads the reference
                                 // from `description` (rows saved before #202).
    // kStartingBalance: see below. The other values come from the internal
    // transfers of before v0.3.3 (0: not decided, -1: not a transfer, > 0: a
    // transfer). They stay in the database, and nothing reads them.
    int     transferId{0};
    QString fingerprint;       // identity of the row in its statement — see
                                 // TransactionsTable::fingerprints(). Set by the import
                                 // before it filters the rows; empty: insertBatch()
                                 // computes it.
};

// The money that was already in the account when its data begins, typed as one
// credit (a savings account with no history). It is not a deposit of its day.
inline constexpr int kStartingBalance = -2;

[[nodiscard]] inline bool isInternalTransfer(const Transaction& transaction)
{
    return transaction.transferId > 0;
}

[[nodiscard]] inline bool isStartingBalance(const Transaction& transaction)
{
    return transaction.transferId == kStartingBalance;
}

// The booking date of a row: its confirmation date, else its operation date.
// The running balance (balanceAfter) follows the booking order, not the
// operation date (#36, #133).
[[nodiscard]] inline QDate bookingDate(const Transaction& transaction)
{
    return transaction.confirmationDate.isValid() ? transaction.confirmationDate : transaction.operationDate;
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_TRANSACTION_H
