#ifndef FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_ACCOUNTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_ACCOUNTCONTROLLER_H

#include "models/Account.h"
#include "models/Investment.h"
#include "models/Transaction.h"
#include "utils/Formatter.h"
#include "utils/StatusMessage.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── AccountController ─────────────────────────────────────────────────────────
//
// Session-wide source of truth for the accounts list — backs
// qml/pages/AccountsManagePage.qml (add/edit/remove accounts, manage
// the import link of each account, open the transactions page) and
// qml/pages/AccountTypesCategoriesPage.qml (manage the account-type and
// account-category lists), and is read wherever an account gets picked or
// matched: the snapshot table on TransactionsManagementPage.qml and the
// target-account picker on ImportSnapshotPage.qml.
//
// QML_SINGLETON, same reasoning as CategoryController: accounts are
// cross-cutting (edited on one page, read on several others), so a per-page
// instance would silently reset on navigation.
//
// DB-backed (accounts/account_hashes/account_categories/account_types/
// transactions tables).
//
// Classification/identity notes on Account (see models/Account.h for the
// full rationale):
//   - `kind` (current, investment, savings) is a fixed list in the code
//     (Data::AccountKind): it decides how the app handles the account. The
//     QML shows its names (qsTr, so that a change of language shows them at
//     once): AccountFormDialog.qml and AccountKindBadge.qml.
//   - `type` (CCP, Livret A, Assurance Vie, …) and `category` (Day-to-day,
//     Savings, Investments, Urgent savings, …) are BOTH DB-managed lists now
//     (account_types / account_categories). Each has a colour: the one of the
//     category is for the badges, the one of the type for the outline of the
//     account tabs. They are labels only: they change no behaviour.
//   - No iban/bic/account-number fields are stored on an account — the app
//     does not keep them (product decision). Matching a statement import
//     to an account is purely via the account_hashes table (a tag of one
//     byte, which many bank accounts share: see utils/AccountHashing.h).
//
// Import links: an account can carry tags (see AccountHashesTable). They
// only get added via linkAccountHash() (the "Link this account" action of the
// import review) or by a save of an import (source "auto").
// `hashCount`/`linked` in accounts() let QML show a "not linked yet" badge
// without walking the hashes array itself.
//
// Data shape (rebuilt into a QVariantList on every accounts()/
// accountCategories()/accountTypes() read, same convention as
// CategoryController — no separate QAbstractListModel):
//   accounts: [{ id, name, type, category, currency, notes,
//                hashes: [{ id, hash, source }, ...], hashCount,
//                linked, inNetWorth, kind, isInvestment, typeColor }, ...]
//                (kind: "current", "investment" or "savings")
//   accountCategories: [{ name, color }, ...]
//   accountTypes: [{ name, color }, ...] (color: its own, or the default one)
//   assetCategories: [{ name }, ...]

class AccountController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList accounts READ accounts NOTIFY accountsChanged)
    Q_PROPERTY(QVariantList accountCategories READ accountCategories NOTIFY accountCategoriesChanged)
    Q_PROPERTY(QVariantList accountTypes READ accountTypes NOTIFY accountTypesChanged)
    // The categories of the investment assets: [{ name }, ...] (schema step 13).
    Q_PROPERTY(QVariantList assetCategories READ assetCategories NOTIFY assetCategoriesChanged)
    Q_PROPERTY(QString      statusText READ statusText NOTIFY statusChanged)
    // "success", "warning" or "danger": the StatusBadge variant of statusText (#54).
    Q_PROPERTY(QString      statusLevel READ statusLevel NOTIFY statusChanged)

