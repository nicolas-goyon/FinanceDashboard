#ifndef FINANCEDASHBOARD_DB_TABLES_INVESTMENTASSETSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_INVESTMENTASSETSTABLE_H

#include "models/Investment.h"

#include <QString>
#include <QVector>
#include <QSqlDatabase>

// ── InvestmentAssetsTable ────────────────────────────────────────────────────
//
// Owns the SQL of the `investment_assets` table: the assets of the investment
// accounts (schema step 11). Their buys, sells and prices are in
// `asset_operations` (AssetOperationsTable).
//
//   CREATE TABLE investment_assets (
//     id         INTEGER PRIMARY KEY AUTOINCREMENT,
//     account_id INTEGER NOT NULL,
//     name       TEXT    NOT NULL
//   );
//   Later column: category TEXT NOT NULL DEFAULT '' (schema step 13, the name
//   of an asset category).
//   Later columns: market_symbol, market_name, market_currency TEXT NOT NULL
//   DEFAULT '' (schema step 14, the linked asset of the market data source).
//   Later columns: region, sector, risk_currency TEXT NOT NULL DEFAULT ''
//   (schema step 16, the keys of models/AssetProfile.h).
//   CREATE INDEX idx_investment_assets_account ON investment_assets(account_id);
//
// No foreign key, as in the other tables: Database::removeAccount() and
// Database::removeInvestmentAsset() remove the rows of the other tables.
class InvestmentAssetsTable
{
public:
    explicit InvestmentAssetsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 11, not the base schema.
    bool createTable();

    // Returns the new row id, or -1 on failure.
    int  insert(int accountId, const QString& name, const QString& category);
    bool rename(int assetId, const QString& name);
    bool setCategory(int assetId, const QString& category);
    // A link with an empty symbol removes the link.
    bool setMarketLink(int assetId, const Data::MarketLink& link);
    bool setProfile(int assetId, const Data::AssetProfile& profile);
    // Database::renameAssetCategory()/removeAssetCategory() call these in the
    // same SQL transaction as the change of the list.
    bool renameCategory(const QString& oldName, const QString& newName);
    bool clearCategory(const QString& name);
    bool remove(int assetId);
    bool removeForAccount(int accountId);

    // The assets of one account, in the order of creation, without their
    // operations.
    [[nodiscard]] QVector<Data::InvestmentAsset> allForAccount(int accountId) const;
    // The account of an asset, or -1.
    [[nodiscard]] int accountOf(int assetId) const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_INVESTMENTASSETSTABLE_H
