#ifndef FINANCEDASHBOARD_DB_TABLES_CATEGORYRULESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_CATEGORYRULESTABLE_H

#include <QString>
#include <QSqlDatabase>

// ── CategoryRulesTable ────────────────────────────────────────────────────────
//
// Owns the SQL of the `category_rules` table: "always put this merchant in this
// category".
// No page writes or reads this table any more (v0.3.3 removed the current accounts): it
// keeps the data of an older database.
//
//   CREATE TABLE category_rules (
//     id          INTEGER PRIMARY KEY AUTOINCREMENT,
//     pattern     TEXT    NOT NULL UNIQUE,  -- a normalized merchant key
//     category    TEXT    NOT NULL,
//     subcategory TEXT    NOT NULL DEFAULT '',
//     priority    INTEGER NOT NULL DEFAULT 0
//   );
//
// `pattern` is a key of Predict::LabelNormalizer::normalize(). Schema step 6
// (Database::migrateTo6()) computes the patterns of an old database again.
//
// Constructed with a connection name; looks up the live QSqlDatabase at call
// time, so it is safe to construct before Database::open() is called — same
// convention as every other table class here.

class CategoryRulesTable
{
public:
    explicit CategoryRulesTable(QString connectionName);

    // Create the table. Called once by Database::open().
    bool createTable();

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_CATEGORYRULESTABLE_H
