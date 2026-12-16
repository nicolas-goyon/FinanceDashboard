#include "AccountController.h"

#include "db/Database.h"
#include "utils/AccountHashing.h"
#include "utils/Formatter.h"
#include "utils/Money.h"
#include "models/Account.h"
#include "models/DefaultAccounts.h"
#include "models/Transaction.h"

#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <Qt>
#include <QtLogging>
#include <QtTypes>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)

#include <algorithm>
#include <optional>

namespace {
constexpr int kStatusClearDelayMs = 3000; // how long a status message stays visible
} // namespace

AccountController::AccountController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{
    loadFromDb();
    // Only once per database: empty tables after "Reset Database" are not a
    // fresh DB, and stay empty (#37).
    if (m_accounts.isEmpty() && m_accountCategories.isEmpty() && m_accountTypes.isEmpty()
        && !Database::instance().defaultsWritten(Database::Defaults::Accounts)) {
        seedDefaults();
        loadFromDb(); // all of them, or none
    }
    // The asset categories have their own record (schema step 13): a database
    // of before gets them once too.
    if (m_assetCategories.isEmpty() && !Database::instance().defaultsWritten(Database::Defaults::AssetCategories)) {
        Database& database = Database::instance();
        const bool written = database.writeDefaults(Database::Defaults::AssetCategories, [&database]() {
            for (const QString& name : Data::defaultAssetCategories()) {
                if (database.addAssetCategory(name) < 0) {
                    return false;
                }
            }
            return true;
        });
        if (!written) {
            qWarning() << "[AccountController] could not write the default asset categories:" << database.lastError();
        }
        m_assetCategories = database.loadAssetCategories();
    }
}

void AccountController::loadFromDb()
{
    m_accounts          = Database::instance().loadAccounts();
    m_accountCategories = Database::instance().loadAccountCategories();
    m_accountTypes       = Database::instance().loadAccountTypes();
    m_assetCategories    = Database::instance().loadAssetCategories();
}

void AccountController::reload()
{
    // Deliberately no reseed-if-empty here — see the header doc comment.
    loadFromDb();
    emit accountsChanged();
    emit accountCategoriesChanged();
    emit accountTypesChanged();
    emit assetCategoriesChanged();
}

