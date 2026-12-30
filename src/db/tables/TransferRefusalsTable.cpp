#include "TransferRefusalsTable.h"
#include "SqlPrepare.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QtLogging>

#include <utility>

TransferRefusalsTable::TransferRefusalsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase TransferRefusalsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool TransferRefusalsTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS transfer_refusals ("
        "  from_source TEXT    NOT NULL,"
        "  from_id     INTEGER NOT NULL,"
        "  to_source   TEXT    NOT NULL,"
        "  to_id       INTEGER NOT NULL,"
        "  PRIMARY KEY (from_source, from_id, to_source, to_id)"
        ");"
    ));
    if (!success) {
        qWarning() << "[TransferRefusalsTable] createTable error:" << query.lastError().text();
    }
    return success;
}
