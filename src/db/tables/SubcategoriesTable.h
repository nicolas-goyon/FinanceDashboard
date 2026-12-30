#ifndef FINANCEDASHBOARD_DB_TABLES_SUBCATEGORIESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_SUBCATEGORIESTABLE_H

#include <QString>
#include <QSqlDatabase>

// ── SubcategoriesTable ────────────────────────────────────────────────────────
//
// Owns the SQL of the `subcategories` table.
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE subcategories (
//     id          INTEGER PRIMARY KEY AUTOINCREMENT,
//     category_id INTEGER NOT NULL,
//     name        TEXT    NOT NULL,
//     color       TEXT    NOT NULL,
//     UNIQUE(category_id, name)
//   );
//   CREATE INDEX idx_subcategories_category ON subcategories(category_id);
//   Later column: is_transfer INTEGER NOT NULL DEFAULT 0 (schema step 20).
//
// Constructed with a connection name; looks up the live QSqlDatabase at call
// time, so it is safe to construct before Database::open() is called.

class SubcategoriesTable
{
public:
    explicit SubcategoriesTable(QString connectionName);

    // Create the table and its index. Called once by Database::open().
    bool createTable();

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOAR