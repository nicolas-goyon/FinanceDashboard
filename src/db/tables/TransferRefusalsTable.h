#ifndef FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H

#include "models/Transfer.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

// ── TransferRefusalsTable ────────────────────────────────────────────────────
//
// Owns the SQL of the `transfer_refusals` table: the pairs that the user
// refused on the Internal Transfers page (schema step 18).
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
    // True too when the pair is already there.
    bool insert(const Data::TransferRefusal& refusal);
    [[nodiscard]] QVector<Data::TransferRefusal> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_TRANSFERREFUSALSTABLE_H
