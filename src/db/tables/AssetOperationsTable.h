#ifndef FINANCEDASHBOARD_DB_TABLES_ASSETOPERATIONSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ASSETOPERATIONSTABLE_H

#include "models/Investment.h"

#include <QString>
#include <QVector>
#include <QSqlDatabase>

// ── AssetOperationsTable ─────────────────────────────────────────────────────
//
// Owns the SQL of the `asset_operations` table: the buys, the sells and the
// price updates of the assets of the investment accounts (schema step 11).
//
//   CREATE TABLE asset_operations (
//     id         INTEGER PRIMARY KEY AUTOINCREMENT,
//     asset_id   INTEGER NOT NULL,
//     date       TEXT    NOT NULL,             -- ISO-8601
//     kind       TEXT    NOT NULL,             -- 'buy', 'sell' or 'price'
//     quantity   REAL    NOT NULL DEFAULT 0,   -- units, 8 decimals
//     unit_price REAL    NOT NULL DEFAULT 0,   -- 6 decimals
//     fees       REAL    NOT NULL DEFAULT 0,   -- to the cent
//     transfer_id INTEGER NOT NULL DEFAULT 0   -- step 18, AssetOperation::transferId
//   );
//   CREATE INDEX idx_asset_operations_asset ON asset_operations(asset_id);
//
// insert() rounds the values (InvestmentCalc::roundQuantity(),
// roundPrice(), Money::roundToCents()).
class AssetOperationsTable
{
public:
    explicit AssetOperationsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 11, not the base schema.
    bool createTable();

    // Returns the new row id, or -1 on failure.
    int  insert(const Data::AssetOperation& operation);
    bool remove(int operationId);
    // Writes the date, kind, quantity, unit price and fees of the operation
    // `operation.id` (its asset does not change).
    bool update(const Data::AssetOperation& operation);
    // Removes the price updates of `assetId` on `date` (one price a day).
    bool removePricesOn(int assetId, const QDate& date);
    bool removeForAsset(int assetId);
    // The operations of every asset of the account.
    bool removeForAccount(int accountId);

    // The operations of one asset, oldest first.
    [[nodiscard]] QVector<Data::AssetOperation> allForAsset(int assetId) const;
    // One operation; id -1 when there is none.
    [[nodiscard]] Data::AssetOperation byId(int operationId) const;

    // The buys and the sells of every account, oldest first, with their asset.
    [[nodiscard]] QVector<Data::AssetTrade> allTrades() const;
    // The internal transfer of a buy or a sell (AssetOperation::transferId).
    // False when no operation changes. insert() and update() do not write it.
    bool setTransferId(int operationId, int transferId);
    // The operations of transfer `transferId` have no link any more.
    bool reopenTransfer(int transferId);

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_ASSETOPERATIONSTABLE_H
