#include "ProjectsTable.h"
#include "SqlPrepare.h"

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

namespace {

using Data::LoanUnknown;
using Data::ProjectSection;
using Data::ProjectStyle;
using Data::ProjectUnit;

template<typename Key>
struct Text {
    Key key;
    const char* text;
};
constexpr std::array<Text<ProjectStyle>, 4> kStyles = {{
    {ProjectStyle::Generic, "generic"}, {ProjectStyle::Small, "small"},
    {ProjectStyle::Large, "large"}, {ProjectStyle::TwoSteps, "two_steps"},
}};
constexpr std::array<Text<ProjectSection>, 6> kSections = {{
    {ProjectSection::Assumption, "assumption"}, {ProjectSection::Cost, "cost"},
    {ProjectSection::Funding, "funding"}, {ProjectSection::Result, "result"},
    {ProjectSection::Buy, "buy"}, {ProjectSection::Rent, "rent"},
}};
constexpr std::array<Text<ProjectUnit>, 4> kUnits = {{
    {ProjectUnit::Money, "money"}, {ProjectUnit::Percent, "percent"},
    {ProjectUnit::Months, "months"}, {ProjectUnit::Number, "number"},
}};
constexpr std::array<Text<LoanUnknown>, 4> kUnknowns = {{
    {LoanUnknown::Payment, "payment"}, {LoanUnknown::Duration, "duration"},
    {LoanUnknown::Rate, "rate"}, {LoanUnknown::Amount, "amount"},
}};

template<typename Table, typename Key>
QString toDb(const Table& table, Key key)
{
    return QLatin1String(std::find_if(table.cbegin(), table.cend(), [key](const auto& entry) { return entry.key == key; })->text);
}

// An unknown text gives the first value of the table.
template<typename Table>
auto fromDb(const Table& table, const QString& text)
{
    const auto found = std::find_if(table.cbegin(), table.cend(), [&text](const auto& entry) { return text == QLatin1String(entry.text); });
    return found == table.cend() ? table.front().key : found->key;
}

QString dateToDb(const QDate& date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

// SQLite keeps a null QString as NULL, and the columns are NOT NULL.
QString textToDb(const QString& text)
{
    return text.isNull() ? QStringLiteral("") : text;
}

} // namespace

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
    const std::array<QString, 4> statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS projects ("
            "  id            INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  name          TEXT NOT NULL,"
            "  style         TEXT NOT NULL,"
            "  purchase_date TEXT NOT NULL,"
            "  income_cents  INTEGER"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS project_lines ("
            "  id         INTEGER PRIMARY KEY,"
            "  project_id INTEGER NOT NULL,"
            "  position   INTEGER NOT NULL,"
            "  section    TEXT    NOT NULL,"
            "  step       INTEGER NOT NULL DEFAULT 1,"
            "  name       TEXT    NOT NULL,"
            "  formula    TEXT    NOT NULL,"
            "  unit       TEXT    NOT NULL,"
            "  holding    INTEGER NOT NULL DEFAULT 0"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS project_loans ("
            "  id          INTEGER PRIMARY KEY,"
            "  project_id  INTEGER NOT NULL,"
            "  position    INTEGER NOT NULL,"
            "  step        INTEGER NOT NULL DEFAULT 1,"
            "  name        TEXT    NOT NULL,"
            "  unknown     TEXT    NOT NULL,"
            "  amount      TEXT    NOT NULL,"
            "  rate        TEXT    NOT NULL,"
            "  insurance   TEXT    NOT NULL,"
            "  months      TEXT    NOT NULL,"
            "  payment     TEXT    NOT NULL,"
            "  fees        TEXT    NOT NULL,"
            "  max_payment TEXT    NOT NULL,"
            "  latest_end  TEXT    NOT NULL"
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

int ProjectsTable::save(const Data::Project& project)
{
    QSqlQuery query(db());
    const QVariantList values = {project.name, toDb(kStyles, project.style), dateToDb(project.date),
                                 project.incomeCents ? QVariant(*project.incomeCents) : QVariant()};
    int id = project.id;
    if (id < 0) {
        if (!run(query, QStringLiteral("INSERT INTO projects (name, style, purchase_date, income_cents) VALUES (?, ?, ?, ?);"), values)) {
            return -1;
        }
        id = query.lastInsertId().toInt();
    } else if (!run(query, QStringLiteral("UPDATE projects SET name = ?, style = ?, purchase_date = ?, income_cents = ? WHERE id = ?;"),
                    values + QVariantList{id})
               || query.numRowsAffected() != 1) {
        return -1;
    }
    return removeParts(id) && saveParts(project, id) ? id : -1;
}

bool ProjectsTable::saveParts(const Data::Project& project, int projectId)
{
    QSqlQuery query(db());
    int position = 0;
    for (const Data::ProjectLine& line : project.lines) {
        if (!run(query, QStringLiteral("INSERT INTO project_lines (project_id, position, section, step, name, formula, unit, holding) "
                                       "VALUES (?, ?, ?, ?, ?, ?, ?, ?);"),
                 {projectId, position++, toDb(kSections, line.section), line.step, line.name, textToDb(line.formula),
                  toDb(kUnits, line.unit), line.holding ? 1 : 0})) {
            return false;
        }
    }
    position = 0;
    for (const Data::ProjectLoan& loan : project.loans) {
        if (!run(query, QStringLiteral("INSERT INTO project_loans (project_id, position, step, name, unknown, amount, rate, "
                                       "insurance, months, payment, fees, max_payment, latest_end) "
                                       "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);"),
                 {projectId, position++, loan.step, loan.name, toDb(kUnknowns, loan.unknown), textToDb(loan.amount),
                  textToDb(loan.rate), textToDb(loan.insurance), textToDb(loan.months), textToDb(loan.payment),
                  textToDb(loan.fees), textToDb(loan.maxPayment), textToDb(dateToDb(loan.latestEnd))})) {
            return false;
        }
    }
    position = 0;
    for (const Data::ProjectAccount& account : project.accounts) {
        if (!run(query, QStringLiteral("INSERT INTO project_accounts (project_id, position, account_id, keep_cents, percent, "
                                       "monthly_cents) VALUES (?, ?, ?, ?, ?, ?);"),
                 {projectId, position++, account.accountId, account.keepCents, account.percent, account.monthlyCents})) {
            return false;
        }
    }
    return true;
}

bool ProjectsTable::removeParts(int projectId)
{
    QSqlQuery query(db());
    return run(query, QStringLiteral("DELETE FROM project_lines WHERE project_id = ?;"), {projectId})
        && run(query, QStringLiteral("DELETE FROM project_loans WHERE project_id = ?;"), {projectId})
        && run(query, QStringLiteral("DELETE FROM project_accounts WHERE project_id = ?;"), {projectId});
}

bool ProjectsTable::remove(int projectId)
{
    QSqlQuery query(db());
    return removeParts(projectId) && run(query, QStringLiteral("DELETE FROM projects WHERE id = ?;"), {projectId});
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
    if (!run(query, QStringLiteral("SELECT id, name, style, purchase_date, income_cents FROM projects ORDER BY id;"), {})) {
        return result;
    }
    while (query.next()) {
        Data::Project project;
        project.id = query.value(0).toInt();
        project.name = query.value(1).toString();
        project.style = fromDb(kStyles, query.value(2).toString());
        project.date = QDate::fromString(query.value(3).toString(), Qt::ISODate);
        if (!query.isNull(4)) { // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
            project.incomeCents = query.value(4).toLongLong(); // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
        }
        indexOf.insert(project.id, result.size());
        result.append(project);
    }
    // The ids of the lines, then of the loans.
    const auto nextId = [](const Data::Project& project) {
        return static_cast<int>(project.lines.size() + project.loans.size()) + 1;
    };
    // The numbers are the columns of each SELECT.
    // NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
    if (run(query, QStringLiteral("SELECT project_id, section, step, name, formula, unit, holding FROM project_lines "
                                  "ORDER BY project_id, position;"), {})) {
        while (query.next()) {
            const auto found = indexOf.constFind(query.value(0).toInt());
            if (found == indexOf.cend()) {
                continue;
            }
            Data::Project& project = result[*found];
            Data::ProjectLine line;
            line.id = nextId(project);
            line.section = fromDb(kSections, query.value(1).toString());
            line.step = query.value(2).toInt();
            line.name = query.value(3).toString();
            line.formula = query.value(4).toString();
            line.unit = fromDb(kUnits, query.value(5).toString());
            line.holding = query.value(6).toInt() != 0;
            project.lines.append(line);
        }
    }
    if (run(query, QStringLiteral("SELECT project_id, step, name, unknown, amount, rate, insurance, months, payment, fees, "
                                  "max_payment, latest_end FROM project_loans ORDER BY project_id, position;"), {})) {
        while (query.next()) {
            const auto found = indexOf.constFind(query.value(0).toInt());
            if (found == indexOf.cend()) {
                continue;
            }
            Data::Project& project = result[*found];
            Data::ProjectLoan loan;
            loan.id = nextId(project);
            loan.step = query.value(1).toInt();
            loan.name = query.value(2).toString();
            loan.unknown = fromDb(kUnknowns, query.value(3).toString());
            loan.amount = query.value(4).toString();
            loan.rate = query.value(5).toString();
            loan.insurance = query.value(6).toString();
            loan.months = query.value(7).toString();
            loan.payment = query.value(8).toString();
            loan.fees = query.value(9).toString();
            loan.maxPayment = query.value(10).toString();
            loan.latestEnd = QDate::fromString(query.value(11).toString(), Qt::ISODate);
            project.loans.append(loan);
        }
    }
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
