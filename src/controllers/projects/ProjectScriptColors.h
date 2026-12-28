#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCOLORS_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCOLORS_H

#include <QColor>
#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QVariantList>
#include <QtQml/qqml.h>

// ── ProjectScriptColors ──────────────────────────────────────────────────────
//
// The colours of a project script in a TextArea (QSyntaxHighlighter): the keywords,
// the names in quotes and in brackets, and the comments. A line with an error is
// underlined. The colours come from Theme.
class ProjectScriptColors : public QSyntaxHighlighter
{
    Q_OBJECT
    QML_ELEMENT

    // TextArea.textDocument
    Q_PROPERTY(QQuickTextDocument* target READ target WRITE setTarget NOTIFY targetChanged)
    Q_PROPERTY(QColor keyword MEMBER m_keyword NOTIFY colorsChanged)
    Q_PROPERTY(QColor name MEMBER m_name NOTIFY colorsChanged)
    Q_PROPERTY(QColor comment MEMBER m_comment NOTIFY colorsChanged)
    Q_PROPERTY(QColor error MEMBER m_error NOTIFY colorsChanged)
    // ProjectScriptChecker.problems
    Q_PROPERTY(QVariantList problems MEMBER m_problems NOTIFY colorsChanged)

public:
    explicit ProjectScriptColors(QObject* parent = nullptr);

    [[nodiscard]] QQuickTextDocument* target() const { return m_target; }
    void setTarget(QQuickTextDocument* target);

signals:
    void targetChanged();
    void colorsChanged();

protected:
    void highlightBlock(const QString& text) override;

private:
    QQuickTextDocument* m_target = nullptr;
    QColor m_keyword;
    QColor m_name;
    QColor m_comment;
    QColor m_error;
    QVariantList m_problems;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTSCRIPTCOLORS_H
