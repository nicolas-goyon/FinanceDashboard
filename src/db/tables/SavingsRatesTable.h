#ifndef FINANCEDASHBOARD_DB_TABLES_SAVINGSRATESTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_SAVINGSRATESTABLE_H

#include "models/SavingsRate.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

// ── SavingsRatesTable ────────────────────────────────────────────────────────
//
// Owns the SQL of the `savings_rates` table (schema step 20): the rates of the
// savings accounts, with their history.
//
//   CREATE TABLE savings_rates (
//     id         INTEGER PRIMARY KEY AUTOINCREMENT,
//     account_id INTEGER NOT NULL,
//     since      TEXT    NOT NULL,             -- ISO-8601
//     percent    REAL    NOT NULL DEFAULT 0,   -- a year
//     UNIQUE (account_id, since)
//   );
class SavingsRatesTable
{
public:
    explicit SavingsRatesTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 20, not the base schema.
    bool createTable();

    // The id of the new row, or -1.
    int insert(const Data::SavingsRate& rate);
    // Changes the day and the rate. False when no row has this id.
    bool update(const Data::SavingsRate& rate);
    bool remove(int rateId);
    // Cascade helper for Database::removeAccount().
    bool removeForAccount(int accountId);

    // The rates of an account, oldest first.
    [[nodiscard]] QVector<Data::SavingsRate> allForAccount(int accountId) const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_SAVINGSRATESTABLE_H
