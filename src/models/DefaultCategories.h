#ifndef FINANCEDASHBOARD_MODELS_DEFAULTCATEGORIES_H
#define FINANCEDASHBOARD_MODELS_DEFAULTCATEGORIES_H

#include <QString>
#include <QVector>

// ── Default categories ───────────────────────────────────────────────────────
//
// The categories that a new database gets (CategoryController::seedDefaults()),
// that "Reset categories to the defaults" writes back (Database management),
// and that the mock data uses. One list for all three.
//
// The names are translated with the language of the app at the time they are
// written (context "DefaultCategories"): a database made in French gets French
// names. After that they are data: changing the language does not rename them.
//
// A subcategory gets a shade of the colour of its category (the same hue,
// another lightness), so that a category and its subcategories read as one
// family in the charts.
namespace Data {

struct DefaultSubcategory {
    QString name;
    QString color;
    // An operation of this subcategory is an internal transfer
    // (Data::Subcategory::internalTransfer).
    bool internalTransfer = false;
};

struct DefaultCategory {
    QString name;
    QString color;
    QVector<DefaultSubcategory> subcategories;
};

[[nodiscard]] QVector<DefaultCategory> defaultCategories();

// The name in the language of the app of a default category (or of a
// subcategory of it) that is written in English or in that language. Any other
// name comes back as it is.
[[nodiscard]] QString localizedCategory(const QString& category);
[[nodiscard]] QString localizedSubcategory(const QString& category, const QString& subcategory);

// Shade `index` of `color` ("#rrggbb"): 0 is the colour itself, then darker,
// lighter, darker again… (one step of HSL lightness each time).
[[nodiscard]] QString categoryShade(const QString& color, int index);

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_DEFAULTCATEGORIES_H