void AccountController::seedDefaults()
{
    // The default account types and account categories (models/DefaultAccounts.h).
    const QStringList kTypeSeed = Data::defaultAccountTypes();
    const QVector<Data::DefaultAccountCategory> kCatSeed = Data::defaultAccountCategories();

    // Same accounts as before, minus iban/bic/number (no longer stored — see
    // models/Account.h). Accounts start with zero hashes now (nothing to
    // auto-derive from) — they show up as "not linked" until linked via a
    // statement import or a manually-added hash.
    struct SeedAcc {
        QString name, type, category, currency, notes;
        Data::AccountKind kind;
    };
    const QVector<SeedAcc> kAccSeed = {
        { "Checking — Bank A", "CCP",           Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Day-to-day")),  "EUR", "", Data::AccountKind::Current },
        { "Checking — Bank B", "CCP",           Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Day-to-day")),  "EUR", "", Data::AccountKind::Current },
        { "Livret A",          "Livret A",      Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Savings")),     "EUR", "", Data::AccountKind::Savings },
        { "LDDS",              "LDDS",          Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Savings")),     "EUR", "", Data::AccountKind::Savings },
        { "Assurance Vie",     "Assurance Vie", Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Investments")), "EUR", "", Data::AccountKind::Investment },
        { "Trading account",  "CTO",           Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Investments")), "EUR", "", Data::AccountKind::Investment },
    };

    // All the defaults and their record in one SQL transaction: when a write
    // fails, nothing is written, and the next start tries again (#37).
    Database& database = Database::instance();
    const bool written = database.writeDefaults(Database::Defaults::Accounts, [&database, &kTypeSeed, &kCatSeed, &kAccSeed]() {
        for (const QString& name : kTypeSeed) {
            if (database.addAccountType(name) < 0) {
                return false;
            }
        }
        for (const Data::DefaultAccountCategory& seedCat : kCatSeed) {
            if (database.addAccountCategory(seedCat.name, seedCat.color) < 0) {
                return false;
            }
        }
        for (const SeedAcc& seedAcc : kAccSeed) {
            if (database.addAccount(seedAcc.name, seedAcc.type, seedAcc.category, seedAcc.currency, seedAcc.notes, seedAcc.kind) < 0) {
                return false;
            }
        }
        return true;
    });
    if (!written) {
        qWarning() << "[AccountController] could not write the default accounts:" << database.lastError();
    }
}

QVariantList AccountController::accounts() const
{
    QVariantList out;
    out.reserve(m_accounts.size());
    for (const Data::Account& acc : m_accounts) {
        QVariantList hashes;
        hashes.reserve(acc.hashes.size());
        for (const Data::AccountHash& hash : acc.hashes) {
            hashes.append(QVariantMap{
                { "id",     hash.id },
                { "hash",   hash.hash },
                { "source", hash.source },
            });
        }
        out.append(QVariantMap{
            { "id",        acc.id },
            { "name",      acc.name },
            { "type",      acc.type },
            { "category",  acc.category },
            { "currency",  acc.currency },
            { "notes",     acc.notes },
            { "hashes",    hashes },
            { "hashCount", acc.hashes.size() },
            { "linked",    !acc.hashes.isEmpty() },
            { "inNetWorth", acc.inNetWorth },
            { "kind",      Data::kindToString(acc.kind) },
            { "isInvestment", Data::isInvestment(acc) },
        });
    }
    return out;
}

QString AccountController::kindChangeBlocker(int index, const QString& kind) const
{
    if (index < 0 || index >= m_accounts.size() || !Data::isKnownKind(kind)) {
        return {};
    }
    return Database::instance().kindChangeBlocker(m_accounts.at(index).id, Data::kindFromString(kind));
}

QVariantList AccountController::accountCategories() const
{
    QVariantList out;
    out.reserve(m_accountCategories.size());
    for (const Data::AccountCategory& cat : m_accountCategories) {
        out.append(QVariantMap{
            { "name",  cat.name },
            { "color", cat.color },
        });
    }
    return out;
}

QVariantList AccountController::accountTypes() const
{
    QVariantList out;
    out.reserve(m_accountTypes.size());
    for (const Data::AccountType& type : m_accountTypes) {
        out.append(QVariantMap{ { "name", type.name } });
    }
    return out;
}

QVariantList AccountController::assetCategories() const
{
    QVariantList out;
    out.reserve(m_assetCategories.size());
    for (const Data::AssetCategory& category : m_assetCategories) {
        out.append(QVariantMap{ { "name", category.name } });
    }
    return out;
}

void AccountController::addAssetCategory(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    for (const Data::AssetCategory& category : m_assetCategories) {
        if (category.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    const int categoryId = Database::instance().addAssetCategory(trimmed);
    if (categoryId < 0) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not add the asset category"));
        return;
    }
    m_assetCategories.append(Data::AssetCategory{ categoryId, trimmed });
    emit assetCategoriesChanged();
}

void AccountController::renameAssetCategory(int index, const QString& newName)
{
    if (index < 0 || index >= m_assetCategories.size()) {
        return;
    }
    const QString trimmed = newName.trimmed();
    if (trimmed.isEmpty() || trimmed == m_assetCategories.at(index).name) {
        return;
    }
    for (qsizetype i = 0; i < m_assetCategories.size(); ++i) {
        if (i != index && m_assetCategories.at(i).name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            setStatus(StatusMessage::Level::Warning, tr("⚠  An asset category with this name already exists"));
            return;
        }
    }
    if (!Database::instance().renameAssetCategory(m_assetCategories.at(index).id, trimmed)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not rename the asset category"));
        return;
    }
    // index bounds-checked above; QList's at() is const-only.
    m_assetCategories[index].name = trimmed; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    emit assetCategoriesChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Asset category renamed"));
}

void AccountController::removeAssetCategory(int index)
{
    if (index < 0 || index >= m_assetCategories.size()) {
        return;
    }
    if (!Database::instance().removeAssetCategory(m_assetCategories.at(index).id)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not remove the asset category"));
        return;
    }
    m_assetCategories.removeAt(index);
    emit assetCategoriesChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Asset category removed"));
}

QString AccountController::accountCategoryColor(const QString& categoryName) const
{
    for (const Data::AccountCategory& cat : m_accountCategories) {
        if (cat.name == categoryName) {
            return cat.color;
        }
    }
    return {};
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
// positionally from AccountsManagePage.qml in this exact order; wrapping
// params in a struct would require rewriting the QML call site too.
void AccountController::addAccount(const QString& name, const QString& type, const QString& category,
                                    const QString& currency, const QString& notes, const QString& kind)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !Data::isKnownKind(kind)) {
        return;
    }
    for (const Data::Account& acc : m_accounts) {
        if (acc.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            setStatus(StatusMessage::Level::Warning, tr("⚠  An account with this name already exists"));
            return;
        }
    }

    const Data::AccountKind accountKind = Data::kindFromString(kind);
    const int accountId = Database::instance().addAccount(trimmed, type, category, currency, notes, accountKind);
    if (accountId < 0) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the account"));
        return;
    }

    Data::Account acc;
    acc.id       = accountId;
    acc.name     = trimmed;
    acc.type     = type;
    acc.category = category;
    acc.currency = currency;
    acc.notes    = notes;
    acc.kind     = accountKind;

    m_accounts.append(acc);
    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Account added"));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
// positionally from AccountsManagePage.qml in this exact order; wrapping
// params in a struct would require rewriting the QML call site too.
void AccountController::updateAccount(int index, const QString& name, const QString& type, const QString& category,
                                       const QString& currency, const QString& notes, const QString& kind)
{
    if (index < 0 || index >= m_accounts.size() || !Data::isKnownKind(kind)) {
        return;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    for (int i = 0; i < m_accounts.size(); ++i) {
        if (i != index && m_accounts.at(i).name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            setStatus(StatusMessage::Level::Warning, tr("⚠  An account with this name already exists"));
            return;
        }
    }

    const Data::AccountKind accountKind = Data::kindFromString(kind);
    const QString blocker = Database::instance().kindChangeBlocker(m_accounts.at(index).id, accountKind);
    if (!blocker.isEmpty()) {
        setStatus(StatusMessage::Level::Warning, QStringLiteral("⚠  ") + blocker);
        return;
    }
    if (!Database::instance().updateAccount(m_accounts.at(index).id, trimmed, type, category, currency, notes,
                                            accountKind)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the account"));
        return;
    }

    // index is bounds-checked above; QList has no bounds-checked *mutable*
    // accessor (at() is const-only), so operator[] is genuinely required here.
    Data::Account& acc = m_accounts[index]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    acc.name     = trimmed;
    acc.type     = type;
    acc.category = category;
    acc.currency = currency;
    acc.notes    = notes;
    acc.kind     = accountKind;

    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Account updated"));
}

void AccountController::removeAccount(int index)
{
    if (index < 0 || index >= m_accounts.size()) {
        return;
    }
    if (!Database::instance().removeAccount(m_accounts.at(index).id)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not remove the account"));
        return;
    }
    m_accounts.removeAt(index);
    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Account removed"));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
// positionally from AccountTypesCategoriesPage.qml.
void AccountController::setInNetWorth(int index, bool inNetWorth)
{
    if (index < 0 || index >= m_accounts.size()) {
        return;
    }
    // index bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::Account& acc = m_accounts[index]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (acc.inNetWorth == inNetWorth) {
        return;
    }
    if (!Database::instance().setAccountInNetWorth(acc.id, inNetWorth)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not change the net worth of the account"));
        return;
    }
    acc.inNetWorth = inNetWorth;
    emit accountsChanged();
}

void AccountController::addAccountCategory(const QString& name, const QString& color)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    for (const Data::AccountCategory& cat : m_accountCategories) {
        if (cat.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            return;
        }
    }

    const int categoryId = Database::instance().addAccountCategory(trimmed, color);
    if (categoryId < 0) {
        return;
    }

    m_accountCategories.append(Data::AccountCategory{ categoryId, trimmed, color });
    emit accountCategoriesChanged();
}

void AccountController::renameAccountCategory(int index, const QString& newName)
{
    if (index < 0 || index >= m_accountCategories.size()) {
        return;
    }
    const QString trimmed = newName.trimmed();
    const QString oldName = m_accountCategories.at(index).name;
    if (trimmed.isEmpty() || trimmed == oldName) {
        return;
    }
    // Same check as addAccountCategory() (#34). A change of case only is a rename.
    for (qsizetype i = 0; i < m_accountCategories.size(); ++i) {
        if (i != index && m_accountCategories.at(i).name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            setStatus(StatusMessage::Level::Warning, tr("⚠  An account category with this name already exists"));
            return;
        }
    }
    // The rename also reaches the accounts in this category.
    if (!Database::instance().renameAccountCategory(m_accountCategories.at(index).id, trimmed)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not rename the account category"));
        return;
    }
    // index bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    m_accountCategories[index].name = trimmed; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (Data::Account& account : m_accounts) {
        if (account.category == oldName) {
            account.category = trimmed;
        }
    }
    emit accountCategoriesChanged();
    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Account category renamed"));
}

void AccountController::setAccountCategoryColor(int index, const QString& color)
{
    if (index < 0 || index >= m_accountCategories.size()) {
        return;
    }
    if (m_accountCategories.at(index).color == color) {
        return;
    }
    if (!Database::instance().setAccountCategoryColor(m_accountCategories.at(index).id, color)) {
        return;
    }
    // index bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    m_accountCategories[index].color = color; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    emit accountCategoriesChanged();
}

void AccountController::removeAccountCategory(int index)
{
    // No guard against in-use accounts still referencing this category name
    // by string — same known-limitation convention as
    // CategoryController::removeCategory().
    if (index < 0 || index >= m_accountCategories.size()) {
        return;
    }
    if (!Database::instance().removeAccountCategory(m_accountCategories.at(index).id)) {
        return;
    }
    m_accountCategories.removeAt(index);
    emit accountCategoriesChanged();
}

void AccountController::addAccountType(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    for (const Data::AccountType& type : m_accountTypes) {
        if (type.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            return;
        }
    }

    const int typeId = Database::instance().addAccountType(trimmed);
    if (typeId < 0) {
        return;
    }

    m_accountTypes.append(Data::AccountType{ typeId, trimmed });
    emit accountTypesChanged();
}

void AccountController::renameAccountType(int index, const QString& newName)
{
    if (index < 0 || index >= m_accountTypes.size()) {
        return;
    }
    const QString trimmed = newName.trimmed();
    const QString oldName = m_accountTypes.at(index).name;
    if (trimmed.isEmpty() || trimmed == oldName) {
        return;
    }
    // Same check as addAccountType() (#34). A change of case only is a rename.
    for (qsizetype i = 0; i < m_accountTypes.size(); ++i) {
        if (i != index && m_accountTypes.at(i).name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            setStatus(StatusMessage::Level::Warning, tr("⚠  An account type with this name already exists"));
            return;
        }
    }
    // The rename also reaches the accounts of this type.
    if (!Database::instance().renameAccountType(m_accountTypes.at(index).id, trimmed)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not rename the account type"));
        return;
    }
    // index bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    m_accountTypes[index].name = trimmed; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (Data::Account& account : m_accounts) {
        if (account.type == oldName) {
            account.type = trimmed;
        }
    }
    emit accountTypesChanged();
    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Account type renamed"));
}

void AccountController::removeAccountType(int index)
{
    // Same no-guard convention as removeAccountCategory().
    if (index < 0 || index >= m_accountTypes.size()) {
        return;
    }
    if (!Database::instance().removeAccountType(m_accountTypes.at(index).id)) {
        return;
    }
    m_accountTypes.removeAt(index);
    emit accountTypesChanged();
}

QString AccountController::nameOfAccount(int accountId) const
{
    const auto account = std::find_if(m_accounts.cbegin(), m_accounts.cend(),
                                      [accountId](const Data::Account& candidate) { return candidate.id == accountId; });
    return account != m_accounts.cend() ? account->name : tr("another account");
}

bool AccountController::linkAccountHash(int accountIndex, const QString& hash)
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return false;
    }
    const Data::Account& account = m_accounts.at(accountIndex);
    const QString stored = AccountHashing::storedForm(hash);
    if (std::any_of(account.hashes.cbegin(), account.hashes.cend(),
                    [&](const Data::AccountHash& h) { return h.hash == stored; })) {
        return false; // already linked
    }
    // A tag can be on two accounts (#203): the other accounts keep it.
    if (!Database::instance().linkAccountHash(account.id, hash, QStringLiteral("auto"))) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not link the account"));
        return false;
    }
    reload();
    setStatus(StatusMessage::Level::Success, tr("✓  Account linked"));
    return true;
}

// Removes every tag of the account: the import does not suggest it any more,
// until the user links it again from the review of a statement.
void AccountController::forgetImportLink(int accountIndex)
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return;
    }
    // accountIndex bounds-checked above; QList's at() is const-only, so
    // mutating through operator[] is genuinely required here.
    Data::Account& acc = m_accounts[accountIndex]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (!acc.hashes.isEmpty()) {
        if (!Database::instance().removeAccountHash(acc.hashes.constFirst().id)) {
            setStatus(StatusMessage::Level::Danger, tr("⚠  Could not remove the import link"));
            emit accountsChanged();
            return;
        }
        acc.hashes.removeFirst();
    }
    emit accountsChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Import link removed"));
}

