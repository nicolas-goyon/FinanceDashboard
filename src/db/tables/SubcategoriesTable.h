#ifndef FINANCEDASHBOARD_DB_TABLES_SUBCATEGORIESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_SUBCATEGORIESTABLE_H

#include "models/Category.h"

#include <QString>
#include <QVector>
#include <QSqlDatabase>

// ── SubcategoriesTable ────────────────────────────────────────────────────────
//
// Owns all SQL that touches the `subcategories` table.
//
//   CREATE TABLE subcategories (
//     id          INTEGER PRIMARY KEY AUTOINCREMENT,
//     category_id INTEGER NOT NULL,
//     name        TEXT    NOT NULL,
//     color       TEXT    NOT NULL,
//     UNIQUE(category_id, name)
//   );
//   CREATE INDEX idx_subcategories_category ON subcategories(category_id);
//   Later column: is_transfer INTEGER NOT NULL DEFAULT 0 (schema step 19,
//   Data::Subcategory::internalTransfer).
//
// Constructed with a connection name; looks up the live QSqlDatabase at call
// time, so it is safe to construct before Database::open() is called.

class SubcategoriesTable
{
public:
    explicit SubcategoriesTable(QString connectionName);

    // Create the table and its index. Called once by Database::open().
    bool createTable();

    // Insert a new subcategory under categoryId. Returns the new row id, or
    // -1 on failure (including the UNIQUE(category_id, name) violation).
    // Callers check for duplicate names themselves first, same convention
    // as CategoriesTable::insert().
    int insert(int categoryId, const QString& name, const QString& color, bool internalTransfer = false);

    bool rename(int subcategoryId, const QString& newName);
    bool setColor(int subcategoryId, const QString& color);
    bool setInternalTransfer(int subcategoryId, bool on);
    bool remove(int subcategoryId);

    // Delete every subcategory belonging to categoryId. Called by
    // Database::removeCategory() before deleting the category row itself —
    // a manual cascade.
    bool removeForCategory(int categoryId);

    // All subcategories for one category, oldest first (insertion order).
    [[nodiscard]] QVector<Data::Subcategory> allForCategory(int categoryId) const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOAR