#include "SubcategoriesTable.h"
#include "SqlPrepare.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QDebug>
#include <QtLogging>
#include <utility>

SubcategoriesTable::SubcategoriesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase SubcategoriesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

// ── DDL ───────────────────────────────────────────────────────────────────────

bool SubcategoriesTable::createTable()
{
    QSqlQuery query(db());
    const bool success =
        query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS subcategories ("
            "  id          INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  category_id INTEGER NOT NULL,"
            "  name        TEXT    NOT NULL,"
            "  color       TEXT    NOT NULL,"
            "  UNIQUE(category_id, name)"
            ");"
        )) &&
        query.exec(QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_subcategories_category"
            " ON subcategories(category_id);"
        ));

    if (!success) {
        qWarning() << "[SubcategoriesTable] createTable error:" << query.lastError().text();
    }
    return success;
}
