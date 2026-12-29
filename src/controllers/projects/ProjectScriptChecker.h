#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCHECKER_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCHECKER_H

#include "ProjectCase.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqml.h>

#include <optional>

// ── ProjectScriptChecker ─────────────────────────────────────────────────────
//
// Backs qml/components/ProjectScriptEditor.qml: what the app understands in a script
// that the user writes, and its errors. It saves nothing.
class ProjectScriptChecker : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The text of the editor. The rest follows a moment after the last key.
    Q_PROPERTY(QString script READ script WRITE setScript NOTIFY scriptChanged)
    // The project of the script, for its accounts and its income, or -1.
    Q_PROPERTY(int projectId READ projectId WRITE setProjectId NOTIFY projectIdChanged)
    // [{ line (from 1), text }]
    Q_PROPERTY(QVariantList problems READ problems NOTIFY checked)
    // The purchases and the sales, in the order of their dates:
    // [{ line, title, month, value, detail }]
    Q_PROPERTY(QVariantList events READ events NOTIFY checked)
    // "2 purchases, 1 sale"
    Q_PROPERTY(QString summary READ summary NOTIFY checked)
    // The explanation of the language.
    Q_PROPERTY(QString guide READ guide CONSTANT)
    // What a script can use, and the names of this one (ProjectLibrary.h).
    Q_PROPERTY(QVariantList library READ library CONSTANT)
    Q_PROPERTY(QVariantList names READ names NOTIFY checked)

public:
    explicit ProjectScriptChecker(QObject* parent = nullptr);

    [[nodiscard]] QString script() const { return m_script; }
    void setScript(const QString& script);
    [[nodiscard]] int projectId() const { return m_projectId; }
    void setProjectId(int id);
    [[nodiscard]] QVariantList problems() const { return m_problems; }
    [[nodiscard]] QVariantList events() const { return m_events; }
    [[nodiscard]] QString summary() const { return m_summary; }
    [[nodiscard]] QString guide() const;
    [[nodiscard]] QVariantList library() const;
    [[nodiscard]] QVariantList names() const { return m_names; }

    // Now, not after the delay.
    Q_INVOKABLE void check();
    // The text of a file that the user chose, or an empty text.
    [[nodiscard]] Q_INVOKABLE QString readFile(const QUrl& file) const;

signals:
    void scriptChanged();
    void projectIdChanged();
    void checked();

private:
    QString m_script;
    int m_projectId = -1;
    std::optional<ProjectContext> m_context;
    QVariantList m_problems;
    QVariantList m_events;
    QVariantList m_names;
    QString m_summary;
    QTimer m_timer;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCHECKER_H
