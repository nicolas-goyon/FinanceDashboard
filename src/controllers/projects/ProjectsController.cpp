#include "ProjectsController.h"

#include "ProjectCase.h"
#include "ProjectTemplates.h"
#include "ProjectText.h"
#include "calc/ProjectScript.h"
#include "db/Database.h"

#include <QVariantMap>
#include <QVector>
#include <Qt>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kPercent = 100.0;

const Data::Project* findProject(const QVector<Data::Project>& projects, int id)
{
    const auto found = std::find_if(projects.cbegin(), projects.cend(), [id](const Data::Project& project) { return project.id == id; });
    return found == projects.cend() ? nullptr : &*found;
}

} // namespace

ProjectsController::ProjectsController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QVariantList ProjectsController::templates() const
{
    QVariantList rows;
    for (const ProjectTemplates::Kind kind : ProjectTemplates::kKinds) {
        rows.append(QVariantMap{
            {"kind", static_cast<int>(kind)},
            {"title", ProjectTemplates::title(kind)},
            {"question", ProjectTemplates::question(kind)},
            {"contents", ProjectTemplates::contents(kind)},
        });
    }
    return rows;
}

void ProjectsController::reload()
{
    m_cards.clear();
    const QVector<Data::Project> projects = Database::instance().loadProjects();
    if (!projects.isEmpty()) {
        const ProjectContext context = ProjectContext::load();
        for (const Data::Project& project : projects) {
            const ProjectCase entry(ProjectCase::inSituation(project, 0), context);
            const ProjectSheet& sheet = entry.sheet();
            const bool ok = entry.problems().isEmpty();
            double total = 0;
            double needed = 0;
            for (int step = 1; step <= project.events.size(); ++step) {
                if (!project.events.at(step - 1).sale && !sheet.isSkipped(step)) {
                    total += sheet.total(Data::ProjectSection::Cost, step).number;
                    needed = step == entry.firstPurchase() ? total : needed;
                }
            }
            double borrowed = 0;
            for (const Data::ProjectLoan& loan : project.loans) {
                borrowed += sheet.isSkipped(loan.step) ? 0 : sheet.loan(loan.id).loan.amount;
            }
            const double have = entry.savingsAt(entry.months());
            const double share = needed > 0 ? std::clamp(have / needed, 0.0, 1.0) : 0.0;
            // Nothing to buy: what there is at the end.
            const ProjectSheet::Outlook outlook = entry.firstPurchase() == 0 && ok ? sheet.outlook() : ProjectSheet::Outlook{};
            if (!outlook.months.isEmpty()) {
                const int end = outlook.start + static_cast<int>(outlook.months.size()) - 1;
                m_cards.append(QVariantMap{
                    {"id", project.id},
                    {"name", project.name},
                    {"summary", ProjectText::summary(project)},
                    {"total", ProjectText::money(outlook.months.last().net())},
                    {"loan", tr("Net worth in %1, with no purchase").arg(ProjectText::month(context.today.addMonths(end)))},
                    {"progress", 0.0},
                    {"savings", QString()},
                });
                continue;
            }
            m_cards.append(QVariantMap{
                {"id", project.id},
                {"name", project.name},
                {"summary", ProjectText::summary(project)},
                {"total", ok ? ProjectText::money(total) : tr("To correct")},
                {"loan", !ok ? QString()
                    : borrowed > 0 ? tr("%1 to borrow, up to %2 a month").arg(ProjectText::money(borrowed), ProjectText::money(entry.highestPayment()))
                                   : tr("No loan")},
                {"progress", share},
                {"savings", tr("%1 saved in %2, or %3 % of the first purchase")
                                .arg(ProjectText::money(have), ProjectText::month(context.today.addMonths(entry.months())))
                                .arg(std::lround(share * kPercent))},
            });
        }
    }
    emit changed();
}

int ProjectsController::save(const Data::Project& project)
{
    Database& db = Database::instance();
    const int id = db.saveProject(project);
    m_error = id < 0 ? db.lastError() : QString();
    reload();
    return id;
}

int ProjectsController::create(int kind)
{
    const auto known = std::find_if(ProjectTemplates::kKinds.cbegin(), ProjectTemplates::kKinds.cend(),
                                    [kind](ProjectTemplates::Kind entry) { return static_cast<int>(entry) == kind; });
    return known == ProjectTemplates::kKinds.cend() ? -1 : save(ProjectTemplates::make(*known, QDate::currentDate()));
}

int ProjectsController::createFrom(const QString& script)
{
    Data::Project project = ProjectScript::make(script);
    ProjectScript::fixDates(project, QDate::currentDate());
    if (project.name.isEmpty() && !script.trimmed().isEmpty()) {
        ProjectScript::setProjectName(project, tr("New project"));
    }
    return save(project);
}

QString ProjectsController::templateScript(int kind) const
{
    return ProjectTemplates::script(static_cast<ProjectTemplates::Kind>(kind));
}

int ProjectsController::duplicate(int id)
{
    Database& db = Database::instance();
    const QVector<Data::Project> projects = db.loadProjects();
    const Data::Project* source = findProject(projects, id);
    if (source == nullptr) {
        return -1;
    }
    const auto isTaken = [&projects](const QString& name) {
        return std::any_of(projects.cbegin(), projects.cend(),
                           [&name](const Data::Project& project) { return project.name.compare(name, Qt::CaseInsensitive) == 0; });
    };
    Data::Project copy = *source;
    copy.id = -1;
    QString name = tr("%1 (copy)").arg(source->name);
    for (int number = 2; isTaken(name); ++number) {
        name = tr("%1 (copy %2)").arg(source->name).arg(number);
    }
    ProjectScript::setProjectName(copy, name);
    return save(copy);
}

bool ProjectsController::rename(int id, const QString& name)
{
    Database& db = Database::instance();
    const QVector<Data::Project> projects = db.loadProjects();
    const Data::Project* source = findProject(projects, id);
    if (source == nullptr) {
        return false;
    }
    Data::Project renamed = *source;
    return ProjectScript::setProjectName(renamed, name) && save(renamed) >= 0;
}

bool ProjectsController::remove(int id)
{
    Database& db = Database::instance();
    const bool ok = db.removeProject(id);
    m_error = ok ? QString() : db.lastError();
    reload();
    return ok;
}
