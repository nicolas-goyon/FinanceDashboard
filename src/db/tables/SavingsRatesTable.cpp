#include "SavingsRatesTable.h"
#include "SqlPrepare.h"

#include <QDate>
#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <QVector>
#include <Qt>
#include <QtLogging>

#include <utility>

SavingsRatesTable::SavingsRatesTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase SavingsRatesTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool SavingsRatesTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS savings_rates ("
        "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  account_id INTEGER NOT NULL,"
        "  since      TEXT    NOT NULL,"
        "  percent    REAL    NOT NULL DEFAULT 0,"
        "  UNIQUE (account_id, since)"
        ");"
    ));
    if (!success) {
        qWarning() << "[SavingsRatesTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int SavingsRatesTable::insert(const Data::SavingsRate& rate)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("INSERT INTO savings_rates (account_id, since, percent) VALUES (?, ?, ?);"))) {
        Sql::logPrepareError(query, "[SavingsRatesTable] insert");
        return -1;
    }
    query.addBindValue(rate.accountId);
    query.addBindValue(rate.since.toString(Qt::ISODate));
    query.addBindValue(rate.percent);
    if (!query.exec()) {
        qWarning() << "[SavingsRatesTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool SavingsRatesTable::update(const Data::SavingsRate& rate)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE savings_rates SET since = ?, percent = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[SavingsRatesTable] update");
        return false;
    }
    query.addBindValue(rate.since.toString(Qt::ISODate));
    query.addBindValue(rate.percent);
    query.addBindValue(rate.id);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[SavingsRatesTable] update error:" << query.lastError().text();
    }
    return success;
}

bool SavingsRatesTable::remove(int rateId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM savings_rates WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[SavingsRatesTable] remove");
        return false;
    }
    query.addBindValue(rateId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[SavingsRatesTable] remove error:" << query.lastError().text();
    }
    return success;
}

bool SavingsRatesTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM savings_rates WHERE account_id = ?;"))) {
        Sql::logPrepareError(query, "[SavingsRatesTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[SavingsRatesTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::SavingsRate> SavingsRatesTable::allForAccount(int accountId) const
{
    QVector<Data::SavingsRate> result;
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "SELECT id, account_id, since, percent FROM savings_rates WHERE account_id = ? ORDER BY since ASC;"))) {
        Sql::logPrepareError(query, "[SavingsRatesTable] allForAccount");
        return result;
    }
    query.addBindValue(accountId);
    if (!query.exec()) {
        qWarning() << "[SavingsRatesTable] allForAccount error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::SavingsRate rate;
        rate.id = query.value(0).toInt();
        rate.accountId = query.value(1).toInt();
        rate.since = QDate::fromString(query.value(2).toString(), Qt::ISODate);
        rate.percent = query.value(3).toDouble();
        result.append(rate);
    }
    return result;
}