bool AccountController::accountHasHash(int accountIndex, const QString& hash) const
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return false;
    }
    const QString trimmed = hash.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    const auto& hashes = m_accounts.at(accountIndex).hashes;
    return std::any_of(hashes.cbegin(), hashes.cend(), [&trimmed](const Data::AccountHash& existingHash) {
        return existingHash.hash.compare(trimmed, Qt::CaseInsensitive) == 0;
    });
}

QVariantList AccountController::transactionsForAccount(int accountIndex) const
{
    QVariantList rows;
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return rows;
    }

    const auto txs = Database::instance().transactionsForAccount(m_accounts.at(accountIndex).id);
    const Fmt::Currency unit = currencyOf(accountIndex);
    rows.reserve(txs.size());
    for (const Data::Transaction& transaction : txs) {
        rows.append(QVariantMap{
            { "id",                  transaction.id },
            { "confirmationDate",    Fmt::dateOrDash(transaction.confirmationDate) },
            { "confirmationDateIso", transaction.confirmationDate.isValid() ? transaction.confirmationDate.toString(Qt::ISODate) : QString() },
            { "operationDate",       Fmt::dateOrDash(transaction.operationDate) },
            { "operationDateIso",    transaction.operationDate.isValid() ? transaction.operationDate.toString(Qt::ISODate) : QString() },
            { "name",                transaction.name },
            { "description",        transaction.description },
            { "debitText",          transaction.debit  > 0.0 ? Fmt::money(-transaction.debit, unit) : QStringLiteral("—") },
            { "debit",              transaction.debit },
            { "creditText",         transaction.credit > 0.0 ? Fmt::money(transaction.credit, unit, true) : QStringLiteral("—") },
            { "credit",             transaction.credit },
            { "balanceText",        Fmt::money(transaction.balanceAfter, unit) },
            { "category",           transaction.category },
            { "subcategory",        transaction.subcategory },
            { "internalTransfer",   Data::isInternalTransfer(transaction) },
        });
    }
    return rows;
}

