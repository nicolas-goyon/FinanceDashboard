#include "CategoryRulesTable.h"
#include "SqlPrepare.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QDebug>
#include <QtLogging>
#include <utility>

CategoryRulesTable::CategoryRulesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase CategoryRulesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

// ── DDL ───────────────────────────────────────────────────────────────────────

bool CategoryRulesTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS category_rules ("
        "  id          INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  pattern     TEXT    NOT NULL UNIQUE,"
        "  category    TEXT    NOT NULL,"
        "  subcategory TEXT    NOT NULL DEFAULT '',"
        "  priority    INTEGER NOT NULL DEFAULT 0"
        ");"
    ));
    if (!success) {
        qWarning() << "[CategoryRulesTable] createTable error:" << query.lastError().text();
    }
    return success;
}
