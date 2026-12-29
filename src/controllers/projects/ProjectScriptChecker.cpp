#include "ProjectScriptChecker.h"

#include "ProjectLibrary.h"
#include "ProjectText.h"
#include "calc/ProjectScript.h"
#include "db/Database.h"

#include <QDebug>
#include <QFile>
#include <QVariantMap>
#include <QVector>

namespace {
constexpr int kDelayMs = 250;
constexpr double kHalfCent = 0.005;
} // namespace

ProjectScriptChecker::ProjectScriptChecker(QObject* parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(kDelayMs);
    connect(&m_timer, &QTimer::timeout, this, &ProjectScriptChecker::check);
}

QString ProjectScriptChecker::guide() const { return ProjectScript::guide(); }

QVariantList ProjectScriptChecker::library() const { return ProjectLibrary::words(); }

void ProjectScriptChecker::setScript(const QString& script)
{
    if (m_script == script) {
        return;
    }
    m_script = script;
    m_timer.start();
    emit scriptChanged();
}

void ProjectScriptChecker::setProjectId(int id)
{
    m_context.reset(); // the accounts can be other ones
    m_projectId = id;
    m_timer.start();
    emit projectIdChanged();
}

void ProjectScriptChecker::check()
{
    m_timer.stop();
    if (!m_context) {
        m_context = ProjectContext::load();
    }
    Data::Project project = ProjectScript::make(m_script);
    for (const Data::Project& saved : Database::instance().loadProjects()) {
        if (saved.id == m_projectId) {
            project.accounts = saved.accounts;
            project.incomeCents = saved.incomeCents;
        }
    }
    // The purchases as in the first situation, like the other tabs.
    const ProjectCase entry(ProjectCase::inSituation(project, 0), *m_context);
    const ProjectSheet& sheet = entry.sheet();

    m_problems.clear();
    for (const Data::ProjectProblem& problem : entry.problems()) {
        m_problems.append(QVariantMap{{"line", problem.line}, {"text", problem.text}});
    }
    m_events.clear();
    for (const int step : sheet.order()) {
        const Data::ProjectEvent& event = project.events.at(step - 1);
        const ProjectSheet::Value value = event.sale ? sheet.saleMoney(step) : sheet.total(Data::ProjectSection::Cost, step);
        double borrowed = 0;
        for (const Data::ProjectLoan& loan : project.loans) {
            borrowed += loan.step == step ? sheet.loan(loan.id).loan.amount : 0;
        }
        const ProjectSheet::Value left = sheet.left(step);
        QString detail = left.ok() ? tr("%1 left after").arg(ProjectText::money(left.number)) : QString();
        if (borrowed >= kHalfCent) {
            detail = tr("%1 to borrow").arg(ProjectText::money(borrowed)) + (detail.isEmpty() ? QString() : QStringLiteral(", ") + detail);
        }
        const QDate month = QDate(m_context->today.year(), m_context->today.month(), 1).addMonths(static_cast<int>(sheet.month(step).number));
        m_events.append(QVariantMap{
            {"line", event.id},
            {"title", event.sale ? tr("Sale of \"%1\"").arg(event.name) : event.name},
            {"month", ProjectText::month(month)},
            {"value", value.ok() ? ProjectText::money(value.number) : tr("To correct")},
            {"detail", detail},
        });
    }
    m_names = ProjectLibrary::names(entry, *m_context);
    m_summary = ProjectText::summary(project);
    emit checked();
}

QString ProjectScriptChecker::readFile(const QUrl& file) const
{
    QFile source(file.toLocalFile());
    if (!source.open(QIODevice::ReadOnly)) {
        qWarning() << "[ProjectScriptChecker] cannot read the file:" << source.errorString();
        return {};
    }
    // A longer file is not a script. The database refuses it too.
    constexpr qint64 kBytesPerCharacter = 4;
    return QString::fromUtf8(source.read(Data::kMaxProjectScript * kBytesPerCharacter)).left(Data::kMaxProjectScript);
}
