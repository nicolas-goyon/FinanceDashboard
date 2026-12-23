#include "InvestmentGoalsTable.h"
#include "SqlPrepare.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <QVector>
#include <QtLogging>

#include <algorithm>
#include <tuple>
#include <utility>

InvestmentGoalsTable::InvestmentGoalsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase InvestmentGoalsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool InvestmentGoalsTable::createTable()
{
    QSqlQuery query(db());
    const bool success = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS investment_goals ("
        "  id           INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  kind         TEXT    NOT NULL,"
        "  amount_cents INTEGER NOT NULL DEFAULT 0,"
        "  year         INTEGER NOT NULL DEFAULT 0,"
        "  UNIQUE (kind, year)"
        ");"
    ));
    if (!success) {
        qWarning() << "[InvestmentGoalsTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int InvestmentGoalsTable::insert(const Data::InvestmentGoal& goal)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("INSERT INTO investment_goals (kind, amount_cents, year) VALUES (?, ?, ?);"))) {
        Sql::logPrepareError(query, "[InvestmentGoalsTable] insert");
        return -1;
    }
    query.addBindValue(Data::goalKindToDb(goal.kind));
    query.addBindValue(goal.amountCents);
    query.addBindValue(goal.year);
    if (!query.exec()) {
        qWarning() << "[InvestmentGoalsTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool InvestmentGoalsTable::update(const Data::InvestmentGoal& goal)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE investment_goals SET kind = ?, amount_cents = ?, year = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentGoalsTable] update");
        return false;
    }
    query.addBindValue(Data::goalKindToDb(goal.kind));
    query.addBindValue(goal.amountCents);
    query.addBindValue(goal.year);
    query.addBindValue(goal.id);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[InvestmentGoalsTable] update error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentGoalsTable::remove(int goalId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM investment_goals WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentGoalsTable] remove");
        return false;
    }
    query.addBindValue(goalId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentGoalsTable] remove error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::InvestmentGoal> InvestmentGoalsTable::all() const
{
    QVector<Data::InvestmentGoal> result;
    QSqlQuery query(db());
    if (!query.exec(QStringLiteral("SELECT id, kind, amount_cents, year FROM investment_goals;"))) {
        qWarning() << "[InvestmentGoalsTable] all error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::InvestmentGoal goal;
        goal.id = query.value(0).toInt();
        if (!Data::goalKindFromDb(query.value(1).toString(), goal.kind)) {
            continue;
        }
        goal.amountCents = query.value(2).toLongLong();
        goal.year = query.value(3).toInt();
        result.append(goal);
    }
    std::sort(result.begin(), result.end(), [](const Data::InvestmentGoal& a, const Data::InvestmentGoal& b) {
        return std::tuple(a.kind, a.year) < std::tuple(b.kind, b.year);
    });
    return result;
}
