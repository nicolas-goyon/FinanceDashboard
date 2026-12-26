#ifndef FINANCEDASHBOARD_MODELS_TRANSACTION_H
#define FINANCEDASHBOARD_MODELS_TRANSACTION_H

#include <QString>
#include <QDate>

// ── Data::Transaction ────────────────────────────────────────────────────────
//
// A persisted, categorized transaction linked to an account (`transactions`
// table — see db/tables/TransactionsTable.h). Distinct from
// Data::ImportedTransaction (models/ImportedStatement.h), which is the
// pre-save staging row used by the statement-import review screen — this is
// the row shape once SnapshotImportController::save() actually writes it
// through Database::insertTransactions().

namespace Data {

struct Transaction {
    int     id = -1;
    int     accountId = -1;
    QDate   confirmationDate;
    QDate   operationDate;
    QString name;               // short label extracted from the description at import time
                                 // (or edited by the user in the review table) — see
                                 // Data::ImportedTransaction::name.
    QString description;
    double  debit{0.0};        // magnitude, 0 if this row is a credit
    double  credit{0.0};       // magnitude, 0 if this row is a debit
    double  balanceAfter{0.0};
    QString category;
    QString subcategory;
    QString sourceTemplate;    // ImportTemplate::id() this row came from, or "" if manual
    QString bankReference;     // in memory only, never stored: the reference of the bank
                                 // that the import read from the raw text (#202). The
                                 // fingerprint uses it; when empty, it reads the reference
                                 // from `description` (rows saved before #202).
    // Internal transfer (#207): a move of money between two accounts of the
    // net worth, not income or spending. 0: not decided; kNotATransfer: the
    // user said no (the app does not suggest it again); kStartingBalance: see
    // below; > 0: a transfer. The two rows of one transfer have the same value
    // (the id of the debit row); a row without its other side has its own id.
    // The other side can be a buy or a sell (AssetOperation::transferId).
    int     transferId{0};
    // The rounding of a payment up to the next euro, moved to another account
    // (calc/RoundUps.h). It counts only while the row is an internal transfer:
    // isRoundUp().
    bool    roundUp{false};
    QString fingerprint;       // identity of the row in its statement — see
                                 // TransactionsTable::fingerprints(). Set by the import
                                 // before it filters the rows; empty: insertBatch()
                                 // computes it.
    // No `confidence` field here on purpose — the (future) category-
    // prediction model's per-row confidence is a review-screen-only concept
    // (see Data::ImportedTransaction::confidence), never written to the
    // `transactions` table. Once the user reviews/fixes a row and saves,
    // only the resulting `category`/`subcategory` are persisted.
};

// The booking date of a row: its confirmation date, else its operation date.
// The running balance of the bank (balanceAfter) follows the booking order, not
// the operation date (#36, #133).
inline constexpr int kNotATransfer = -1;
// The money that was already in the account when its data begins, typed as one
// credit (a savings account with no history). It has no other side, and it is
// not income. It is not a deposit of its day either.
inline constexpr int kStartingBalance = -2;

[[nodiscard]] inline bool isInternalTransfer(const Transaction& transaction)
{
    return transaction.transferId > 0;
}

[[nodiscard]] inline bool isRoundUp(const Transaction& transaction)
{
    return transaction.roundUp && isInternalTransfer(transaction);
}

[[nodiscard]] inline bool isStartingBalance(const Transaction& transaction)
{
    return transaction.transferId == kStartingBalance;
}

// False for a row that is not income and not spending.
[[nodiscard]] inline bool isIncomeOrSpending(const Transaction& transaction)
{
    return !isInternalTransfer(transaction) && !isStartingBalance(transaction);
}

[[nodiscard]] inline QDate bookingDate(const Transaction& transaction)
{
    return transaction.confirmationDate.isValid() ? transaction.confirmationDate : transaction.operationDate;
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_TRANSACTION_H