bool AccountController::setInternalTransfer(int transactionId, bool on)
{
    if (!Database::instance().setInternalTransfer(transactionId, on)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not change the transaction"));
        return false;
    }
    setStatus(StatusMessage::Level::Success,
              on ? tr("✓  Internal transfer") : tr("✓  Not an internal transfer"));
    return true;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called
// positionally from AccountTransactionsPage.qml's edit dialog.
bool AccountController::updateTransaction(int transactionId, const QString& confirmationDateIso, const QString& operationDateIso,
                                           const QString& name, const QString& description, double debit, double credit,
                                           const QString& category, const QString& subcategory)
{
    if (transactionId < 0) {
        return false;
    }
    if (!Money::isValid(debit) || !Money::isValid(credit)) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  The amount is not a number, or it is too large"));
        return false;
    }

    Data::Transaction tx;
    tx.id               = transactionId;
    tx.confirmationDate = confirmationDateIso.isEmpty() ? QDate() : QDate::fromString(confirmationDateIso, Qt::ISODate);
    tx.operationDate    = operationDateIso.isEmpty()    ? QDate() : QDate::fromString(operationDateIso, Qt::ISODate);
    tx.name             = name;
    tx.description      = description;
    tx.debit            = debit;
    tx.credit           = credit;
    tx.category         = category;
    tx.subcategory      = subcategory;

    if (!Database::instance().updateTransaction(tx)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the transaction"));
        return false;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Transaction updated"));
    return true;
}

QVariantList AccountController::balanceCheckpoints(int accountIndex) const
{
    QVariantList rows;
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return rows;
    }
    const auto checkpoints = Database::instance().loadBalanceCheckpoints(m_accounts.at(accountIndex).id);
    rows.reserve(checkpoints.size());
    for (const Data::AccountBalanceCheckpoint& checkpoint : checkpoints) {
        rows.append(QVariantMap{
            { "id",           checkpoint.id },
            { "date",         checkpoint.date.isValid() ? checkpoint.date.toString(Qt::ISODate) : QString() },
            { "dateText",     Fmt::dateOrDash(checkpoint.date) },
            { "balance",      checkpoint.balance },
            { "balanceText",  Fmt::money(checkpoint.balance, currencyOf(accountIndex)) },
            { "note",         checkpoint.note },
        });
    }
    return rows;
}

