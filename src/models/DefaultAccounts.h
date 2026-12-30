#ifndef FINANCEDASHBOARD_MODELS_DEFAULTACCOUNTS_H
#define FINANCEDASHBOARD_MODELS_DEFAULTACCOUNTS_H

#include "models/Account.h"

#include <QString>
#include <QStringList>
#include <QVector>

// ── Default account types, account categories and asset categories ───────────
//
// The account types and the account categories that a new database gets
// (AccountController::seedDefaults()), that "Reset … to the defaults" writes
// back (Database Management, #239), and that the mock data uses. One list for
// the three, as models/DefaultCategories.h for the transaction categories.
//
// The account category names are translated with the language of the app at
// the time they are written (context "DefaultAccountCategories", see
// Data::accountCategory() in models/Account.h); after that they are data.
// The account types are names of French banking products: they are not
// translated.
namespace Data {

struct DefaultAccountCategory {
    QString name;
    QString color;
};

[[nodiscard]] QStringList defaultAccountTypes();
// The colour of an account type that has none of its own: a fixed one for the
// usual savings products, else one that depends on the name only. Empty for an
// empty name.
[[nodiscard]] QString defaultAccountTypeColor(const QString& typeName);
// The colour of the accounts of a type: the one that the user chose for it in
// `types` (Database::loadAccountTypes()), else the default one of its name.
[[nodiscard]] QString accountTypeColor(const QVector<AccountType>& types, const QString& typeName);
[[nodiscard]] QVector<DefaultAccountCategory> defaultAccountCategories();
// The default categories of the investment assets (ETF, Stocks, Crypto,
// Metals), translated with the language of the app at the time they are
// written (context "DefaultAssetCategories"); after that they are data.
[[nodiscard]] QStringList defaultAssetCategories();

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_DEFAULTACCOUNTS_H
