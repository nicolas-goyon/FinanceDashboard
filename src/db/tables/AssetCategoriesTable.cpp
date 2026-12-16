#include "AssetCategoriesTable.h"
#include "SqlPrepare.h"
#include "models/Investment.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QVariant>
#include <QVector>
#include <QDebug>
#include <QtLogging>
#include <utility>

AssetCategoriesTable::AssetCategoriesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase AssetCategoriesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool AssetCategoriesTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS asset_categories ("
        "  id    INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name  TEXT    NOT NULL UNIQUE"
        ");"
    ));
    if (!success) {
        qWarning() << "[AssetCategoriesTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int AssetCategoriesTable::insert(const QString& name)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("INSERT INTO asset_categories (name) VALUES (?);"))) {
        Sql::logPrepareError(query, "[AssetCategoriesTable] insert");
        return -1;
    }
    query.addBindValue(name);

    if (!query.exec()) {
        qWarning() << "[AssetCategoriesTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool AssetCategoriesTable::rename(int categoryId, const QString& newName)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE asset_categories SET name = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AssetCategoriesTable] rename");
        return false;
    }
    query.addBindValue(newName);
    query.addBindValue(categoryId);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetCategoriesTable] rename error:" << query.lastError().text();
    }
    return success;
}

bool AssetCategoriesTable::remove(int categoryId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM asset_categories WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AssetCategoriesTable] remove");
        return false;
    }
    query.addBindValue(categoryId);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetCategoriesTable] remove error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::AssetCategory> AssetCategoriesTable::all() const
{
    QVector<Data::AssetCategory> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral("SELECT id, name FROM asset_categories ORDER BY id ASC;"))) {
        qWarning() << "[AssetCategoriesTable] all error:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        Data::AssetCategory category;
        category.id   = query.value(0).toInt();
        category.name = query.value(1).toString();
        result << category;
    }
    return result;
}