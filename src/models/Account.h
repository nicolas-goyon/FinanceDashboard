#ifndef FINANCEDASHBOARD_MODELS_ACCOUNT_H
#define FINANCEDASHBOARD_MODELS_ACCOUNT_H

#include <QCoreApplication>
#include <QString>
#include <QStringView>
#include <QDate>
#include <QtTypes>

#include <optional>

// ── Data::Account / Data::AccountCategory / Data::AccountType /
//    Data::AccountBalanceCheckpoint ──────────────────────────────────────────
//
// Plain data holders mirroring the row shape of the `accounts`
// / `account_categories` / `account_types` / `account_balance_checkpoints` DB
// tables (see db/tables/AccountsTable.h, db/tables/AccountCategoriesTable.h, db/tables/AccountTypesTable.h,
// db/tables/AccountBalanceCheckpointsTable.h). `id` is the SQLite row id (-1 for a not-yet-persisted
// instance).
//
// The kind of an account (`kind`, 2026-12-16) is a fixed list in the code: it
// decides how the app handles the account (see AccountKind below). The type
// and the category are two labels on top of it, both DB-managed lists edited
// on the "Account types & categories" page. They change no behaviour:
//   - `type`     — the actual banking/financial product (Livret A, LDDS,
//                  PEL, Assurance Vie, PEA, CTO, …) — `account_types` table.
//   - `category` — the usage bucket (Savings, Investments, Urgent
//                  savings, …) — `account_categories` table (its `color` is
//                  for the badges; the one of a type is for the account tabs).
//
// No iban/bic/account-number fields — deliberately removed (see Account
// struct below): the app does not keep them.

namespace Data {

// ── Data::AccountKind ────────────────────────────────────────────────────────
//
// The kind of an account: a fixed list (maintainer decision of 2026-12-16).
// The user cannot rename it or add to it. It decides how the app handles the
// account:
//   - Investment — assets, buys and sells, price updates, valuations
//                  (#208, #246).
//   - Savings    — a savings account (Livret A, LDDS, …, #209): deposits,
//                  withdrawals, interest and valuations, typed by hand.
//   - Current    — a current account of a database of before v0.3.3. The app
//                  manages wealth, not the daily money (maintainer decision of
//                  2026-12-30): it keeps the data of these accounts, and shows
//                  them on no page (isShown()). No page can create one.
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

struct Account {
    int     id = -1;
    QString name;
    QString type;       // e.g. "Livret A", "Assurance Vie" — DB-managed list (account_types)
    QString category;   // e.g. "Savings", "Investments" — DB-managed list (account_categories)
    QString currency;   // "EUR" or "USD" — see AccountsManagePage.qml's currency selector
    QString notes;
    AccountKind kind = AccountKind::Savings;
    // Part of the net worth (#206). Off for an account that the user only
    // follows (the account of a child): the totals do not count it.
    bool    inNetWorth = true;
    // The ceiling of a savings account, in cents, when the user set one. 0: no
    // ceiling. No value: the legal ceiling of its type
    // (SavingsCalc::ceilingCents()).
    std::optional<qint64> ceilingCents;
    // No iban/bic/number: deliberately not stored.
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

// False for a current account: its data stays in the database, but no page and
// no total counts it (see AccountKind).
[[nodiscard]] inline bool isShown(const Account& account)
{
    return account.kind != AccountKind::Current;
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
// point (a valuation). Mirrors the `account_balance_checkpoints` table (see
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
