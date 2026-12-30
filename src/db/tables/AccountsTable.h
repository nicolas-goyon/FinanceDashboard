#ifndef FINANCEDASHBOARD_DB_TABLES_ACCOUNTSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_ACCOUNTSTABLE_H

#include "models/Account.h"

#include <QString>
#include <QStringList>
#include <QVector>
#include <QSqlDatabase>
#include <QtTypes>

#include <optional>

// ── AccountsTable ─────────────────────────────────────────────────────────────
//
// Owns all SQL that touches the `accounts` table. Mirrors CategoriesTable's shape. Hashes are NOT
// populated here — Database::loadAccounts() fills those in from
// AccountHashesTable, same composition pattern as
// Database::loadCategories().
//
// Deliberately does NOT store iban/bic/account-number (product decision; these were MOCK fields used only
// to demo hash derivation, removed once that became a real, sensitive
// concern). Matching a statement to an account is purely via the
// account_hashes table now.
//
//   CREATE TABLE accounts (
//     id       INTEGER PRIMARY KEY AUTOINCREMENT,
//     name     TEXT    NOT NULL UNIQUE,
//     type     TEXT    NOT NULL DEFAULT '',
//     category TEXT    NOT NULL DEFAULT '',
//     currency TEXT    NOT NULL DEFAULT 'EUR',
//     notes    TEXT    NOT NULL DEFAULT ''
//   );
//   Later columns (Database migrations): in_net_worth (step 8), kind (step 12,
//   "current", "investment" or "savings", see Data::AccountKind),
//   ceiling_cents (step 21, NULL for the legal ceiling of the type).

class AccountsTable
{
public:
    explicit AccountsTable(QString connectionName);

    bool createTable();

    // Returns the new row id, or -1 on failure (including a UNIQUE(name)
    // violation — callers check for duplicate names themselves first).
    int insert(const QString& name, const QString& type, const QString& category,
               const QString& currency, const QString& notes, Data::AccountKind kind);

    // Full-row update (all fields at once — no per-field setters, unlike
    // CategoriesTable, since AccountController's edit dialog always submits
    // every field together).
    bool update(int accountId, const QString& name, const QString& type, const QString& category,
                const QString& currency, const QString& notes, Data::AccountKind kind);

    // Deletes the account row itself only — does NOT cascade to hashes or
    // transactions. Callers must delete those first (see
    // Database::removeAccount(), which does all three in one transaction).
    bool remove(int accountId);

    // The net worth flag of the account (#206). False when no row changes.
    bool setInNetWorth(int accountId, bool inNetWorth);
    // The ceiling of a savings account (Data::Account::ceilingCents). False
    // when no row changes.
    bool setCeiling(int accountId, std::optional<qint64> cents);

    // Renames (#34). The accounts store their type and category names as
    // text, not as ids: Database::renameAccountType()/renameAccountCategory()
    // call these in the same SQL transaction as the rename itself.
    bool renameType(const QString& oldName, const QString& newName);
    bool renameCategory(const QString& oldName, const QString& newName);

    // Resets of the account types and the account categories (#239): an
    // account whose type (or category) is not empty and not in `kept` gets
    // none. `cleared` is the number of accounts that changed. Database::
    // replaceAccountTypes()/replaceAccountCategories() call these in the same
    // SQL transaction as the new list.
    bool clearTypesExcept(const QStringList& kept, int& cleared);
    bool clearCategoriesExcept(const QStringList& kept, int& cleared);

    // The place of the account in the lists (column position, schema step 25).
    // False when no row changes.
    bool setPosition(int accountId, int position);

    // All accounts: those that the user put in order first, then the others,
    // oldest first. Hashes left empty.
    [[nodiscard]] QVector<Data::Account> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_AC