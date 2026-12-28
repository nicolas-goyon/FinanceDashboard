#ifndef FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_CATEGORYRULESCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_CATEGORYRULESCONTROLLER_H

#include "utils/StatusMessage.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqml.h>

// ── CategoryRulesController ──────────────────────────────────────────────────
//
// Backs qml/pages/CategoryRulesPage.qml (#249): the rules "always put this
// merchant in this category" (Data::CategoryRule). The user makes a rule in the
// import review (SnapshotImportController::rememberRowAsRule()); here the user
// sees them, changes their category or removes them. A change counts for the
// next imports, and does not touch the saved transactions.
//
// The pattern is not editable: it is a merchant key of LabelNormalizer, and a
// text typed by hand would often match nothing.
//
// Data shape:
//   rules: [{ id, pattern, category, subcategory, missing }], by pattern.
//     missing: the category or the subcategory is not in the lists any more.
class CategoryRulesController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList rules READ rules NOTIFY rulesChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    // "success", "warning" or "danger": the StatusBadge variant of statusText (#54).
    Q_PROPERTY(QString statusLevel READ statusLevel NOTIFY statusChanged)

public:
    explicit CategoryRulesController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList rules() const { return m_rules; }
    [[nodiscard]] QString statusText() const { return m_status.text(); }
    [[nodiscard]] QString statusLevel() const { return m_status.variant(); }

    // Reads the database again.
    Q_INVOKABLE void reload();
    // Another category for the rule. `subcategory` can be empty.
    Q_INVOKABLE bool changeTarget(int ruleId, const QString& category, const QString& subcategory);
    Q_INVOKABLE bool removeRule(int ruleId);

signals:
    void rulesChanged();
    void statusChanged();

private:
    // The pattern of a rule of the list, or empty.
    [[nodiscard]] QString patternOf(int ruleId) const;

    QVariantList m_rules;
    StatusMessage m_status;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_CATEGORYRULESCONTROLLER_H
