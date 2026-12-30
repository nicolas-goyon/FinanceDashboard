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
// Session-wide source of truth for the accounts list. Backs
// qml/pages/AccountsManagePage.qml (add, edit and remove accounts, and their
// valuations) and qml/pages/AccountTypesCategoriesPage.qml (the lists of
// account types and account categories).
//
// QML_SINGLETON: the accounts are edited on one page and read on several others.
//
// DB-backed (accounts, account_categories and account_types tables).
//
// Classification/identity notes on Account (see models/Account.h for the
// full rationale):
//   - `kind` (investment, savings) is a fixed list in the code
//     (Data::AccountKind): it decides how the app handles the account. The
//     QML shows its names (qsTr, so that a change of language shows them at
//     once): AccountFormDialog.qml and AccountKindBadge.qml.
//   - `type` (Livret A, Assurance Vie, …) and `category` (Savings,
//     Investments, Urgent savings, …) are BOTH DB-managed lists now
//     (account_types / account_categories). Each has a colour: the one of the
//     category is for the badges, the one of the type for the outline of the
//     account tabs. They are labels only: they change no behaviour.
//   - No iban/bic/account-number fields are stored on an account — the app
//     does not keep them (product decision).
//
// Data shape (rebuilt into a QVariantList on every accounts()/
// accountCategories()/accountTypes() read,
// no separate QAbstractListModel):
//   accounts: [{ id, name, type, category, currency, notes,
//                inNetWorth, kind, isInvestment, typeColor }, ...]
//                (kind: "investment" or "savings"). The current accounts of a
//                database of before v0.3.3 are not in it (Data::isShown()).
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
    // `kind` is "investment" or "savings"; another value is refused. updateAccount() refuses a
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
    // rows up.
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
    // Writes the default account types (Livret A, LDDS, PEL, Assurance
    // Vie, PEA, CTO, Other), the 3 default account categories (Savings,
    // Investments, Urgent savings) and 4 demo accounts to the DB, all
    // or nothing, with their record (Database::writeDefaults()). Called from
    // the constructor only: when the three tables are empty and the database
    // has no record of its defaults — not after a reset (#37). The
    // constructor then loads them.
    void seedDefaults();

    QVector<Data::Account>         m_accounts;    // those that the app shows
    QStringList                    m_hiddenNames; // the other ones: their names are taken
    QVector<Data::AccountCategory> m_accountCategories;
    QVector<Data::AccountType>     m_accountTypes;
    QVector<Data::AssetCategory>   m_assetCategories;
    StatusMessage                  m_status;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_ACCOUNTCONTROLLER_H
