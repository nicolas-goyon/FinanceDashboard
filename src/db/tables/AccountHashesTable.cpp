#include "AccountHashesTable.h"
#include "SqlPrepare.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QVariant>
#include <QDebug>
#include <QtLogging>
#include <utility>

AccountHashesTable::AccountHashesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase AccountHashesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool AccountHashesTable::createTable()
{
    QSqlQuery query(db());
    const bool success =
        query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS account_hashes ("
            "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  account_id INTEGER NOT NULL,"
            "  hash       TEXT    NOT NULL,"
            "  source     TEXT    NOT NULL DEFAULT 'manual',"
            "  UNIQUE(account_id, hash)"
            ");"
        )) &&
        query.exec(QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_account_hashes_account"
            " ON account_hashes(account_id);"
        )) &&
        query.exec(QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_account_hashes_hash"
            " ON account_hashes(hash);"
        ));

    if (!success) {
        qWarning() << "[AccountHashesTable] createTable error:" << query.lastError().text();
    }
    return success;
}

bool AccountHashesTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM account_hashes WHERE account_id = ?;"))) {
        Sql::logPrepareError(query, "[AccountHashesTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);

    const bool success = query.exec();
    if (!success) {
        qWarning() << "[AccountHashesTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}