public:
    explicit AccountController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList accounts() const;
    [[nodiscard]] QVariantList accountCategories() const;
    [[nodiscard]] QVariantList accountTypes() const;
    [[nodiscard]] QVariantList assetCategories() const;
    [[nodiscard]] QString      statusText() const   { return m_status.text(); }
    [[nodiscard]] QString      statusLevel() const  { return m_status.variant(); }

    // Account CRUD (index into the current accounts() list). Each writes
    // through Database::instance() first; the in-memory list (and
    // accountsChanged()) only updates if that write succeeded. No
    // iban/bic/number params — deliberately not stored (product decision).
    // NOLINTBEGIN(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
    // positionally from AccountsManagePage.qml in this exact order; wrapping
    // params in a struct would require rewriting the QML call sites too.
    // `kind` is "current", "investment" or "savings"; an unknown value is refused. updateAccount() refuses a
    // change of kind that kindChangeBlocker() refuses.
    Q_INVOKABLE void addAccount(const QString& name, const QString& type, const QString& category,
                                 const QString& currency, const QString& notes, const QString& kind);
    Q_INVOKABLE void updateAccount(int index, const QString& name, const QString& type, const QString& category,
                                    const QString& currency, const QString& notes, const QString& kind);
    // NOLINTEND(bugprone-easily-swappable-parameters)
    // Why the account (index into accounts()) cannot become `kind`: a
    // sentence for the form, or an empty text when it can.
    Q_INVOKABLE [[nodiscard]] QString kindChangeBlocker(int index, const QString& kind) const;
    Q_INVOKABLE void removeAccount(int index);
    // The index of an account in accounts(), -1 when it is not there.
    Q_INVOKABLE [[nodiscard]] int indexOfAccount(int accountId) const;
    // Changes the name only. False, with the reason in statusText, when the
    // name is empty or another account has it.
    Q_INVOKABLE bool renameAccount(int accountId, const QString& newName);
    // Puts some accounts (their ids) in this order. They share the places that
    // they have now, so the other accounts do not move.
    Q_INVOKABLE bool reorderAccounts(const QVariantList& accountIds);
    // Puts the account in the net worth, or takes it out (#206).
    Q_INVOKABLE void setInNetWorth(int index, bool inNetWorth);

    // Account category CRUD (index into accountCategories()).
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
    // positionally from AccountTypesCategoriesPage.qml.
    Q_INVOKABLE void addAccountCategory(const QString& name, const QString& color);
    Q_INVOKABLE void renameAccountCategory(int index, const QString& newName);
    Q_INVOKABLE void setAccountCategoryColor(int index, const QString& color);
    Q_INVOKABLE void removeAccountCategory(int index);
    // Convenience lookup for anywhere that only has the category as a string.
    Q_INVOKABLE [[nodiscard]] QString accountCategoryColor(const QString& categoryName) const;

    // Account type CRUD (index into accountTypes()).
    Q_INVOKABLE void addAccountType(const QString& name);
    Q_INVOKABLE void renameAccountType(int index, const QString& newName);
    Q_INVOKABLE void removeAccountType(int index);
    // The default colour gives the type its automatic colour back.
    Q_INVOKABLE bool setAccountTypeColor(int index, const QString& color);
    Q_INVOKABLE [[nodiscard]] QString defaultAccountTypeColor(const QString& typeName) const;

    // Asset category CRUD (index into assetCategories()). A plain name list,
    // as the account types. The Investments page reads the list (the asset
    // forms); AccountTypesCategoriesPage.qml manages it. A rename reaches the
    // assets of the category; a removal leaves them with no category (the
    // Investments page reads its assets again when it is shown).
    Q_INVOKABLE void addAssetCategory(const QString& name);
    Q_INVOKABLE void renameAssetCategory(int index, const QString& newName);
    Q_INVOKABLE void removeAssetCategory(int index);

    // Import links (index into accounts()). A link is a tag of one byte
    // (utils/AccountHashing.h, #203): many bank accounts have the same tag,
    // so a tag can be on two accounts. linkAccountHash() is for the tag of
    // the statement under review (ImportSnapshotPage.qml, "Link this
    // account"); a save links it too. forgetImportLink() removes every tag of
    // the account (AccountsManagePage.qml).
    Q_INVOKABLE bool linkAccountHash(int accountIndex, const QString& hash);
    Q_INVOKABLE void forgetImportLink(int accountIndex);
    Q_INVOKABLE [[nodiscard]] bool accountHasHash(int accountIndex, const QString& hash) const;

    // Formatted rows for the per-account transactions page
    // (AccountTransactionsPage.qml) — see models/Transaction.h /
    // db/tables/TransactionsTable.h. Includes the row's real `id` (needed by
    // updateTransaction() below) and the raw ISO dates/amounts alongside the
    // display-formatted text, so the "✎ Edit" dialog can pre-fill its fields
    // without re-parsing Fmt-formatted strings.
    // [{ id, confirmationDate, confirmationDateIso, operationDate, operationDateIso,
    //    name, description, debitText, debit, creditText, credit, balanceText,
    //    category, subcategory }]
    Q_INVOKABLE [[nodiscard]] QVariantList transactionsForAccount(int accountIndex) const;
    // Marks a saved row as an internal transfer, or not (#207, see
    // Database::setInternalTransfer()). `transactionId` is the row id.
    Q_INVOKABLE bool setInternalTransfer(int transactionId, bool on);

    // Edits an already-persisted transaction (by its real row id, from
    // transactionsForAccount()'s "id" field — NOT an index) — backs
    // AccountTransactionsPage.qml's "✎ Edit" dialog. Dates are "yyyy-MM-dd" (Qt::ISODate); one of
    // the two can be empty. The amounts are the typed texts ("1 234,56"; empty
    // is 0). The balances of the later rows follow
    // (Database::updateTransaction()). Returns false, with the reason in
    // statusText, if the write failed or if a date or an amount can't be read;
    // the caller is responsible for re-reading transactionsForAccount()
    // afterward (this method doesn't touch any NOTIFYable property, so QML
    // must re-invoke it explicitly — same reasoning as CategoryController's
    // convenience lookups).
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
    // positionally from AccountTransactionsPage.qml's edit dialog.
    Q_INVOKABLE bool updateTransaction(int transactionId, const QString& confirmationDateIso, const QString& operationDateIso,
                                        const QString& name, const QString& description,
                                        const QString& debitText, const QString& creditText,
                                        const QString& category, const QString& subcategory);

    // ── Balance checkpoints (the "magic number" anchor points) ──────────────────────────────
    // [{ id, date (yyyy-MM-dd), dateText, balance, balanceText, note }],
    // oldest date first.
    Q_INVOKABLE [[nodiscard]] QVariantList balanceCheckpoints(int accountIndex) const;
    // `dateIso` is "yyyy-MM-dd" (Qt::ISODate) — returns false if it doesn't
    // parse or the account index is invalid.
    Q_INVOKABLE bool addBalanceCheckpoint(int accountIndex, const QString& dateIso, double balance, const QString& note);
    Q_INVOKABLE void removeBalanceCheckpoint(int accountIndex, int checkpointIndex);

    // Re-reads accounts/account-categories/account-types from Database — no
    // auto-reseed, even if the result comes back completely empty
    // (deliberately: "Reset Database" in Database Management uses this to
    // refresh this singleton after wiping every table, and that action must
    // leave the lists genuinely empty, not silently repopulate them). "Reset to Mock" reseeds
    // explicitly through Database first, then calls this to pick the fresh
    // rows up. Also called from QML after SnapshotImportController::save()
    // writes to the accounts/hashes tables directly, so this singleton's
    // cached list picks up the change without needing a C++-to-C++
    // back-reference between the two controllers.
    Q_INVOKABLE void reload();

