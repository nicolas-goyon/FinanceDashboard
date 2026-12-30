#ifndef FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H

#include <QSqlDatabase>
#include <QString>

// ── RegularOperationsTable ───────────────────────────────────────────────────
//
// Owns the SQL of the `regular_operations` table (schema step 19): the
// payments that come back on a current account.
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE regular_operations (
//     id            INTEGER PRIMARY KEY AUTOINCREMENT,
//     account_id    INTEGER NOT NULL,
//     name          TEXT    NOT NULL,
//     pattern       TEXT    NOT NULL,            -- a merchant key
//     credit        INTEGER NOT NULL DEFAULT 0,
//     amount_cents  INTEGER NOT NULL,
//     date          TEXT    NOT NULL,            -- ISO-8601
//     period_months INTEGER NOT NULL,
//     kind          TEXT    NOT NULL,            -- subscription, bill, income or transfer
//     refused       INTEGER NOT NULL DEFAULT 0
//   );
class RegularOperationsTable
{
public:
    explicit RegularOperationsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 19, not the base schema.
    bool createTable();

    // Cascade helper for Database::removeAccount().
    bool removeForAccount(int accountId);

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H
