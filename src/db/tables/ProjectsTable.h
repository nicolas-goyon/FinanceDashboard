#ifndef FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H

#include "models/Project.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

class QSqlQuery;

// ── ProjectsTable ────────────────────────────────────────────────────────────
//
// Owns the SQL of the four tables of a project (schema step 22). A save writes the
// lines, the loans and the accounts of the project again, in the order of the
// page: call it in a transaction (Database::saveProject()).
//
//   projects         (id, name, style, purchase_date)
//   project_lines    (id, project_id, position, section, step, name, formula, unit, holding)
//   project_loans    (id, project_id, position, step, name, unknown, amount, rate,
//                     insurance, months, payment, fees, max_payment, latest_end)
//   project_accounts (id, project_id, position, account_id, keep_cents, percent, monthly_cents)
//
// The enums are texts ("cost", "two_steps"), the dates ISO-8601. The amounts of a
// loan are formulas, so texts.
class ProjectsTable
{
public:
    explicit ProjectsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 22, not the base schema.
    bool createTables();

    // Adds the project (id -1) or replaces it. The id, or -1.
    int save(const Data::Project& project);
    bool remove(int projectId);
    // Cascade helper for Database::removeAccount(): no project uses it any more.
    bool removeForAccount(int accountId);

    // Oldest first. The ids of the lines and of the loans are 1, 2, 3…
    [[nodiscard]] QVector<Data::Project> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    [[nodiscard]] bool saveParts(const Data::Project& project, int projectId);
    [[nodiscard]] bool removeParts(int projectId);
    // Runs a prepared query with these values, and logs its error.
    [[nodiscard]] bool run(QSqlQuery& query, const QString& sql, const QVariantList& values) const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H
