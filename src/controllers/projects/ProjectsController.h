#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCONTROLLER_H

#include "models/Project.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqml.h>

// ── ProjectsController ────────────────────────────────────────────────────────
//
// Backs qml/pages/ProjectsPage.qml: the list of the projects, and a new one, from
// a template or from a script. ProjectController backs one project.
class ProjectsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // [{ id, name, summary, total, loan, progress (0 to 1), savings }]
    Q_PROPERTY(QVariantList cards READ cards NOTIFY changed)
    // [{ kind, title, question, contents: [text] }]
    Q_PROPERTY(QVariantList templates READ templates NOTIFY changed)
    // Why the last change was refused, or empty.
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit ProjectsController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList cards() const { return m_cards; }
    [[nodiscard]] QVariantList templates() const;
    [[nodiscard]] QString error() const { return m_error; }

    Q_INVOKABLE void reload();
    // Saves a new project from a template (`kind` of templates()). Its id, or -1.
    Q_INVOKABLE int create(int kind);
    // Saves a new project from a script. Its id, or -1.
    Q_INVOKABLE int createFrom(const QString& script);
    [[nodiscard]] Q_INVOKABLE QString templateScript(int kind) const;
    // Saves a copy of a project, with a name that is free. Its id, or -1.
    Q_INVOKABLE int duplicate(int id);
    // False, and no change, for an empty name.
    Q_INVOKABLE bool rename(int id, const QString& name);
    Q_INVOKABLE bool remove(int id);

signals:
    void changed();

private:
    [[nodiscard]] int save(const Data::Project& project);
    QVariantList m_cards;
    QString m_error;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCONTROLLER_H
