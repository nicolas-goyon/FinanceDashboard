#include "ProjectsTable.h"
#include "SqlPrepare.h"
#include "calc/ProjectScript.h"
#include "db/ProjectUpgrade.h"

#include <QDate>
#include <QDebug>
#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <QVector>
#include <Qt>
#include <QtLogging>

#include <algorithm>
#include <array>
#include <utility>

ProjectsTable::ProjectsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase ProjectsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool ProjectsTable::run(QSqlQuery& query, const QString& sql, const QVariantList& values) const
{
    if (!query.prepare(sql)) {
        Sql::logPrepareError(query, "[ProjectsTable]");
        return false;
    }
    for (const QVariant& value : values) {
        query.addBindValue(value);
    }
    if (!query.exec()) {
        qWarning() << "[ProjectsTable] error:" << query.lastError().text();
        return false;
    }
    return true;
}

bool ProjectsTable::createTables()
{
    const std::array<QString, 2> statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS projects ("
            "  id           INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  script       TEXT NOT NULL,"
            "  income_cents INTEGER"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS project_accounts ("
            "  id            INTEGER PRIMARY KEY,"
            "  project_id    INTEGER NOT NULL,"
            "  position      INTEGER NOT NULL,"
            "  account_id    INTEGER NOT NULL,"
            "  keep_cents    INTEGER NOT NULL DEFAULT 0,"
            "  percent       REAL    NOT NULL DEFAULT 0,"
            "  monthly_cents INTEGER NOT NULL DEFAULT 0,"
            "  UNIQUE (project_id, account_id)"
            ");"),
    };
    return std::all_of(statements.cbegin(), statements.cend(), [this](const QString& statement) {
        QSqlQuery query(db());
        return run(query, statement, {});
    });
}

bool ProjectsTable::hasColumn(const QString& table, const QString& column) const
{
    QSqlQuery query(db());
    if (!run(query, QStringLiteral("SELECT 1 FROM pragma_table_info(?) WHERE name = ?;"), {table, column})) {
        return false;
    }
    return query.next();
}

// The numbers are the columns of each SELECT.
// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
bool ProjectsTable::moveToScripts()
{
    if (hasColumn(QStringLiteral("projects"), QStringLiteral("script"))) {
        return true;
    }
    QSqlQuery query(db());
    QVector<std::pair<int, ProjectUpgrade::OldProject>> projects;
    if (!run(query, QStringLiteral("SELECT id, name, purchase_date FROM projects ORDER BY id;"), {})) {
        return false;
    }
    while (query.next()) {
        projects.append({query.value(0).toInt(), {query.value(1).toString(), QDate::fromString(query.value(2).toString(), Qt::ISODate), {}, {}}});
    }
    for (auto& [id, project] : projects) {
        if (!run(query, QStringLiteral("SELECT section, step, name, formula, unit, holding FROM project_lines "
                                       "WHERE project_id = ? ORDER BY position;"), {id})) {
            return false;
        }
        while (query.next()) {
            project.lines.append({query.value(0).toString(), query.value(1).toInt(), query.value(2).toString(),
                                  query.value(3).toString(), query.value(4).toString(), query.value(5).toInt() != 0});
        }
        if (!run(query, QStringLiteral("SELECT step, name, unknown, amount, rate, insurance, months, payment, fees, max_payment, "
                                       "latest_end FROM project_loans WHERE project_id = ? ORDER BY position;"), {id})) {
            return false;
        }
        while (query.next()) {
            project.loans.append({query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
                                  query.value(3).toString(), query.value(4).toString(), query.value(5).toString(),
                                  query.value(6).toString(), query.value(7).toString(), query.value(8).toString(),
                                  query.value(9).toString(), QDate::fromString(query.value(10).toString(), Qt::ISODate)});
        }
    }
    if (!run(query, QStringLiteral("ALTER TABLE projects ADD COLUMN script TEXT NOT NULL DEFAULT '';"), {})) {
        return false;
    }
    for (const auto& [id, project] : std::as_const(projects)) {
        if (!run(query, QStringLiteral("UPDATE projects SET script = ? WHERE id = ?;"), {ProjectUpgrade::scriptOf(project), id})) {
            return false;
        }
    }
    const std::array<const char*, 5> old = {
        "DROP TABLE project_lines;", "DROP TABLE project_loans;", "ALTER TABLE projects DROP COLUMN name;",
        "ALTER TABLE projects DROP COLUMN style;", "ALTER TABLE projects DROP COLUMN purchase_date;",
    };
    return std::all_of(old.cbegin(), old.cend(), [this](const char* statement) {
        QSqlQuery change(db());
        return run(change, QLatin1String(statement), {});
    });
}
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

