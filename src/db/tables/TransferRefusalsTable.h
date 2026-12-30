#ifndef FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H

#include <QSqlDatabase>
#include <QString>

// ── TransferRefusalsTable ────────────────────────────────────────────────────
//
// Owns the SQL of the `transfer_refusals` table: the pairs of
// operations that the user did not want as one internal transfer (schema step 18).
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE transfer_refusals (
//     from_source TEXT    NOT NULL,  -- 'transaction' or 'asset_operation'
//     from_id     INTEGER NOT NULL,
//     to_source   TEXT    NOT NULL,
//     to_id       INTEGER NOT NULL,
//     PRIMARY KEY (from_source, from_id, to_source, to_id)
//   );
//
// A refusal can stay after its operation is removed: both tables use
// AUTOINCREMENT, so no other operation gets that id.
class TransferRefusalsTable
{
public:
    explicit TransferRefusalsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 18, not the base schema.
    bool createTable();

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H
