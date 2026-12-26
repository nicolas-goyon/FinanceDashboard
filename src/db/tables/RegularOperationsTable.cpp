#include "RegularOperationsTable.h"
#include "SqlPrepare.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <QVector>
#include <QtLogging>

#include <utility>

namespace {

// The values of the columns, in the order of the INSERT and of the UPDATE.
void bindValues(QSqlQuery& query, const Data::RegularOperation& operation)
{
    query.addBindValue(operation.accountId);
    query.addBindValue(operation.name.trimmed());
    query.addBindValue(operation.pattern);
    query.addBindValue(operation.credit ? 1 : 0);
    query.addBindValue(operation.amountCents);
    query.addBindValue(operation.date.toString(Qt::ISODate));
    query.addBindValue(operation.periodMonths);
    query.addBindValue(Data::regularKindToDb(operation.kind));
    query.addBindValue(operation.refused ? 1 : 0);
}

} // namespace

RegularOperationsTable::RegularOperationsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase RegularOperationsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool RegularOperationsTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS regular_operations ("
        "  id            INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  account_id    INTEGER NOT NULL,"
        "  name          TEXT    NOT NULL,"
        "  pattern       TEXT    NOT NULL,"
        "  credit        INTEGER NOT NULL DEFAULT 0,"
        "  amount_cents  INTEGER NOT NULL,"
        "  date          TEXT    NOT NULL,"
        "  period_months INTEGER NOT NULL,"
        "  kind          TEXT    NOT NULL,"
        "  refused       INTEGER NOT NULL DEFAULT 0"
        ");"
    ));
    if (!success) {
        qWarning() << "[RegularOperationsTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int RegularOperationsTable::insert(const Data::RegularOperation& operation)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "INSERT INTO regular_operations (account_id, name, pattern, credit, amount_cents, date, period_months, kind, refused) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);"))) {
        Sql::logPrepareError(query, "[RegularOperationsTable] insert");
        return -1;
    }
    bindValues(query, operation);
    if (!query.exec()) {
        qWarning() << "[RegularOperationsTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool RegularOperationsTable::update(const Data::RegularOperation& operation)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "UPDATE regular_operations SET account_id = ?, name = ?, pattern = ?, credit = ?, amount_cents = ?, date = ?, "
            "period_months = ?, kind = ?, refused = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[RegularOperationsTable] update");
        return false;
    }
    bindValues(query, operation);
    query.addBindValue(operation.id);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[RegularOperationsTable] update error:" << query.lastError().text();
    }
    return success;
}

bool RegularOperationsTable::remove(int operationId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM regular_operations WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[RegularOperationsTable] remove");
        return false;
    }
    query.addBindValue(operationId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[RegularOperationsTable] remove error:" << query.lastError().text();
    }
    return success;
}

bool RegularOperationsTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM regular_operations WHERE account_id = ?;"))) {
        Sql::logPrepareError(query, "[RegularOperationsTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[RegularOperationsTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::RegularOperation> RegularOperationsTable::all() const
{
    QVector<Data::RegularOperation> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral("SELECT id, account_id, name, pattern, credit, amount_cents, date, period_months, kind, refused "
                                   "FROM regular_operations ORDER BY id;"))) {
        qWarning() << "[RegularOperationsTable] all error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::RegularOperation operation;
        int column = 0;
        operation.id = query.value(column++).toInt();
        operation.accountId = query.value(column++).toInt();
        operation.name = query.value(column++).toString();
        operation.pattern = query.value(column++).toString();
        operation.credit = query.value(column++).toBool();
        operation.amountCents = query.value(column++).toLongLong();
        operation.date = QDate::fromString(query.value(column++).toString(), Qt::ISODate);
        operation.periodMonths = query.value(column++).toInt();
        if (!Data::regularKindFromDb(query.value(column++).toString(), operation.kind)) {
            continue;
        }
        operation.refused = query.value(column).toBool();
        result.append(operation);
    }
    return result;
}
