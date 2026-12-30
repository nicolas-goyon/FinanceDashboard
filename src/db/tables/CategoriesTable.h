#ifndef FINANCEDASHBOARD_DB_TABLES_CATEGORIESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_CATEGORIESTABLE_H

#include <QString>
#include <QSqlDatabase>

// ── CategoriesTable ───────────────────────────────────────────────────────────
//
// Owns the SQL of the `categories` table: the categories of the operations.
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE categories (
//     id    INTEGER PRIMARY KEY AUTOINCREMENT,
//     name  TEXT    NOT NULL UNIQUE,
//     color TEXT    NOT NULL
//   );
//
// Constructed with a connection name; looks up the live QSqlDatabase at call
// time via QSqlDatabase::database(connectionName), so it is safe to construct
// before Database::open() is called.

class CategoriesTable
{
public:
    explicit CategoriesTable(QString connectionName);

    // Create the table. Called once by Database::open().
    bool createTable();

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_T