#ifndef FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H
#define FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H

#include "models/Project.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

class QSqlQuery;

// ── ProjectsTable ────────────────────────────────────────────────────────────
//
// Owns the SQL of the projects (schema step 24). The script has the whole project
// (calc/ProjectScript.h), so a change of the script language needs no new column. A
// save writes the accounts again, in the order of the page: call it in a
// transaction (Database::saveProject()).
//
//   projects         (id, script, income_cents)
//   project_accounts (id, project_id, position, account_id, keep_cents, percent, monthly_cents)
class ProjectsTable
{
public:
    explicit ProjectsTable(QString connectionName);

    // CREATE TABLE IF NOT EXISTS: schema step 22, not the base schema.
    bool createTables();
    // Schema step 24: the projects of the steps 22 and 23 become scripts. Nothing to
    // do for a database that has the scripts.
    bool moveToScripts();

    // Adds the project (id -1) or replaces it. The id, or -1.
    int save(const Data::Project& project);
    bool remove(int projectId);
    // Cascade helper for Database::removeAccount(): no project uses it any more.
    bool removeForAccount(int accountId);

    // Oldest first, with their scripts read.
    [[nodiscard]] QVector<Data::Project> all() const;

private:
    [[nodiscard]] QSqlDatabase db() const;
    [[nodiscard]] bool hasColumn(const QString& table, const QString& column) const;
    [[nodiscard]] bool saveAccounts(const Data::Project& project, int projectId);
    [[nodiscard]] bool removeAccounts(int projectId);
    // Runs a prepared query with these values, and logs its error.
    [[nodiscard]] bool run(QSqlQuery& query, const QString& sql, const QVariantList& values) const;
    QString m_connectionName;
};

#endif // FINANCEDASHBOARD_DB_TABLES_PROJECTSTABLE_H