bool AccountController::addBalanceCheckpoint(int accountIndex, const QString& dateIso, double balance, const QString& note)
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return false;
    }
    const QDate date = QDate::fromString(dateIso, Qt::ISODate);
    if (!date.isValid()) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  Invalid date — use yyyy-MM-dd"));
        return false;
    }
    if (!Money::isValid(balance)) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  The balance is not a number, or it is too large"));
        return false;
    }
    const int checkpointId = Database::instance().addBalanceCheckpoint(m_accounts.at(accountIndex).id, date, balance, note);
    if (checkpointId < 0) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the checkpoint"));
        return false;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Balance checkpoint added"));
    return true;
}

void AccountController::removeBalanceCheckpoint(int accountIndex, int checkpointIndex)
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return;
    }
    const auto checkpoints = Database::instance().loadBalanceCheckpoints(m_accounts.at(accountIndex).id);
    if (checkpointIndex < 0 || checkpointIndex >= checkpoints.size()) {
        return;
    }
    if (!Database::instance().removeBalanceCheckpoint(checkpoints.at(checkpointIndex).id)) {
        return;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Balance checkpoint removed"));
}

QVariantList AccountController::accountBalanceHistory(int accountIndex) const
{
    QVariantList points;
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return points;
    }
    const int accountId = m_accounts.at(accountIndex).id;

    // The bank's running balance (balanceAfter) follows the booking order:
    // the confirmation date, not the operation date. A card payment made on
    // 02/27 and booked on 03/02 comes after a transfer booked on 03/01. So the
    // replay goes in booking order, and each point is a booking date (#36). A
    // row with no confirmation date uses its operation date
    // (Data::bookingDate()).

    QVector<Data::Transaction> txs = Database::instance().transactionsForAccount(accountId);
    QVector<Data::Transaction> dated;
    dated.reserve(txs.size());
    for (const Data::Transaction& tx : txs) {
        if (Data::bookingDate(tx).isValid()) {
            dated.append(tx);
        }
    }
    if (dated.isEmpty()) {
        return points;
    }
    // Database::transactionsForAccount()/TransactionsTable::allForAccount()
    // orders most-recent-first (for the read-only tables); a running-balance
    // walk needs booking order instead. On one day, the rows keep the order
    // of the statement (the order in which they were saved, so the id).
    std::sort(dated.begin(), dated.end(), [](const Data::Transaction& a, const Data::Transaction& b) {
        const QDate dateA = Data::bookingDate(a);
        const QDate dateB = Data::bookingDate(b);
        return dateA != dateB ? dateA < dateB : a.id < b.id;
    });

    // The running balance in whole cents (#33): a sum of thousands of doubles
    // drifts away from the cents.
    qint64 runningCents = 0;
    const std::optional<Data::AccountBalanceCheckpoint> checkpoint =
        Database::instance().latestCheckpointOnOrBefore(accountId, Data::bookingDate(dated.first()));
    if (checkpoint.has_value()) {
        runningCents = Money::toCents(checkpoint->balance);
    } else {
        // No checkpoint at or before the first transaction — infer the
        // balance just before it from its own declared balanceAfter, rather
        // than starting the line at a misleading 0 (product decision).
        const Data::Transaction& first = dated.first();
        runningCents = Money::toCents(first.balanceAfter) - (Money::toCents(first.credit) - Money::toCents(first.debit));
    }

    const Fmt::Currency unit = currencyOf(accountIndex);
    auto pushPoint = [&points, unit](const QDate& date, double balance) {
        points.append(QVariantMap{
            { "dateIso",     date.toString(Qt::ISODate) },
            { "dateText",    Fmt::dateOrDash(date) },
            { "timeMs",      static_cast<double>(date.startOfDay().toMSecsSinceEpoch()) },
            { "balance",     balance },
            { "balanceText", Fmt::money(balance, unit) },
        });
    };

    QDate day = Data::bookingDate(dated.first());
    for (const Data::Transaction& tx : dated) {
        if (Data::bookingDate(tx) != day) {
            pushPoint(day, Money::fromCents(runningCents));
            day = Data::bookingDate(tx);
        }
        runningCents += Money::toCents(tx.credit) - Money::toCents(tx.debit);
    }
    pushPoint(day, Money::fromCents(runningCents)); // last day's cumulative balance

    return points;
}

