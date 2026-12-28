#include "ProjectsController.h"

#include "ProjectCase.h"
#include "ProjectTemplates.h"
#include "ProjectText.h"
#include "db/Database.h"

#include <QVariantMap>
#include <QVector>
#include <Qt>

#include <algorithm>
#include <array>
#include <cmath>

using Data::ProjectStyle;

namespace {
// In the order of the page.
constexpr std::array<ProjectStyle, 4> kStyles = {ProjectStyle::Small, ProjectStyle::Large, ProjectStyle::TwoSteps,
                                                 ProjectStyle::Generic};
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

QVariantList ProjectsController::styles() const
{
    QVariantList rows;
    for (const ProjectStyle style : kStyles) {
        rows.append(QVariantMap{
            {"style", static_cast<int>(style)},
            {"title", ProjectTemplates::title(style)},
            {"question", ProjectTemplates::question(style)},
            {"contents", ProjectTemplates::contents(style)},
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
            ProjectCase entry(project, context);
            const ProjectSheet& sheet = entry.sheet();
            const ProjectSheet::Value total = sheet.total(Data::ProjectSection::Cost);
            QString loanText = tr("No loan");
            if (!project.loans.isEmpty()) {
                const ProjectSheet::LoanValue loan = sheet.loan(project.loans.first().id);
                loanText = loan.ok() ? tr("%1 a month for %2").arg(ProjectText::money(loan.loan.payment), ProjectText::duration(loan.loan.months))
                                     : tr("Loan to correct");
            }
            const double have = entry.savingsAt(entry.months());
            const double share = total.ok() && total.number > 0 ? std::clamp(have / total.number, 0.0, 1.0) : 0.0;
            m_cards.append(QVariantMap{
                {"id", project.id},
                {"name", project.name},
                {"style", ProjectTemplates::title(project.style)},
                {"total", total.ok() ? ProjectText::money(total.number) : tr("To correct")},
                {"loan", loanText},
                {"progress", share},
                {"savings", tr("%1 saved in %2, or %3 % of the cost")
                                .arg(ProjectText::money(have), ProjectText::month(project.date))
                                .arg(std::lround(share * kPercent))},
            });
        }
    }
    emit changed();
}

int ProjectsController::create(int style)
{
    const auto known = std::find_if(kStyles.cbegin(), kStyles.cend(), [style](ProjectStyle entry) { return static_cast<int>(entry) == style; });
    if (known == kStyles.cend()) {
        return -1;
    }
    Database& db = Database::instance();
    const int id = db.saveProject(ProjectTemplates::make(*known, QDate::currentDate()));
    m_error = id < 0 ? db.lastError() : QString();
    reload();
    return id;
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
    copy.name = tr("%1 (copy)").arg(source->name);
    for (int number = 2; isTaken(copy.name); ++number) {
        copy.name = tr("%1 (copy %2)").arg(source->name).arg(number);
    }
    const int copyId = db.saveProject(copy);
    m_error = copyId < 0 ? db.lastError() : QString();
    reload();
    return copyId;
}

bool ProjectsController::rename(int id, const QString& name)
{
    Database& db = Database::instance();
    const QVector<Data::Project> projects = db.loadProjects();
    const Data::Project* source = findProject(projects, id);
    const QString clean = name.simplified();
    if (source == nullptr || clean.isEmpty()) {
        return false;
    }
    Data::Project renamed = *source;
    renamed.name = clean;
    const bool ok = db.saveProject(renamed) >= 0;
    m_error = ok ? QString() : db.lastError();
    reload();
    return ok;
}

bool ProjectsController::remove(int id)
{
    Database& db = Database::instance();
    const bool ok = db.removeProject(id);
    m_error = ok ? QString() : db.lastError();
    reload();
    return ok;
}
