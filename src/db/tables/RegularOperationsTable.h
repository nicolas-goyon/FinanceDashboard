#ifndef FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H

#include "models/RegularOperation.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

// ── RegularOperationsTable ───────────────────────────────────────────────────
//
// Owns the SQL of the `regular_operations` table (schema step 18): the answers
// of the user on the Regular Operations page.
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
//     kind          TEXT    NOT NULL,            -- Data::regularKindToDb()
//     refused       INTEGER NOT NULL DEFAULT 0
//   );
class RegularOperationsTable
{
public:
    explicit RegularOperationsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 18, not the base schema.
    bool createTable();

    // The id of the new row, or -1.
    int insert(const Data::RegularOperation& operation);
    bool update(const Data::RegularOperation& operation);
    bool remove(int operationId);
    // Cascade helper for Database::removeAccount().
    bool removeForAccount(int accountId);

    // In the order of creation, the refused ones too. A row with an unknown
    // kind (a newer app) is left out.
    [[nodiscard]] QVector<Data::RegularOperation> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_REGULAROPERATIONSTABLE_H