QVariantMap AccountController::accountBalanceSummary(int accountIndex) const
{
    QVariantMap result;
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return result;
    }
    const int accountId = m_accounts.at(accountIndex).id;
    const QVariantList history = accountBalanceHistory(accountIndex);

    double currentBalance = 0.0;
    QString asOfText = QStringLiteral("—");
    if (!history.isEmpty()) {
        const QVariantMap last = history.last().toMap();
        currentBalance = last.value(QStringLiteral("balance")).toDouble();
        asOfText = last.value(QStringLiteral("dateText")).toString();
    } else {
        // No dated transactions at all — fall back to the latest checkpoint
        // on or before today, if any.
        const std::optional<Data::AccountBalanceCheckpoint> checkpoint =
            Database::instance().latestCheckpointOnOrBefore(accountId, QDate::currentDate());
        if (checkpoint.has_value()) {
            currentBalance = checkpoint->balance;
            asOfText = Fmt::dateOrDash(checkpoint->date);
        }
    }

    result["currentBalanceText"] = Fmt::money(currentBalance, currencyOf(accountIndex));
    result["currentBalanceRaw"]  = currentBalance;
    result["currencySymbol"]     = Fmt::currencySymbol(currencyOf(accountIndex));
    result["asOfDateText"]       = asOfText;
    result["transactionCount"]   = Database::instance().transactionCountForAccount(accountId);
    return result;
}

