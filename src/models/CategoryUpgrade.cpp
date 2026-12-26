#include "models/CategoryUpgrade.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>

namespace Data {

namespace {

struct Move {
    const char* category;
    const char* subcategory; // "": the category alone
    const char* newCategory;
    const char* newSubcategory;
};

// The old defaults that change. QT_TRANSLATE_NOOP also keeps the old names in
// the .ts files: a database made in French has the French names.
const std::array<Move, 50> kMoves = {{
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Salary"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Salary and bonuses") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Bonus"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Salary and bonuses") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Interest"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Interest and dividends") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Dividends"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Interest and dividends") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Gifts received"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Income"), QT_TRANSLATE_NOOP("DefaultCategories", "Other income") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Housing"), QT_TRANSLATE_NOOP("DefaultCategories", "Furniture"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Housing"), QT_TRANSLATE_NOOP("DefaultCategories", "Furniture and repairs") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Housing"), QT_TRANSLATE_NOOP("DefaultCategories", "Repairs"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Housing"), QT_TRANSLATE_NOOP("DefaultCategories", "Furniture and repairs") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Groceries"), "",
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Groceries"), QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Groceries"), QT_TRANSLATE_NOOP("DefaultCategories", "Market"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Groceries"), QT_TRANSLATE_NOOP("DefaultCategories", "Bakery"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Streaming"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Streaming and music") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Music"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Streaming and music") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Press"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Other subscription") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Sport and gym"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), QT_TRANSLATE_NOOP("DefaultCategories", "Sport") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Rideshare"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Train, plane and rideshare") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Train and plane"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Train, plane and rideshare") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Car insurance"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Vehicle costs") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Car maintenance"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Vehicle costs") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Parking and tolls"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), QT_TRANSLATE_NOOP("DefaultCategories", "Vehicle costs") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Doctor"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Care") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Pharmacy"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Care") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Dentist and optician"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Health"), QT_TRANSLATE_NOOP("DefaultCategories", "Care") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Restaurants"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Restaurants and bars") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Bars and cafes"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Restaurants and bars") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Cinema and shows"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Outings and hobbies") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Hobbies"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), QT_TRANSLATE_NOOP("DefaultCategories", "Outings and hobbies") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Clothes"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Clothes and beauty") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Personal care"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Clothes and beauty") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Electronics"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Home and electronics") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Home and garden"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), QT_TRANSLATE_NOOP("DefaultCategories", "Home and electronics") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), QT_TRANSLATE_NOOP("DefaultCategories", "School"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), QT_TRANSLATE_NOOP("DefaultCategories", "School and activities") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), QT_TRANSLATE_NOOP("DefaultCategories", "Courses"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), QT_TRANSLATE_NOOP("DefaultCategories", "School and activities") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), QT_TRANSLATE_NOOP("DefaultCategories", "Pocket money"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), "" },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), "",
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Stocks and ETFs"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Life insurance"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Retirement savings"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Real estate"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Crypto"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Investments") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transfers"), "",
      QT_TRANSLATE_NOOP("DefaultCategories", "Other"), "" },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transfers"), QT_TRANSLATE_NOOP("DefaultCategories", "To my savings"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), QT_TRANSLATE_NOOP("DefaultCategories", "Savings") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transfers"), QT_TRANSLATE_NOOP("DefaultCategories", "To another person"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Other"), QT_TRANSLATE_NOOP("DefaultCategories", "Transfer to a person") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transfers"), QT_TRANSLATE_NOOP("DefaultCategories", "Cash withdrawal"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Other"), QT_TRANSLATE_NOOP("DefaultCategories", "Cash withdrawal") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Income tax"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Taxes") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Property tax"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Taxes") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Bank fees"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Bank fees and fines") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Fines"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), QT_TRANSLATE_NOOP("DefaultCategories", "Bank fees and fines") },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Gifts and donations"), QT_TRANSLATE_NOOP("DefaultCategories", "Gifts"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Gifts and donations"), "" },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Gifts and donations"), QT_TRANSLATE_NOOP("DefaultCategories", "Donations"),
      QT_TRANSLATE_NOOP("DefaultCategories", "Gifts and donations"), "" },
}};

struct CategoryMove {
    const char* category;
    const char* newCategory;
};

// The old categories that go, and the category that their other
// subcategories (the ones of the user) follow.
constexpr std::array<CategoryMove, 3> kCategoryMoves = {{
    { "Groceries", "Shopping" },
    { "Investments", "Savings and investments" },
    { "Transfers", "Other" },
}};

QString tr(const char* text)
{
    return *text == '\0' ? QString() : QCoreApplication::translate("DefaultCategories", text);
}

// True when `name` is the default `source`, in English or in the language of
// the app.
bool isName(const QString& name, const char* source)
{
    return name == QLatin1String(source) || name == tr(source);
}

const Move* moveOf(const CategoryPair& pair)
{
    const auto move = std::find_if(kMoves.cbegin(), kMoves.cend(), [&pair](const Move& m) {
        return isName(pair.category, m.category) && isName(pair.subcategory, m.subcategory);
    });
    return move == kMoves.cend() ? nullptr : &*move;
}

const CategoryMove* categoryMoveOf(const QString& category)
{
    const auto move = std::find_if(kCategoryMoves.cbegin(), kCategoryMoves.cend(),
                                   [&category](const CategoryMove& m) { return isName(category, m.category); });
    return move == kCategoryMoves.cend() ? nullptr : &*move;
}

} // namespace

CategoryPair upgradedCategory(const CategoryPair& pair)
{
    if (const Move* const move = moveOf(pair)) {
        return {tr(move->newCategory), tr(move->newSubcategory)};
    }
    if (const CategoryMove* const move = categoryMoveOf(pair.category)) {
        return {tr(move->newCategory), pair.subcategory};
    }
    return {localizedCategory(pair.category), localizedSubcategory(pair.category, pair.subcategory)};
}

bool isOldDefault(const CategoryPair& pair)
{
    return moveOf(pair) != nullptr || categoryMoveOf(pair.category) != nullptr;
}

QVector<DefaultCategory> upgradedCategories(const QVector<Category>& current)
{
    QVector<DefaultCategory> result = defaultCategories();
    // The colours that the user has now, for the names that stay.
    for (DefaultCategory& category : result) {
        const auto old = std::find_if(current.cbegin(), current.cend(),
                                      [&category](const Category& c) { return c.name == category.name; });
        if (old == current.cend() || old->color == category.color) {
            continue;
        }
        category.color = old->color;
        for (int i = 0; i < category.subcategories.size(); ++i) {
            category.subcategories[i].color = categoryShade(category.color, i);
        }
    }

    const auto categoryNamed = [&result](const QString& name) {
        return std::find_if(result.begin(), result.end(), [&name](const DefaultCategory& c) { return c.name == name; });
    };
    for (const Category& old : current) {
        if (upgradedCategory({old.name, QString()}).category == old.name && categoryNamed(old.name) == result.end()) {
            result.append(DefaultCategory{old.name, old.color, {}}); // a category of the user
        }
        for (const Subcategory& sub : old.subcategories) {
            const CategoryPair pair{old.name, sub.name};
            const CategoryPair target = upgradedCategory(pair);
            if (target.subcategory != sub.name) {
                continue; // an old default: the list has its replacement
            }
            const auto category = categoryNamed(target.category);
            const auto same = std::find_if(category->subcategories.begin(), category->subcategories.end(),
                                           [&sub](const DefaultSubcategory& s) { return s.name == sub.name; });
            if (same == category->subcategories.end()) {
                category->subcategories.append(DefaultSubcategory{sub.name, sub.color, sub.internalTransfer});
            } else if (target == pair) {
                same->color = sub.color;
                same->internalTransfer = same->internalTransfer || sub.internalTransfer;
            }
        }
    }
    return result;
}

} // namespace Data
