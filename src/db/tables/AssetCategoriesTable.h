#ifndef FINANCEDASHBOARD_DB_TABLES_ASSETCATEGORIESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ASSETCATEGORIESTABLE_H

#include "models/Investment.h"

#include <QString>
#include <QVector>
#include <QSqlDatabase>

// ── AssetCategoriesTable ─────────────────────────────────────────────────────
//
// Owns all SQL that touches the `asset_categories` table (schema step 13):
// the list of the categories of the investment assets (ETF, Stocks, Crypto,
// Metals, …), user-manageable from AccountTypesCategoriesPage.qml. Same shape
// as AccountTypesTable. The assets keep the name of their category as text
// (investment_assets.category), as the accounts keep their type.
//
//   CREATE TABLE asset_categories (
//     id    INTEGER PRIMARY KEY AUTOINCREMENT,
//     name  TEXT    NOT NULL UNIQUE
//   );

class AssetCategoriesTable
{
public:
    explicit AssetCategoriesTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 13, not the base schema.
    bool createTable();

    // Returns the new row id, or -1 on failure (including a UNIQUE(name)
    // violation — callers check for duplicate names themselves first).
    int  insert(const QString& name);
    bool rename(int categoryId, const QString& newName);
    bool remove(int categoryId);

    // All categories, oldest first (insertion order via row id).
    [[nodiscard]] QVector<Data::AssetCategory> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_ASSETCATEGORIESTABLE_H