QVariantMap AccountController::accountCategoryBreakdown(int accountIndex) const
{
    QVariantMap result;
    QVariantList incomeList;
    QVariantList expenseList;
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        result["income"]   = incomeList;
        result["expenses"] = expenseList;
        return result;
    }
    const int accountId = m_accounts.at(accountIndex).id;
    const QVector<Data::Transaction> txs = Database::instance().transactionsForAccount(accountId);

    // Category -> magnitude total; Category -> Subcategory -> magnitude total.
    // Kept as two separate income/expense pairs (rather than one net-total
    // map, like buildImportReport()'s) since a pie slice's value can't be
    // negative — see the header doc comment. The totals are whole cents (#33).
    QMap<QString, qint64> incomeCategoryTotals;
    QMap<QString, qint64> expenseCategoryTotals;
    QMap<QString, QMap<QString, qint64>> incomeSubTotals;
    QMap<QString, QMap<QString, qint64>> expenseSubTotals;

    for (const Data::Transaction& transaction : txs) {
        const QString category    = transaction.category.isEmpty() ? tr("Uncategorized") : transaction.category;
        const QString subcategory = transaction.subcategory.isEmpty() ? QStringLiteral("—") : transaction.subcategory;

        const qint64 credit = Money::toCents(transaction.credit);
        const qint64 debit = Money::toCents(transaction.debit);
        if (credit > 0) {
            incomeCategoryTotals[category] += credit;
            incomeSubTotals[category][subcategory] += credit;
        }
        if (debit > 0) {
            expenseCategoryTotals[category] += debit;
            expenseSubTotals[category][subcategory] += debit;
        }
    }

    const Fmt::Currency unit = currencyOf(accountIndex);
    auto buildList = [unit](const QMap<QString, qint64>& categoryTotals,
                             const QMap<QString, QMap<QString, qint64>>& subTotals) {
        QVariantList list;
        for (auto categoryIt = categoryTotals.constBegin(); categoryIt != categoryTotals.constEnd(); ++categoryIt) {
            QVariantList subcategories;
            const QMap<QString, qint64> subMap = subTotals.value(categoryIt.key());
            for (auto subIt = subMap.constBegin(); subIt != subMap.constEnd(); ++subIt) {
                const double total = Money::fromCents(subIt.value());
                subcategories.append(QVariantMap{
                    { "subcategory", subIt.key() },
                    { "totalRaw",    total },
                    { "totalText",   Fmt::money(total, unit) },
                });
            }
            const double total = Money::fromCents(categoryIt.value());
            list.append(QVariantMap{
                { "category",      categoryIt.key() },
                { "totalRaw",      total },
                { "totalText",     Fmt::money(total, unit) },
                { "subcategories", subcategories },
            });
        }
        return list;
    };

    result["income"]   = buildList(incomeCategoryTotals, incomeSubTotals);
    result["expenses"] = buildList(expenseCategoryTotals, expenseSubTotals);
    return result;
}

Fmt::Currency AccountController::currencyOf(int accountIndex) const
{
    if (accountIndex < 0 || accountIndex >= m_accounts.size()) {
        return Fmt::currency();
    }
    return Fmt::currencyFromCode(m_accounts.at(accountIndex).currency);
}

void AccountController::setStatus(StatusMessage::Level level, const QString& msg)
{
    m_status.show(level, msg);
}
