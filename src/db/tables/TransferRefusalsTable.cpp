#include "TransferRefusalsTable.h"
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

QString sourceToDb(Data::TransferSource source)
{
    return source == Data::TransferSource::Transaction ? QStringLiteral("transaction") : QStringLiteral("asset_operation");
}

Data::TransferSource sourceFromDb(const QString& text)
{
    return text == QLatin1String("transaction") ? Data::TransferSource::Transaction : Data::TransferSource::AssetOperation;
}

} // namespace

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

bool TransferRefusalsTable::insert(const Data::TransferRefusal& refusal)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "INSERT INTO transfer_refusals (from_source, from_id, to_source, to_id) VALUES (?, ?, ?, ?)"
            " ON CONFLICT DO NOTHING;"))) {
        Sql::logPrepareError(query, "[TransferRefusalsTable] insert");
        return false;
    }
    query.addBindValue(sourceToDb(refusal.from.source));
    query.addBindValue(refusal.from.id);
    query.addBindValue(sourceToDb(refusal.to.source));
    query.addBindValue(refusal.to.id);
    if (!query.exec()) {
        qWarning() << "[TransferRefusalsTable] insert error:" << query.lastError().text();
        return false;
    }
    return true;
}

QVector<Data::TransferRefusal> TransferRefusalsTable::all() const
{
    QVector<Data::TransferRefusal> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral("SELECT from_source, from_id, to_source, to_id FROM transfer_refusals;"))) {
        qWarning() << "[TransferRefusalsTable] all error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        result.append(Data::TransferRefusal{{sourceFromDb(query.value(0).toString()), query.value(1).toInt()},
                                            {sourceFromDb(query.value(2).toString()), query.value(3).toInt()}});
    }
    return result;
}