signals:
    void accountsChanged();
    void accountCategoriesChanged();
    void accountTypesChanged();
    void assetCategoriesChanged();
    void statusChanged();

private:
    void setStatus(StatusMessage::Level level, const QString& msg);
    void loadFromDb();
    // The currency of the account at `accountIndex` (its `currency` column),
    // or the app's currency for an index out of the list (#48).
    [[nodiscard]] Fmt::Currency currencyOf(int accountIndex) const;
    // Writes the default account types (CCP, Livret A, LDDS, PEL, Assurance
    // Vie, PEA, CTO, Other), the 4 default account categories (Day-to-day,
    // Savings, Investments, Urgent savings) and 6 demo accounts to the DB, all
    // or nothing, with their record (Database::writeDefaults()). Called from
    // the constructor only: when the three tables are empty and the database
    // has no record of its defaults — not after a reset (#37). The
    // constructor then loads them.
    void seedDefaults();
    // The name of the account `accountId`, for a status text.
    [[nodiscard]] QString nameOfAccount(int accountId) const;

    QVector<Data::Account>         m_accounts;
    QVector<Data::AccountCategory> m_accountCategories;
    QVector<Data::AccountType>     m_accountTypes;
    QVector<Data::AssetCategory>   m_assetCategories;
    StatusMessage                  m_status;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_ACCOUNTCONTROLLER_H
