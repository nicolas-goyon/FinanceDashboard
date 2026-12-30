#ifndef FINANCEDASHBOARD_DB_TABLES_ACCOUNTTYPESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ACCOUNTTYPESTABLE_H

#include "models/Account.h"

#include <QString>
#include <QVector>
#include <QSqlDatabase>

// ── AccountTypesTable ─────────────────────────────────────────────────────────
//
// Owns all SQL that touches the `account_types` table — the banking/
// financial product list for accounts (CCP, Livret A, Assurance Vie, …),
// user-manageable from AccountTypesCategoriesPage.qml. Schema step 25 adds the
// column `color` (TEXT NOT NULL DEFAULT ''): the outline of the account tabs.
// Empty: the default colour of the name (Data::defaultAccountTypeColor()).
//
//   CREATE TABLE account_types (
//     id    INTEGER PRIMARY KEY AUTOINCREMENT,
//     name  TEXT    NOT NULL UNIQUE
//   );

class AccountTypesTable
{
public:
    explicit AccountTypesTable(QString connectionName);

    bool createTable();

    // Returns the new row id, or -1 on failure (including a UNIQUE(name)
    // violation — callers check for duplicate names themselves first).
    int  insert(const QString& name);
    bool rename(int typeId, const QString& newName);
    // An empty colour: back to the default one.
    bool setColor(int typeId, const QString& color);
    bool remove(int typeId);

    // All types, oldest first (insertion order via row id).
    [[nodiscard]] QVector<Data::AccountType> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_ACCOUNTTYPES