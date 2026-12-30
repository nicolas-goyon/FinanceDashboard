#include "AccountsTable.h"
#include "SqlPrepare.h"
#include "SqlText.h"
#include "models/Account.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>
#include <QDebug>
#include <QtLogging>
#include <QtTypes>
#include <optional>
#include <utility>

namespace {
// Column indices for the SELECT in all() (must match its column list order).
constexpr int kColId = 0;
constexpr int kColName = 1;
constexpr int kColType = 2;
constexpr int kColCategory = 3;
constexpr int kColCurrency = 4;
constexpr int kColNotes = 5;
constexpr int kColInNetWorth = 6;
constexpr int kColKind = 7;
constexpr int kColCeiling = 8;
} // namespace

AccountsTable::AccountsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase AccountsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool AccountsTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS accounts ("
        "  id       INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name     TEXT    NOT NULL UNIQUE,"
        "  type     TEXT    NOT NULL DEFAULT '',"
        "  category TEXT    NOT NULL DEFAULT '',"
        "  currency TEXT    NOT NULL DEFAULT 'EUR',"
        "  notes    TEXT    NOT NULL DEFAULT ''"
        ");"
    ));
    if (!success) {
        qWarning() << "[AccountsTable] createTable error:" << query.lastError().text();
    }
    return success;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — mirrors the table's
// (name, type, category, currency, notes, kind) column order used consistently by
// every call site (Database::addAccount() and AccountController).
int AccountsTable::insert(const QString& name, const QString& type, const QString& category,
                           const QString& currency, const QString& notes, Data::AccountKind kind)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
        "INSERT INTO accounts (name, type, category, currency, notes, kind)"
        " VALUES (?, ?, ?, ?, ?, ?);"
    ))) {
        Sql::logPrepareError(query, "[AccountsTable] insert");
        return -1;
    }
    // type, category and notes are optional (DEFAULT ''): a null QString is
    // written as '' (#125). The name and the currency are required:
    // Database::addAccount() refuses an empty one.
    query.addBindValue(name);
    query.addBindValue(Sql::text(type));
    query.addBindValue(Sql::text(category));
    query.addBindValue(currency);
    query.addBindValue(Sql::text(notes));
    query.addBindValue(Data::kindToString(kind));

    if (!query.exec()) {
        qWarning() << "[AccountsTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — mirrors the table's
// (name, type, category, currency, notes, kind) column order used consistently by
// every call site (Database::updateAccount() and AccountController).
bool AccountsTable::update(int accountId, const QString& name, const QString& type, const QString& category,
                           const QString& currency, const QString& notes, Data::AccountKind kind)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
        "UPDATE accounts SET name = ?, type = ?, category = ?,"
        " currency = ?, notes = ?, kind = ? WHERE id = ?;"
    ))) {
        Sql::logPrepareError(query, "[AccountsTable] update");
        return false;
    }
    query.addBindValue(name);
    query.addBindValue(Sql::text(type));
    query.addBindValue(Sql::text(category));
    query.addBindValue(currency);
    query.addBindValue(Sql::text(notes));
    query.addBindValue(Data::kindToString(kind));
    query.addBindValue(accountId);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AccountsTable] update error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::setInNetWorth(int accountId, bool inNetWorth)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE accounts SET in_net_worth = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] setInNetWorth");
        return false;
    }
    query.addBindValue(inNetWorth ? 1 : 0);
    query.addBindValue(accountId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[AccountsTable] setInNetWorth error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::setCeiling(int accountId, std::optional<qint64> cents)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE accounts SET ceiling_cents = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] setCeiling");
        return false;
    }
    query.addBindValue(cents ? QVariant(*cents) : QVariant()); // NULL: the legal ceiling
    query.addBindValue(accountId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[AccountsTable] setCeiling error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::setPosition(int accountId, int position)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE accounts SET position = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] setPosition");
        return false;
    }
    query.addBindValue(position);
    query.addBindValue(accountId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[AccountsTable] setPosition error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::remove(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM accounts WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] remove");
        return false;
    }
    query.addBindValue(accountId);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AccountsTable] remove error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::renameType(const QString& oldName, const QString& newName)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE accounts SET type = ? WHERE type = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] renameType");
        return false;
    }
    query.addBindValue(newName);
    query.addBindValue(oldName);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AccountsTable] renameType error:" << query.lastError().text();
    }
    return success;
}

bool AccountsTable::renameCategory(const QString& oldName, const QString& newName)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE accounts SET category = ? WHERE category = ?;"))) {
        Sql::logPrepareError(query, "[AccountsTable] renameCategory");
        return false;
    }
    query.addBindValue(newName);
    query.addBindValue(oldName);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AccountsTable] renameCategory error:" << query.lastError().text();
    }
    return success;
}

namespace {
// An account whose `column` (a column name of this file: "type" or
// "category") is not empty and not in `kept` gets an empty value. Only the
// names to clear need an UPDATE.
bool clearValuesExcept(const QSqlDatabase& database, const char* column, const QStringList& kept, int& cleared)
{
    cleared = 0;
    const QString name = QLatin1String(column);
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT DISTINCT %1 FROM accounts WHERE %1 <> '';").arg(name))) {
        qWarning() << "[AccountsTable] clear" << name << "error:" << query.lastError().text();
        return false;
    }
    QStringList toClear;
    while (query.next()) {
        const QString value = query.value(0).toString();
        if (!kept.contains(value)) {
            toClear.append(value);
        }
    }
    query.finish();
    QSqlQuery update(database);
    if (!update.prepare(QStringLiteral("UPDATE accounts SET %1 = '' WHERE %1 = ?;").arg(name))) {
        Sql::logPrepareError(update, "[AccountsTable] clearValuesExcept");
        return false;
    }
    for (const QString& value : std::as_const(toClear)) {
        update.addBindValue(value);
        if (!update.exec()) {
            qWarning() << "[AccountsTable] clear" << name << "error:" << update.lastError().text();
            return false;
        }
        cleared += update.numRowsAffected();
    }
    return true;
}
} // namespace

bool AccountsTable::clearTypesExcept(const QStringList& kept, int& cleared)
{
    return clearValuesExcept(db(), "type", kept, cleared);
}

bool AccountsTable::clearCategoriesExcept(const QStringList& kept, int& cleared)
{
    return clearValuesExcept(db(), "category", kept, cleared);
}

QVector<Data::Account> AccountsTable::all() const
{
    QVector<Data::Account> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral(
            "SELECT id, name, type, category, currency, notes, in_net_worth, kind, ceiling_cents"
            " FROM accounts ORDER BY position IS NULL, position ASC, id ASC;"))) {
        qWarning() << "[AccountsTable] all error:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        Data::Account acc;
        acc.id       = query.value(kColId).toInt();
        acc.name     = query.value(kColName).toString();
        acc.type     = query.value(kColType).toString();
        acc.category = query.value(kColCategory).toString();
        acc.currency = query.value(kColCurrency).toString();
        acc.notes    = query.value(kColNotes).toString();
        acc.inNetWorth = query.value(kColInNetWorth).toInt() != 0;
        acc.kind     = Data::kindFromString(query.value(kColKind).toString());
        if (const QVariant ceiling = query.value(kColCeiling); !ceiling.isNull()) {
            acc.ceilingCents = ceiling.toLongLong();
        }
        result << acc;
    }
    return result;
}