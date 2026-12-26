#ifndef FINANCEDASHBOARD_MODELS_CATEGORYUPGRADE_H
#define FINANCEDASHBOARD_MODELS_CATEGORYUPGRADE_H

#include "models/Category.h"
#include "models/DefaultCategories.h"

#include <QString>
#include <QVector>

// ── Category upgrade ─────────────────────────────────────────────────────────
//
// From the default categories of before v0.3.3 (15 categories, 65
// subcategories) to the shorter list of models/DefaultCategories.h. The user
// starts it from the Categories page (Database::upgradeCategories()): the app
// never changes the categories of a database alone.
//
// The old names are known in English and in the language of the app. A name
// that is not an old default is a name of the user, and does not change. Its
// subcategories follow their category when that one has a new name
// (Groceries › Organic shop becomes Shopping › Organic shop). The upgrade
// writes every default name in the language of the app.
namespace Data {

struct CategoryPair {
    QString category;
    QString subcategory; // empty: the category alone

    friend bool operator==(const CategoryPair& a, const CategoryPair& b)
    {
        return a.category == b.category && a.subcategory == b.subcategory;
    }
};

// True when `pair` is one of the old defaults that the new list does not have.
[[nodiscard]] bool isOldDefault(const CategoryPair& pair);

// The pair that replaces `pair`: `pair` itself when nothing changes.
[[nodiscard]] CategoryPair upgradedCategory(const CategoryPair& pair);

// The list after the upgrade of `current`: the default categories, then the
// categories of the user. A category or a subcategory that stays keeps its
// colour and its link to the internal transfers.
[[nodiscard]] QVector<DefaultCategory> upgradedCategories(const QVector<Category>& current);

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_CATEGORYUPGRADE_H
