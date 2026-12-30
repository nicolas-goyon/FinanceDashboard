#include "CategoriesTable.h"
#include "SqlPrepare.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QDebug>
#include <QtLogging>
#include <utility>

CategoriesTable::CategoriesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase CategoriesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

// ── DDL ───────────────────────────────────────────────────────────────────────

bool CategoriesTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS categories ("
        "  id    INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name  TEXT    NOT NULL UNIQUE,"
        "  color TEXT    NOT NULL"
        ");"
    ));
    if (!success) {
        qWarning() << "[CategoriesTable] createTable error:" << query.lastError().text();
    }
    return success;
}
