#include "RegularOperationsTable.h"
#include "SqlPrepare.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <QtLogging>

#include <utility>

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
