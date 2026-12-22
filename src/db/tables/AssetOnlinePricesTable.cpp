#include "AssetOnlinePricesTable.h"
#include "SqlPrepare.h"

#include <QDate>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtLogging>
#include <utility>

AssetOnlinePricesTable::AssetOnlinePricesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase AssetOnlinePricesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool AssetOnlinePricesTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS asset_online_prices ("
        "  asset_id INTEGER NOT NULL,"
        "  date     TEXT    NOT NULL,"
        "  price    REAL    NOT NULL,"
        "  PRIMARY KEY (asset_id, date)"
        ") WITHOUT ROWID;"));
    if (!success) {
        qWarning() << "[AssetOnlinePricesTable] createTable error:" << query.lastError().text();
    }
    return success;
}

bool AssetOnlinePricesTable::insert(int assetId, const QVector<Data::DatedPrice>& prices)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO asset_online_prices (asset_id, date, price) VALUES (?, ?, ?);"))) {
        Sql::logPrepareError(query, "[AssetOnlinePricesTable] insert");
        return false;
    }
    for (const Data::DatedPrice& price : prices) {
        query.bindValue(0, assetId);
        query.bindValue(1, price.date.toString(Qt::ISODate));
        query.bindValue(2, price.price);
        if (!query.exec()) {
            qWarning() << "[AssetOnlinePricesTable] insert error:" << query.lastError().text();
            return false;
        }
    }
    return true;
}

bool AssetOnlinePricesTable::removeForAsset(int assetId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM asset_online_prices WHERE asset_id = ?;"))) {
        Sql::logPrepareError(query, "[AssetOnlinePricesTable] removeForAsset");
        return false;
    }
    query.addBindValue(assetId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOnlinePricesTable] removeForAsset error:" << query.lastError().text();
    }
    return success;
}

bool AssetOnlinePricesTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "DELETE FROM asset_online_prices"
            " WHERE asset_id IN (SELECT id FROM investment_assets WHERE account_id = ?);"))) {
        Sql::logPrepareError(query, "[AssetOnlinePricesTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOnlinePricesTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::DatedPrice> AssetOnlinePricesTable::allForAsset(int assetId) const
{
    QVector<Data::DatedPrice> result;
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "SELECT date, price FROM asset_online_prices WHERE asset_id = ? ORDER BY date ASC;"))) {
        Sql::logPrepareError(query, "[AssetOnlinePricesTable] allForAsset");
        return result;
    }
    query.addBindValue(assetId);
    if (!query.exec()) {
        qWarning() << "[AssetOnlinePricesTable] allForAsset error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        result.append({QDate::fromString(query.value(0).toString(), Qt::ISODate), query.value(1).toDouble()});
    }
    return result;
}
