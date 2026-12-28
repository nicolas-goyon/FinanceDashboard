#include "CategoryRulesController.h"

#include "db/Database.h"
#include "models/Category.h"
#include "models/CategoryRule.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)

#include <algorithm>

namespace {
constexpr int kStatusClearDelayMs = 3000; // how long a status message stays visible

// The category, and the subcategory when there is one, are in the lists.
bool exists(const QVector<Data::Category>& categories, const Data::CategoryRule& rule)
{
    return std::any_of(categories.cbegin(), categories.cend(), [&rule](const Data::Category& category) {
        return category.name == rule.category
            && (rule.subcategory.isEmpty()
                || std::any_of(category.subcategories.cbegin(), category.subcategories.cend(),
                               [&rule](const Data::Subcategory& sub) { return sub.name == rule.subcategory; }));
    });
}
} // namespace

CategoryRulesController::CategoryRulesController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{
    reload();
}

void CategoryRulesController::reload()
{
    QVector<Data::CategoryRule> rules = Database::instance().loadCategoryRules();
    std::sort(rules.begin(), rules.end(), [](const Data::CategoryRule& a, const Data::CategoryRule& b) {
        return a.pattern.localeAwareCompare(b.pattern) < 0;
    });
    const QVector<Data::Category> categories = Database::instance().loadCategories();
    m_rules.clear();
    for (const Data::CategoryRule& rule : rules) {
        m_rules.append(QVariantMap{
            { "id",          rule.id },
            { "pattern",     rule.pattern },
            { "category",    rule.category },
            { "subcategory", rule.subcategory },
            { "missing",     !exists(categories, rule) },
        });
    }
    emit rulesChanged();
}

QString CategoryRulesController::patternOf(int ruleId) const
{
    for (const QVariant& entry : m_rules) {
        const QVariantMap rule = entry.toMap();
        if (rule.value(QStringLiteral("id")).toInt() == ruleId) {
            return rule.value(QStringLiteral("pattern")).toString();
        }
    }
    return {};
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
// positionally from CategoryRulesPage.qml.
bool CategoryRulesController::changeTarget(int ruleId, const QString& category, const QString& subcategory)
{
    const QString pattern = patternOf(ruleId);
    if (pattern.isEmpty() || category.isEmpty()) {
        return false;
    }
    // The pattern has its rule already: this changes the rule.
    if (Database::instance().addCategoryRule(pattern, category, subcategory) < 0) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not save the rule. See the application log."));
        return false;
    }
    reload();
    m_status.show(StatusMessage::Level::Success, tr("✓  Rule changed"));
    return true;
}

bool CategoryRulesController::removeRule(int ruleId)
{
    if (!Database::instance().removeCategoryRule(ruleId)) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not remove the rule. See the application log."));
        return false;
    }
    reload();
    m_status.show(StatusMessage::Level::Success, tr("✓  Rule removed"));
    return true;
}
