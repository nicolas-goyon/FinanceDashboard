#ifndef FINANCEDASHBOARD_DB_TABLES_INVESTMENTGOALSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_INVESTMENTGOALSTABLE_H

#include "models/InvestmentGoal.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

// ── InvestmentGoalsTable ─────────────────────────────────────────────────────
//
// Owns the SQL of the `investment_goals` table (schema step 17): the goals of
// the Forecast page.
//
//   CREATE TABLE investment_goals (
//     id           INTEGER PRIMARY KEY AUTOINCREMENT,
//     kind         TEXT    NOT NULL,            -- Data::goalKindToDb()
//     amount_cents INTEGER NOT NULL DEFAULT 0,
//     year         INTEGER NOT NULL DEFAULT 0,
//     UNIQUE (kind, year)                       -- one goal of a kind for a year
//   );
class InvestmentGoalsTable
{
public:
    explicit InvestmentGoalsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 17, not the base schema.
    bool createTable();

    // The id of the new row, or -1.
    int insert(const Data::InvestmentGoal& goal);
    bool update(const Data::InvestmentGoal& goal);
    bool remove(int goalId);

    // The payment first, then the values by year, then the index. A row with
    // an unknown kind (a newer app) is left out.
    [[nodiscard]] QVector<Data::InvestmentGoal> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_INVESTMENTGOALSTABLE_H
