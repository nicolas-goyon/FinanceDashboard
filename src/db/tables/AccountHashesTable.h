#ifndef FINANCEDASHBOARD_DB_TABLES_ACCOUNTHASHESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ACCOUNTHASHESTABLE_H

#include <QString>
#include <QSqlDatabase>

// ── AccountHashesTable ────────────────────────────────────────────────────────
//
// Owns the SQL of the `account_hashes` table: the account tags (#203). A tag is
// one byte of a slow hash of an IBAN, so it cannot give the IBAN back. The import
// of a statement used it to suggest an account.
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE account_hashes (
//     id         INTEGER PRIMARY KEY AUTOINCREMENT,
//     account_id INTEGER NOT NULL,
//     hash       TEXT    NOT NULL,                   -- the tag: 2 hex characters
//     source     TEXT    NOT NULL DEFAULT 'manual',  -- 'auto' | 'manual'
//     UNIQUE(account_id, hash)
//   );
//   CREATE INDEX idx_account_hashes_account ON account_hashes(account_id);
//   CREATE INDEX idx_account_hashes_hash ON account_hashes(hash);
//
// Schema step 5 (Database::migrateTo5()) made the index on `hash` UNIQUE
// (one account for each 64-character hash, #47). Step 7 removes those hashes
// and makes the index a plain one again.

class AccountHashesTable
{
public:
    explicit AccountHashesTable(QString connectionName);

    bool createTable();

    // Cascade helper for Database::removeAccount().
    bool removeForAccount(int accountId);

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_ACCOUNTHASHESTABL