int ProjectsTable::save(const Data::Project& project)
{
    QSqlQuery query(db());
    const QVariantList values = {project.script, project.incomeCents ? QVariant(*project.incomeCents) : QVariant()};
    int id = project.id;
    if (id < 0) {
        if (!run(query, QStringLiteral("INSERT INTO projects (script, income_cents) VALUES (?, ?);"), values)) {
            return -1;
        }
        id = query.lastInsertId().toInt();
    } else if (!run(query, QStringLiteral("UPDATE projects SET script = ?, income_cents = ? WHERE id = ?;"), values + QVariantList{id})
               || query.numRowsAffected() != 1) {
        return -1;
    }
    return removeAccounts(id) && saveAccounts(project, id) ? id : -1;
}

bool ProjectsTable::saveAccounts(const Data::Project& project, int projectId)
{
    QSqlQuery query(db());
    int position = 0;
    return std::all_of(project.accounts.cbegin(), project.accounts.cend(), [&](const Data::ProjectAccount& account) {
        return run(query, QStringLiteral("INSERT INTO project_accounts (project_id, position, account_id, keep_cents, percent, "
                                         "monthly_cents) VALUES (?, ?, ?, ?, ?, ?);"),
                   {projectId, position++, account.accountId, account.keepCents, account.percent, account.monthlyCents});
    });
}

bool ProjectsTable::removeAccounts(int projectId)
{
    QSqlQuery query(db());
    return run(query, QStringLiteral("DELETE FROM project_accounts WHERE project_id = ?;"), {projectId});
}

bool ProjectsTable::remove(int projectId)
{
    QSqlQuery query(db());
    return removeAccounts(projectId) && run(query, QStringLiteral("DELETE FROM projects WHERE id = ?;"), {projectId});
}

bool ProjectsTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    return run(query, QStringLiteral("DELETE FROM project_accounts WHERE account_id = ?;"), {accountId});
}

QVector<Data::Project> ProjectsTable::all() const
{
    QVector<Data::Project> result;
    QHash<int, qsizetype> indexOf;
    QSqlQuery query(db());
    if (!run(query, QStringLiteral("SELECT id, script, income_cents FROM projects ORDER BY id;"), {})) {
        return result;
    }
    while (query.next()) {
        Data::Project project = ProjectScript::make(query.value(1).toString());
        project.id = query.value(0).toInt();
        if (!query.isNull(2)) {
            project.incomeCents = query.value(2).toLongLong();
        }
        indexOf.insert(project.id, result.size());
        result.append(project);
    }
    // The numbers are the columns of the SELECT.
    // NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
    if (run(query, QStringLiteral("SELECT project_id, account_id, keep_cents, percent, monthly_cents FROM project_accounts "
                                  "ORDER BY project_id, position;"), {})) {
        while (query.next()) {
            const auto found = indexOf.constFind(query.value(0).toInt());
            if (found == indexOf.cend()) {
                continue;
            }
            Data::ProjectAccount account;
            account.accountId = query.value(1).toInt();
            account.keepCents = query.value(2).toLongLong();
            account.percent = query.value(3).toDouble();
            account.monthlyCents = query.value(4).toLongLong();
            result[*found].accounts.append(account);
        }
    }
    // NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
    return result;
}
