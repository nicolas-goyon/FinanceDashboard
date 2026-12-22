#ifndef FINANCEDASHBOARD_DB_TABLES_ASSETONLINEPRICESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ASSETONLINEPRICESTABLE_H

#include "models/Investment.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

// ── AssetOnlinePricesTable ───────────────────────────────────────────────────
//
// Owns the SQL of the `asset_online_prices` table (schema step 15): the daily
// prices of the linked investment assets, from the market data source, in the
// currency of the account. It is a copy: the app can read it again from the
// source (OnlineHistoryController). The prices that the user enters are in
// asset_operations, and nothing here changes them.
//
//   CREATE TABLE asset_online_prices (
//     asset_id INTEGER NOT NULL,
//     date     TEXT    NOT NULL,   -- ISO-8601
//     price    REAL    NOT NULL,   -- one unit, 6 decimals
//     PRIMARY KEY (asset_id, date)
//   ) WITHOUT ROWID;
class AssetOnlinePricesTable
{
public:
    explicit AssetOnlinePricesTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 15, not the base schema.
    bool createTable();

    bool insert(int assetId, const QVector<Data::DatedPrice>& prices);
    bool removeForAsset(int assetId);
    // The prices of every asset of the account.
    bool removeForAccount(int accountId);

    // The prices of one asset, oldest first.
    [[nodiscard]] QVector<Data::DatedPrice> allForAsset(int assetId) const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_ASSETONLINEPRICESTABLE_H
