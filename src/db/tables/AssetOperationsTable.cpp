#include "AssetOperationsTable.h"
#include "SqlPrepare.h"
#include "calc/InvestmentCalc.h"
#include "utils/Money.h"

#include <QDate>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtLogging>
#include <utility>

namespace {

constexpr const char* kSelect = "SELECT id, asset_id, date, kind, quantity, unit_price, fees, transfer_id FROM asset_operations";

// One row of kSelect; false when its kind is not known.
bool readRow(const QSqlQuery& query, Data::AssetOperation& op)
{
    op.id = query.value(0).toInt();
    op.assetId = query.value(1).toInt();
    op.date = QDate::fromString(query.value(2).toString(), Qt::ISODate);
    op.quantity = query.value(4).toDouble();
    op.unitPrice = query.value(5).toDouble();
    op.fees = query.value(6).toDouble();
    op.transferId = query.value(7).toInt();
    return Data::assetOperationKindFromDb(query.value(3).toString(), op.kind);
}

} // namespace

AssetOperationsTable::AssetOperationsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase AssetOperationsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool AssetOperationsTable::createTable()
{
    QSqlQuery query(db());
    const bool success =
        query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS asset_operations ("
            "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  asset_id   INTEGER NOT NULL,"
            "  date       TEXT    NOT NULL,"
            "  kind       TEXT    NOT NULL,"
            "  quantity   REAL    NOT NULL DEFAULT 0,"
            "  unit_price REAL    NOT NULL DEFAULT 0,"
            "  fees       REAL    NOT NULL DEFAULT 0"
            ");"
        )) &&
        query.exec(QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_asset_operations_asset ON asset_operations(asset_id);"
        ));
    if (!success) {
        qWarning() << "[AssetOperationsTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int AssetOperationsTable::insert(const Data::AssetOperation& operation)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "INSERT INTO asset_operations (asset_id, date, kind, quantity, unit_price, fees)"
            " VALUES (?, ?, ?, ?, ?, ?);"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] insert");
        return -1;
    }
    const bool price = operation.kind == Data::AssetOperationKind::Price;
    query.addBindValue(operation.assetId);
    query.addBindValue(operation.date.isValid() ? operation.date.toString(Qt::ISODate) : QString());
    query.addBindValue(Data::assetOperationKindToDb(operation.kind));
    query.addBindValue(price ? 0.0 : InvestmentCalc::roundQuantity(operation.quantity));
    query.addBindValue(InvestmentCalc::roundPrice(operation.unitPrice));
    query.addBindValue(price ? 0.0 : Money::roundToCents(operation.fees));
    if (!query.exec()) {
        qWarning() << "[AssetOperationsTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool AssetOperationsTable::update(const Data::AssetOperation& operation)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "UPDATE asset_operations SET date = ?, kind = ?, quantity = ?, unit_price = ?, fees = ?"
            " WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] update");
        return false;
    }
    const bool price = operation.kind == Data::AssetOperationKind::Price;
    query.addBindValue(operation.date.isValid() ? operation.date.toString(Qt::ISODate) : QString());
    query.addBindValue(Data::assetOperationKindToDb(operation.kind));
    query.addBindValue(price ? 0.0 : InvestmentCalc::roundQuantity(operation.quantity));
    query.addBindValue(InvestmentCalc::roundPrice(operation.unitPrice));
    query.addBindValue(price ? 0.0 : Money::roundToCents(operation.fees));
    query.addBindValue(operation.id);
    if (!query.exec()) {
        qWarning() << "[AssetOperationsTable] update error:" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() == 1;
}

bool AssetOperationsTable::remove(int operationId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM asset_operations WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] remove");
        return false;
    }
    query.addBindValue(operationId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOperationsTable] remove error:" << query.lastError().text();
    }
    return success;
}

bool AssetOperationsTable::removePricesOn(int assetId, const QDate& date)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "DELETE FROM asset_operations WHERE asset_id = ? AND date = ? AND kind = 'price';"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] removePricesOn");
        return false;
    }
    query.addBindValue(assetId);
    query.addBindValue(date.toString(Qt::ISODate));
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOperationsTable] removePricesOn error:" << query.lastError().text();
    }
    return success;
}

bool AssetOperationsTable::removeForAsset(int assetId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM asset_operations WHERE asset_id = ?;"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] removeForAsset");
        return false;
    }
    query.addBindValue(assetId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOperationsTable] removeForAsset error:" << query.lastError().text();
    }
    return success;
}

bool AssetOperationsTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "DELETE FROM asset_operations"
            " WHERE asset_id IN (SELECT id FROM investment_assets WHERE account_id = ?);"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AssetOperationsTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::AssetOperation> AssetOperationsTable::allForAsset(int assetId) const
{
    QVector<Data::AssetOperation> result;
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("%1 WHERE asset_id = ? ORDER BY date ASC, id ASC;")
                           .arg(QLatin1String(kSelect)))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] allForAsset");
        return result;
    }
    query.addBindValue(assetId);
    if (!query.exec()) {
        qWarning() << "[AssetOperationsTable] allForAsset error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::AssetOperation op;
        if (readRow(query, op)) {
            result.append(op);
        } else {
            qWarning() << "[AssetOperationsTable] allForAsset: operation" << op.id << "has an unknown kind";
        }
    }
    return result;
}

Data::AssetOperation AssetOperationsTable::byId(int operationId) const
{
    Data::AssetOperation op;
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("%1 WHERE id = ?;").arg(QLatin1String(kSelect)))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] byId");
        return op;
    }
    query.addBindValue(operationId);
    if (!query.exec() || !query.next() || !readRow(query, op)) {
        return Data::AssetOperation{};
    }
    return op;
}

QVector<Data::AssetTrade> AssetOperationsTable::allTrades() const
{
    QVector<Data::AssetTrade> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral(
            "SELECT o.id, o.asset_id, o.date, o.kind, o.quantity, o.unit_price, o.fees, o.transfer_id,"
            " a.account_id, a.name"
            " FROM asset_operations o JOIN investment_assets a ON a.id = o.asset_id"
            " WHERE o.kind <> 'price' ORDER BY o.date ASC, o.id ASC;"))) {
        qWarning() << "[AssetOperationsTable] allTrades error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::AssetTrade trade;
        if (readRow(query, trade.operation)) {
            trade.accountId = query.value(8).toInt();
            trade.assetName = query.value(9).toString();
            result.append(trade);
        }
    }
    return result;
}

bool AssetOperationsTable::setTransferId(int operationId, int transferId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE asset_operations SET transfer_id = ? WHERE id = ? AND kind <> 'price';"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] setTransferId");
        return false;
    }
    query.addBindValue(transferId);
    query.addBindValue(operationId);
    if (!query.exec() || query.numRowsAffected() != 1) {
        qWarning() << "[AssetOperationsTable] setTransferId error:" << query.lastError().text();
        return false;
    }
    return true;
}

bool AssetOperationsTable::reopenTransfer(int transferId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE asset_operations SET transfer_id = 0 WHERE transfer_id = ?;"))) {
        Sql::logPrepareError(query, "[AssetOperationsTable] reopenTransfer");
        return false;
    }
    query.addBindValue(transferId);
    if (!query.exec()) {
        qWarning() << "[AssetOperationsTable] reopenTransfer error:" << query.lastError().text();
        return false;
    }
    return true;
}
