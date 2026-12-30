#ifndef FINANCEDASHBOARD_MODELS_ACCOUNT_H
#define FINANCEDASHBOARD_MODELS_ACCOUNT_H

#include <QCoreApplication>
#include <QString>
#include <QStringView>
#include <QDate>
#include <QVector>
#include <QtTypes>

#include <optional>

// ── Data::AccountHash / Data::Account / Data::AccountCategory / Data::AccountType /
//    Data::AccountBalanceCheckpoint ──────────────────────────────────────────
//
// Plain data holders mirroring the row shape of the `accounts` / `account_hashes`
// / `account_categories` / `account_types` / `account_balance_checkpoints` DB
// tables (see db/tables/AccountsTable.h, db/tables/AccountHashesTable.h,
// db/tables/AccountCategoriesTable.h, db/tables/AccountTypesTable.h,
// db/tables/AccountBalanceCheckpointsTable.h) — same convention as
// models/Category.h. `id` is the SQLite row id (-1 for a not-yet-persisted
// instance).
//
// The kind of an account (`kind`, 2026-12-16) is a fixed list in the code: it
// decides how the app handles the account (see AccountKind below). The type
// and the category are two labels on top of it, both DB-managed lists edited
// on the "Account types & categories" page. They change no behaviour:
//   - `type`     — the actual banking/financial product (CCP, Livret A, LDDS,
//                  PEL, Assurance Vie, PEA, CTO, …) — `account_types` table.
//   - `category` — the usage bucket (Day-to-day, Savings, Investments, Urgent
//                  savings, …) — `account_categories` table (its `color` is
//                  for the badges; the one of a type is for the account tabs).
//
// No iban/bic/account-number fields — deliberately removed (see Account
// struct below): the app does not keep them. Accounts are matched to a
// statement import purely via the account_hashes table now (a fingerprint,
// not a security feature: see utils/AccountHashing.h).

namespace Data {

// ── Data::AccountKind ────────────────────────────────────────────────────────
//
// The kind of an account: a fixed list (maintainer decision of 2026-12-16).
// The user cannot rename it or add to it. It decides how the app handles the
// account:
//   - Current    — imported transactions with categories, category rules,
//                  balance checkpoints. The default.
//   - Investment — assets, buys and sells, price updates, valuations
//                  (#208, #246). No statement import, no transactions.
//   - Savings    — a savings account (Livret A, LDDS, …, #209). For now it
//                  works as a current account; the Savings page shows it.
// Stored as text in accounts.kind ("current", "investment", "savings",
// schema step 12).
enum class AccountKind { Current, Investment, Savings };

[[nodiscard]] inline QString kindToString(AccountKind kind)
{
    switch (kind) {
    case AccountKind::Investment: return QStringLiteral("investment");
    case AccountKind::Savings:    return QStringLiteral("savings");
    case AccountKind::Current:    break;
    }
    return QStringLiteral("current");
}

// An unknown text gives Current (a value of a newer version of the app).
[[nodiscard]] inline AccountKind kindFromString(QStringView text)
{
    if (text == u"investment") {
        return AccountKind::Investment;
    }
    if (text == u"savings") {
        return AccountKind::Savings;
    }
    return AccountKind::Current;
}

// True when `text` is one of the stored values above.
[[nodiscard]] inline bool isKnownKind(QStringView text)
{
    return text == u"current" || text == u"investment" || text == u"savings";
}

struct AccountHash {
    int     id = -1;
    QString hash;
    QString source; // "auto" (derived from IBAN+BIC) or "manual"
};

struct Account {
    int     id = -1;
    QString name;
    QString type;       // e.g. "CCP", "Livret A", "Assurance Vie" — DB-managed list (account_types)
    QString category;   // e.g. "Day-to-day", "Savings" — DB-managed list (account_categories)
    QString currency;   // "EUR" or "USD" — see AccountsManagePage.qml's currency selector
    QString notes;
    AccountKind kind = AccountKind::Current;
    // Part of the net worth (#206): the accounts of the user (checking,
    // savings, investments). A move between two of them is neither income
    // nor spending. Off for an account that the user only follows (a joint
    // account, the account of a child): money that goes to it is spending.
    bool    inNetWorth = true;
    // The ceiling of a savings account, in cents, when the user set one. 0: no
    // ceiling. No value: the legal ceiling of its type
    // (SavingsCalc::ceilingCents()).
    std::optional<qint64> ceilingCents;
    QVector<AccountHash> hashes;
    // No iban/bic/number: deliberately NOT stored, the app does not keep them — removed after having been MOCK
    // fields used only to demo hash derivation. Statement import still
    // computes a hash from the *parsed file's* iban/bic (transient, never
    // written to the accounts table) — see AccountHashing.h /
    // SnapshotImportController.
};

// A default account category, in the language of the app (context
// "DefaultAccountCategories"). The seeders write its name; the name is data
// after that.
[[nodiscard]] inline QString accountCategory(const char* englishName)
{
    return QCoreApplication::translate("DefaultAccountCategories", englishName);
}

// True when `category` is the default account category `englishName` in one
// of the languages of the app: a database made in French has "\u00c9pargne",
// not "Savings". The French names are written here too, so that a database
// made in French still works after a switch to English.
[[nodiscard]] inline bool isDefaultAccountCategory(const QString& category, const char* englishName,
                                                   QStringView frenchName)
{
    return category.compare(QLatin1String(englishName), Qt::CaseInsensitive) == 0
           || category.compare(frenchName, Qt::CaseInsensitive) == 0
           || category.compare(accountCategory(englishName), Qt::CaseInsensitive) == 0;
}

// An investment account (#208): its value changes with the market, so its
// balance checkpoints are valuations that the user enters from the statement
// of the bank, and it can hold assets (#246).
[[nodiscard]] inline bool isInvestment(const Account& account)
{
    return account.kind == AccountKind::Investment;
}

// A savings account (#209, #211).
[[nodiscard]] inline bool isSavings(const Account& account)
{
    return account.kind == AccountKind::Savings;
}

// The kind of an account of before schema step 12, guessed from its names
// (the rule of the app before the kinds): the account category "Investments"
// or a type of the default list for investments; else the account category
// "Savings" or a type of the default list for regulated savings; else a
// current account. Only the upgrade (Database::migrateTo12()) uses it, once.
[[nodiscard]] inline AccountKind guessKindFromNames(const QString& type, const QString& category)
{
    if (isDefaultAccountCategory(category, "Investments", u"Investissements")) {
        return AccountKind::Investment;
    }
    for (const char* name : {"PEA", "CTO", "Assurance Vie"}) {
        if (type.compare(QLatin1String(name), Qt::CaseInsensitive) == 0) {
            return AccountKind::Investment;
        }
    }
    if (isDefaultAccountCategory(category, "Savings", u"\u00c9pargne")) {
        return AccountKind::Savings;
    }
    for (const char* name : {"Livret A", "LDDS", "LEP", "PEL", "CEL", "Livret Jeune"}) {
        if (type.compare(QLatin1String(name), Qt::CaseInsensitive) == 0) {
            return AccountKind::Savings;
        }
    }
    return AccountKind::Current;
}

struct AccountCategory {
    int     id = -1;
    QString name;
    QString color;
};

struct AccountType {
    int     id = -1;
    QString name;
    // The colour that the user chose ("#rrggbb"). Empty: the colour that the
    // app gives to the name (Data::defaultAccountTypeColor()).
    QString color;
};

// A user-entered "the balance of this account was X on this date" anchor
// point (the "magic number" from the product request) — lets reconciliation
// (see SnapshotImportController::checkReconciliation()) validate an
// imported statement's declared opening balance against something real even
// when full transaction history since account opening hasn't been imported.
// Mirrors the `account_balance_checkpoints` table (see
// db/tables/AccountBalanceCheckpointsTable.h). An account can carry several
// checkpoints over time (e.g. one per year that can't be fully imported).
struct AccountBalanceCheckpoint {
    int     id = -1;
    int     accountId = -1;
    QDate   date;
    double  balance = 0.0;
    QString note;
};

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_ACCOUNT_H
