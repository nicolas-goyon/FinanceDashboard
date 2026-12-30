#ifndef FINANCEDASHBOARD_DB_DATABASE_H
#define FINANCEDASHBOARD_DB_DATABASE_H

#include "db/tables/CategoriesTable.h"
#include "db/tables/SubcategoriesTable.h"
#include "db/tables/AccountsTable.h"
#include "db/tables/AccountHashesTable.h"
#include "db/tables/AccountCategoriesTable.h"
#include "db/tables/AccountTypesTable.h"
#include "db/tables/TransactionsTable.h"
#include "db/tables/AccountBalanceCheckpointsTable.h"
#include "db/tables/CategoryRulesTable.h"
#include "db/tables/SettingsTable.h"
#include "db/tables/InvestmentAssetsTable.h"
#include "db/tables/InvestmentGoalsTable.h"
#include "db/tables/RegularOperationsTable.h"
#include "db/tables/AssetCategoriesTable.h"
#include "db/tables/AssetOnlinePricesTable.h"
#include "db/tables/AssetOperationsTable.h"
#include "db/tables/TransferRefusalsTable.h"
#include "db/tables/ProjectsTable.h"
#include "db/tables/SavingsRatesTable.h"
#include "models/Category.h"
#include "models/DefaultAccounts.h"
#include "models/CategoryUpgrade.h"
#include "models/DefaultCategories.h"
#include "models/CategoryRule.h"
#include "models/Account.h"
#include "models/Transaction.h"
#include "models/Investment.h"

#include <QByteArray>
#include <QByteArrayList>
#include <QHash>
#include <QSet>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <optional>
#include <QString>
#include <QDate>
#include <QVector>
#include <QSqlDatabase>
#include <utility>

// ── Database ──────────────────────────────────────────────────────────────────
//
// Singleton that owns the SQLite connection and orchestrates the table
// classes. The SQL of one table lives in its table class. Database has the
// connection, the schema upgrades and the operations on several tables.
//
// Call Database::instance().open(path) once in main() before any tab runs.

class Database
{
public:
    static Database& instance();

    // Open (and initialise) the SQLite file at `path`.
    // Creates tables on first run, then upgrades the schema to the version of
    // this app (see upgrade()). Returns false on failure. After a failure the
    // connection is closed (isOpen() is false), so nothing writes to a file
    // that this version of the app cannot use; openError() tells why.
    bool    open(const QString& path);
    // Closes the connection; open() can then open another file (tests).
    void    close();
    [[nodiscard]] bool    isOpen() const;
    // A message for the last failure, when the method sets one. The write
    // methods refuse an empty name, currency, account hash or hash source, and
    // an invalid checkpoint date, before any write, with a message here (#34,
    // #125).
    [[nodiscard]] QString lastError() const;

    // Why the last open() failed, for the hint of the fatal start-up step
    // (StartupChecks). NewerSchema and UpgradeFailed leave the file as it was.
    enum class OpenError {
        None,
        CannotOpen,    // the file cannot be opened, read or created
        NewerSchema,   // a newer version of the app saved the file
        UpgradeFailed, // the copy or the upgrade failed; the file is unchanged
    };
    [[nodiscard]] OpenError openError() const { return m_openError; }

    // ── Schema version (PRAGMA user_version) ─────────────────────────────────
    // The schema version that this app writes. Each version after 0 is one
    // ordered migration step in upgrade().
    static constexpr int kSchemaVersion = 25;
    // The schema version from which the database holds no bank identifier (#204).
    static constexpr int kPrivacyVersion = 7;
    [[nodiscard]] int schemaVersion() const;
    // Empty, unless the last open() upgraded an existing database: then one
    // or more sentences for the user (old and new version, where the backup
    // copy is, how many duplicate transactions were removed, how many rows
    // had an amount rounded to the cent, how many links of an account hash
    // to another account were removed, what happened to the category rules).
    [[nodiscard]] QString upgradeReport() const { return m_upgradeReport; }

    // The transactions table, for a test that writes a row directly.
    TransactionsTable&      transactionsTable()     { return m_transactionsTable; }

    // Raw Qt database handle, for the tests.
    [[nodiscard]] QSqlDatabase sqlDatabase() const  { return m_db; }

    // ── High-level operations ─────────────────────────────────────────────────

    // ── Categories ─────────────────

    // Every category, insertion order, with its subcategories populated.
    [[nodiscard]] QVector<Data::Category> loadCategories() const;

    // Returns the new category's row id, or -1 on failure (DB not open, or a
    // UNIQUE(name) violation — callers check for duplicate names first).
    int  addCategory(const QString& name, const QString& color);
    bool renameCategory(int categoryId, const QString& newName);
    bool setCategoryColor(int categoryId, const QString& color);
    // Deletes the category and all of its subcategories (one transaction).
    bool removeCategory(int categoryId);

    // Returns the new subcategory's row id, or -1 on failure.
    int  addSubcategory(int categoryId, const QString& name, const QString& color, bool internalTransfer = false);
    bool renameSubcategory(int subcategoryId, const QString& newName);
    bool setSubcategoryColor(int subcategoryId, const QString& color);
    bool removeSubcategory(int subcategoryId);
    // Links the subcategory to the internal transfers, or not. The next
    // operations that get it follow. The saved operations do not change.
    bool setSubcategoryTransfer(int subcategoryId, bool on);

    // ── Accounts ─────────────────────

    // Every account, in the order of the user (setAccountOrder()), then by
    // insertion order, with its hashes populated.
    [[nodiscard]] QVector<Data::Account> loadAccounts() const;

    // Returns the new account's row id, or -1 on failure (DB not open, or a
    // UNIQUE(name) violation — callers check for duplicate names first). No
    // iban/bic/number params — deliberately not stored (product decision).
    // `kind` is the fixed kind of the account (Data::AccountKind).
    int  addAccount(const QString& name, const QString& type, const QString& category,
                     const QString& currency, const QString& notes,
                     Data::AccountKind kind = Data::AccountKind::Current);
    // A change of kind is refused (false, lastError()) when the account has
    // data of its old kind that the new kind does not show: assets for a
    // move out of Investment, transactions for a move to Investment. See
    // kindChangeBlocker().
    bool updateAccount(int accountId, const QString& name, const QString& type, const QString& category,
                        const QString& currency, const QString& notes, Data::AccountKind kind);
    // Why the account cannot become `kind`: a sentence for the UI, or an
    // empty text when it can (also when the kind does not change).
    [[nodiscard]] QString kindChangeBlocker(int accountId, Data::AccountKind kind) const;
    // The kind of the account; Current when there is no such account.
    [[nodiscard]] Data::AccountKind accountKindOf(int accountId) const;
    // Deletes the account and all of its hashes and transactions (one transaction).
    bool removeAccount(int accountId);
    // Puts the account in the net worth, or takes it out (#206).
    bool setAccountInNetWorth(int accountId, bool inNetWorth);

    // The order of the accounts in the lists: every account id, once each, in
    // the new order. Any other list is refused.
    bool setAccountOrder(const QVector<int>& accountIds);

    // ── Rate and ceiling of a savings account (schema step 21) ─────────────────
    // The ceiling in cents: 0 for no ceiling, no value for the legal ceiling of
    // the type of the account. A negative one is refused.
    bool setAccountCeiling(int accountId, std::optional<qint64> cents);
    // The rates of an account, oldest first. The write methods refuse a rate
    // that is not valid (Data::isValidSavingsRate()), and a second rate on the
    // same day, with a message in lastError().
    [[nodiscard]] QVector<Data::SavingsRate> loadSavingsRates(int accountId) const;
    int addSavingsRate(const Data::SavingsRate& rate); // the new id, or -1
    bool updateSavingsRate(const Data::SavingsRate& rate);
    bool removeSavingsRate(int rateId);

    // An account tag (#203): 2 hexadecimal characters, in lower case
    // (AccountHashing::storedForm()); these methods take it in any case. A
    // tag can be on two accounts, once on each.
    // addAccountHash() returns the new row's id, or -1 with a message in
    // lastError() (also when this account already has the tag).
    int  addAccountHash(int accountId, const QString& hash, const QString& source);
    // Links the tag of a statement to `accountId` (nothing changes when the
    // account has it). The other accounts keep it. `legacyHash`: a value to
    // remove first (none since v0.3.0). False with a message in lastError()
    // on failure.
    bool linkAccountHash(int accountId, const QString& hash, const QString& source,
                         const QString& legacyHash = QString());
    bool removeAccountHash(int hashId);
    [[nodiscard]] bool accountHasHash(int accountId, const QString& hash) const;
    // The id of the first account that has `hash`, or -1.
    [[nodiscard]] int accountOfHash(const QString& hash) const;
    // The name of an account, for the log (its id when it has none).
    [[nodiscard]] QString accountName(int accountId) const;

    // ── Account categories (usage buckets: Day-to-day, Savings, …) ──────────────

    [[nodiscard]] QVector<Data::AccountCategory> loadAccountCategories() const;
    int  addAccountCategory(const QString& name, const QString& color);
    bool renameAccountCategory(int accountCategoryId, const QString& newName);
    bool setAccountCategoryColor(int accountCategoryId, const QString& color);
    bool removeAccountCategory(int accountCategoryId);

    // ── Account types (banking products: CCP, Livret A, …) ──────────────────────

    [[nodiscard]] QVector<Data::AccountType> loadAccountTypes() const;
    int  addAccountType(const QString& name);
    bool renameAccountType(int typeId, const QString& newName);
    // An empty colour: the default one of the name.
    bool setAccountTypeColor(int typeId, const QString& color);
    bool removeAccountType(int typeId);

    // ── Transactions (persisted, categorized) ───────────────────────────────────

    // Appends every transaction in the batch to `accountId` (does not clear
    // existing rows — see TransactionsTable::insertBatch()).
    bool insertTransactions(int accountId, const QVector<Data::Transaction>& txs);
    // Saves an imported statement in one SQL transaction: the rows, the
    // account tag (when `accountHash` is not empty, see linkAccountHash())
    // and the balance
    // checkpoints. If one write
    // fails, nothing is written and lastError() tells which write failed.
    // A row that the account already has (same fingerprint, see
    // TransactionsTable) is skipped; `inserted`, when not null, receives the
    // number of rows written.
    // `legacyHash`: the fingerprint of the same statement from before #50
    // (AccountHashing::legacyCompute()); `accountHash` replaces it (#50).
    // Refused for an investment account (Data::AccountKind::Investment): it
    // has no transactions.
    bool saveImport(int accountId, const QVector<Data::Transaction>& txs, const QString& accountHash,
                    const QVector<Data::AccountBalanceCheckpoint>& checkpoints, int* inserted = nullptr,
                    const QString& legacyHash = QString());
    // The fingerprints of the rows that `accountId` already has, each with
    // the operation date of its row (see TransactionsTable).
    [[nodiscard]] QHash<QString, QDate> transactionFingerprints(int accountId) const;
    [[nodiscard]] QVector<Data::Transaction> transactionsForAccount(int accountId) const;
    [[nodiscard]] int  transactionCountForAccount(int accountId) const;
    // Edits an already-persisted row in place (by Data::Transaction::id) —
    // see TransactionsTable::updateById() for exactly which fields this
    // touches. When the amount or the booking date changes, the balances of the
    // row and of the later ones follow, up to the next balance checkpoint
    // (NetWorthCalc::balancesAfterChange(), #256). One SQL transaction.
    // Returns false if the DB isn't open, the row does not exist or a write failed.
    bool updateTransaction(const Data::Transaction& tx);
    // One transaction typed by hand (the page of a savings account): add,
    // change, remove. Each is one SQL transaction, and refuses, with a
    // message in lastError(): no valid booking date, an amount that is not
    // valid or is 0, an investment account, a row that does not exist.
    // They keep the balance before the first row of the account (see
    // keepOpening()), so today's balance moves by the amount that changed.
    // Returns the id of the new row, or -1. `balanceAfter`, `fingerprint` and
    // `sourceTemplate` of `tx` are ignored; `transferId` > 0 marks the row
    // as an internal transfer with no other side, and Data::kStartingBalance
    // as a starting balance (a credit only).
    int  addTransaction(int accountId, const Data::Transaction& tx);
    bool changeTransaction(const Data::Transaction& tx);
    // The other side of an internal transfer becomes not decided again.
    bool removeTransaction(int transactionId);
    // Deletes every transaction for `accountId` but leaves the account and
    // its hashes/checkpoints in place — the "Clear transactions" action on
    // Database Management,
    // distinct from removeAccount()'s full cascade below.
    bool clearTransactionsForAccount(int accountId);
    // Last transaction of `accountId` booked on or before `date` — see
    // TransactionsTable::latestOnOrBefore(). Used by
    // SnapshotImportController::checkReconciliation() as the fallback
    // "previously recorded balance" reference when there's no closer
    // balance checkpoint.
    [[nodiscard]] std::optional<Data::Transaction> latestTransactionOnOrBefore(int accountId, const QDate& date) const;
    // Every categorized transaction across every account, oldest first — the
    // category predictor's training set (see TransactionsTable::
    // allCategorized() for why it ignores account boundaries, and
    // src/predict/CategoryPredictor.h for what it does with them).
    [[nodiscard]] QVector<Data::Transaction> allCategorizedTransactions() const;

    // ── Internal transfers (#207, see Data::Transaction::transferId) ────────────

    // Every transaction of every account, oldest first.
    [[nodiscard]] QVector<Data::Transaction> allTransactions() const;
    // The buys and the sells of every investment account, oldest first.
    [[nodiscard]] QVector<Data::AssetTrade> allAssetTrades() const;
    // The two sides become one transfer: the id of the debit row, or of the
    // only transaction when the other side is a buy or a sell. One SQL
    // transaction. Refused for two asset operations.
    bool confirmTransfer(const Data::TransferSide& from, const Data::TransferSide& to);
    // The round-ups of payments (Data::Transaction::roundUp). linkRoundUps():
    // each pair (debit id, credit id) becomes one transfer, a round-up on both
    // sides. markRoundUps(): rows with no other side yet. One SQL transaction
    // each.
    bool linkRoundUps(const QVector<std::pair<int, int>>& pairs);
    bool markRoundUps(const QVector<int>& transactionIds);
    // The app does not suggest this pair again. Each side stays not decided,
    // so that it can still go with another operation.
    bool refuseTransfer(const Data::TransferSide& from, const Data::TransferSide& to);
    [[nodiscard]] QVector<Data::TransferRefusal> loadTransferRefusals() const;
    // Marks one row by hand. On: the row becomes a transfer, alone when it
    // is not one yet. Off: the row, and the other side of its transfer, are
    // not a transfer any more.
    bool setInternalTransfer(int transactionId, bool on);
    // Marks a credit as the starting balance of its account
    // (Data::kStartingBalance), or as not decided again. The other side of its
    // transfer, if any, becomes not decided.
    bool setStartingBalance(int transactionId, bool on);

    // ── Regular operations (schema step 19, calc/RegularCalc.h) ────────────────
    // The answers of the user: the confirmed operations, and the refused ones.
    // The write methods refuse an operation that is not valid
    // (Data::isValidRegularOperation()), with a message in lastError().
    [[nodiscard]] QVector<Data::RegularOperation> loadRegularOperations() const;
    int addRegularOperation(const Data::RegularOperation& operation); // the new id, or -1
    bool updateRegularOperation(const Data::RegularOperation& operation);
    bool removeRegularOperation(int operationId);

    // ── Category rules (top rung of category prediction) ─────────────────────────────────────────

    [[nodiscard]] QVector<Data::CategoryRule> loadCategoryRules() const;
    // "Teach or re-teach": if a rule already exists for this (already
    // normalized — see Data::CategoryRule::pattern) merchant key, it is
    // repointed at the new category/subcategory and its id returned;
    // otherwise a new rule is inserted. Never creates a second rule for the
    // same pattern, so correcting yourself replaces the old instruction
    // instead of leaving two contradictory ones for the predictor to pick
    // between. Returns -1 on failure or if pattern/category is empty.
    int  addCategoryRule(const QString& pattern, const QString& category, const QString& subcategory);
    // No page calls it yet: it is for the page that will list and remove the
    // rules (#249).
    bool removeCategoryRule(int ruleId);

    // ── Balance checkpoints (the "magic number" anchor points) ──────────────────────────────

    [[nodiscard]] QVector<Data::AccountBalanceCheckpoint> loadBalanceCheckpoints(int accountId) const;
    // Returns the new checkpoint's row id, or -1 on failure.
    int  addBalanceCheckpoint(int accountId, const QDate& date, double balance, const QString& note);
    bool updateBalanceCheckpoint(int checkpointId, const QDate& date, double balance, const QString& note);
    bool removeBalanceCheckpoint(int checkpointId);
    // Most recent checkpoint for `accountId` on or before `date`, or
    // nullopt if the account has none (or none dated early enough) — see
    // AccountBalanceCheckpointsTable::latestOnOrBefore().
    [[nodiscard]] std::optional<Data::AccountBalanceCheckpoint> latestCheckpointOnOrBefore(int accountId, const QDate& date) const;

    // ── Assets of the investment accounts (schema step 11) ──────────────────────
    // An asset has a name, and its operations: buys, sells and price updates
    // (models/Investment.h, calc/InvestmentCalc.h). The write methods refuse a
    // value that is not valid before any write, with a message in lastError():
    // an empty name, an invalid date, a quantity of 0 or less, a negative
    // price or fee, and a sell of more units than the asset has on its date.

    // The assets of an account, in the order of creation, each with its
    // operations (oldest first).
    [[nodiscard]] QVector<Data::InvestmentAsset> loadInvestmentAssets(int accountId) const;
    // Adds an asset and its first buy (`firstBuy.assetId` is ignored), in one
    // SQL transaction. Returns the id of the asset, or -1.
    // `category`: the name of an asset category, or empty.
    int  addInvestmentAsset(int accountId, const QString& name, const Data::AssetOperation& firstBuy,
                            const QString& category = {});
    bool renameInvestmentAsset(int assetId, const QString& name);
    bool setInvestmentAssetCategory(int assetId, const QString& category);
    // Links an asset to an asset of the market data source, or removes its
    // link (an empty symbol). The operations of the asset do not change. The
    // online prices of the link before are removed.
    bool setInvestmentAssetMarketLink(int assetId, const Data::MarketLink& link);
    // Where the companies of an asset are, what they do and the currency that
    // its value depends on, for several assets (asset id → profile) in one SQL
    // transaction. Refused for a value that is not a key of
    // models/AssetProfile.h.
    bool setAssetProfiles(const QHash<int, Data::AssetProfile>& profiles);
    // Replaces the online prices of an asset (schema step 15), in one SQL
    // transaction. Refused when the asset is not linked to `symbol` any more:
    // the prices of a source arrive later than the request.
    bool setAssetOnlinePrices(int assetId, const QString& symbol, const QVector<Data::DatedPrice>& prices);

    // ── Asset categories (schema step 13) ─────────────────────────────────────
    // The assets store the name as text: a rename changes the assets of that
    // category, and a removal leaves them with no category, in the same SQL
    // transaction.
    // The goals of the Forecast page (schema step 17). Refused when the goal is
    // not valid (Data::isValidGoal()), or when a goal of this kind already has
    // this year.
    [[nodiscard]] QVector<Data::InvestmentGoal> loadInvestmentGoals() const;
    int addInvestmentGoal(const Data::InvestmentGoal& goal); // the new id, or -1
    bool updateInvestmentGoal(const Data::InvestmentGoal& goal);
    bool removeInvestmentGoal(int goalId);

    // ── Projects ─────────────────────
    // A project with its lines, loans and accounts. A save adds it (id -1) or
    // replaces it, in one transaction. It refuses a project that is not valid
    // (Data::isValidProject()).
    [[nodiscard]] QVector<Data::Project> loadProjects() const;
    int saveProject(const Data::Project& project); // the id, or -1
    bool removeProject(int projectId);
    [[nodiscard]] QVector<Data::AssetCategory> loadAssetCategories() const;
    int  addAssetCategory(const QString& name);
    bool renameAssetCategory(int categoryId, const QString& newName);
    bool removeAssetCategory(int categoryId);
    // Removes the asset and its operations (one SQL transaction).
    bool removeInvestmentAsset(int assetId);
    // Adds a buy or a sell. Returns the new id, or -1.
    int  addAssetTrade(const Data::AssetOperation& trade);
    // The price of one unit of each asset on `date` (asset id → price), in
    // one SQL transaction. A price of the same asset and date is replaced.
    bool setAssetPrices(const QDate& date, const QHash<int, double>& prices);
    // Removes one operation. A buy is refused when a later sell would then
    // sell more units than the asset has. The transaction of its internal
    // transfer becomes not decided again.
    bool removeAssetOperation(int operationId);
    // Changes one operation (its date, kind, quantity, unit price, fees). A buy
    // stays a buy or becomes a sell, and the reverse; a price stays a price.
    // Refused when a sell would then sell more units than the asset has.
    bool updateAssetOperation(const Data::AssetOperation& operation);
    // The bulk import of the history of an account (import/AssetHistoryImport.h):
    // one SQL transaction for every row, all or nothing. A row whose asset
    // (same name, case ignored) is not in the account creates the asset, with
    // `category` (an asset category that does not exist yet is added). A
    // price replaces the price of the same asset and date. Refused, before
    // any write, for an account that is not an investment account, a value
    // that is not valid, and a sell of more units than the asset has.
    // `newAssets`, when not null, receives the number of assets created.
    struct ImportedAssetOperation {
        QString assetName;
        QString category;
        Data::AssetOperation operation; // assetId is ignored
    };
    bool importAssetOperations(int accountId, const QVector<ImportedAssetOperation>& rows, int* newAssets = nullptr);

    // ── Default data (#37) ─────────────────────────────────────────────────────
    // The controllers write their default data the first time that a database
    // is used, and the settings table records it, so that an empty table is
    // not taken for a first run: after "Reset Database", the lists stay empty,
    // across restarts too.
    enum class Defaults : std::uint8_t { Categories, Accounts, AssetCategories };
    [[nodiscard]] bool defaultsWritten(Defaults set) const;
    // Runs `write` (the add*() calls of the defaults of `set`; false when one
    // fails) and records the defaults as written, in one SQL transaction. If a
    // write fails, nothing is written or recorded, and the next start tries
    // again. Returns false then (lastError() tells why).
    bool writeDefaults(Defaults set, const std::function<bool()>& write);

    // ── Whole-database reset ────────
    // Drops every table this app owns and recreates them empty, in one
    // transaction. Intended for DatabaseManagementController — lets the
    // developer/user wipe the SQLite file back to a blank slate without
    // deleting the file itself (useful whenever the schema changes during
    // development, and as a user-facing "start over" action). The settings
    // table stays, and records that the defaults were written: the
    // controllers do not write them again (#37).
    bool resetAll();

    // ── Category resets (Database management) ──────────────────────────────────
    // Replaces every category and subcategory with `categories` (empty: no
    // category at all), in one SQL transaction. A transaction keeps its
    // category when a category of that name is in the new list (and its
    // subcategory when that category has it); else it has none. A category
    // rule whose category is not in the new list is removed. Counts in
    // `stats` for the status message.
    struct CategoryResetStats {
        int uncategorizedTransactions = 0;
        int removedRules = 0;
    };
    bool replaceCategories(const QVector<Data::DefaultCategory>& categories, CategoryResetStats& stats);

    // ── Upgrade to the shorter default categories (Categories page) ───────────
    // See models/CategoryUpgrade.h. The preview changes nothing.
    struct CategoryUpgradeMove {
        Data::CategoryPair from;
        Data::CategoryPair to;
        int transactions = 0;
    };
    struct CategoryUpgradePlan {
        // The pairs of the list, the transactions and the rules that change,
        // the ones with the most transactions first.
        QVector<CategoryUpgradeMove> moves;
        // The transactions that are not decided yet and whose subcategory is
        // an internal transfer after the upgrade.
        int undecidedTransfers = 0;
        // False when the database has no old default (Data::isOldDefault()):
        // there is nothing to upgrade.
        bool available = false;
    };
    [[nodiscard]] CategoryUpgradePlan categoryUpgradePlan() const;
    // Replaces the list, and moves the transactions and the category rules, in
    // one SQL transaction. `markTransfers`: the undecidedTransfers of the plan
    // become internal transfers. The user's "not a transfer" stays.
    bool upgradeCategories(bool markTransfers);

    // ── Account type and account category resets (Database management, #239) ──
    // Replace every account type (or account category) with `types` (or
    // `categories`; empty: none at all), in one SQL transaction. An account
    // keeps its type (or category) when that name is in the new list; else it
    // has none. `clearedAccounts`: the number of accounts that changed.
    bool replaceAccountTypes(const QStringList& types, int& clearedAccounts);
    bool replaceAccountCategories(const QVector<Data::DefaultAccountCategory>& categories, int& clearedAccounts);

    // ── Copy of another database (the Test app, #130) ──────────────────────────
    // Replaces the open database with a copy of the database at `sourcePath`
    // (the database of the prod app, for "Copy my prod database"), then opens
    // the copy. open() upgrades it when its schema is older, with its backup
    // copy and its upgradeReport(), as at a start of a new version.
    //   - The source is opened read-only, and VACUUM INTO makes a consistent
    //     copy, also while the prod app writes to it. SQLite can leave the
    //     -wal and -shm files of the source next to it; the prod app removes
    //     them when it closes.
    //   - The open database is kept: renamed to <name>.before-copy-<date>.db,
    //     in `keptPath`.
    //   - A source with a newer schema, or that cannot be copied, is refused
    //     before any change. A copy that cannot be opened (a failed upgrade)
    //     is kept as <name>.copy-failed-<date>.db, and the database from
    //     before comes back.
    // Returns false on failure, with the cause in lastError().
    // `keptTag`: the tag in the name of the kept file.
    bool replaceWithCopyOf(const QString& sourcePath, QString& keptPath,
                           const QString& keptTag = QStringLiteral("before-copy"));

    // ── Sync between two computers (src/sync/SyncFile.h) ──────────────────────
    // A consistent copy of the open database in `path` (VACUUM INTO), a file
    // that does not exist yet.
    bool copyTo(const QString& path);
    // A SHA-256 (hexadecimal) of the rows of every table: two databases with
    // the same data have the same digest. Without the settings, and without
    // the online prices: the app downloads those by itself, so they are not a
    // change of the user. A schema step that adds empty columns or tables does
    // not change the digest; one that changes rows does. Empty on failure.
    [[nodiscard]] QByteArray contentDigest() const;
    // The digests that these data had at each export and import, oldest
    // first, the last kMaxSyncHistory ones. They are in the settings table, so
    // they travel with the data.
    static constexpr int kMaxSyncHistory = 100;
    [[nodiscard]] QByteArrayList syncHistory() const;
    // Adds the current digest at the end of the history (once).
    bool recordSync();

private:
    static constexpr const char* kConnection = "finance_dashboard";

    Database();

    // open() without the close() on failure.
    bool openFile(const QString& path);
    // Sets m_openError and m_lastError, logs, returns false.
    bool failOpen(OpenError error, const QString& message);
    // A copy of the open file next to it (VACUUM INTO), before an upgrade.
    bool backUp(const QString& path, QString& backupPath);
    // For replaceWithCopyOf(): a copy of `sourcePath`, opened read-only, in
    // `copyPath` (VACUUM INTO). Refuses a source with a newer schema.
    bool copyReadOnly(const QString& sourcePath, const QString& copyPath);
    // For replaceWithCopyOf(): moves the file `source` to `target`; a
    // failure is logged and set in m_lastError.
    bool moveFile(const QString& source, const QString& target);
    // createTable() of every table class: the base schema (version 0).
    bool createBaseTables();
    // What the migration steps did, for the upgrade report.
    struct UpgradeStats {
        bool droppedAccountNumbers = false; // step 1 removed iban / bic / number
        int  removedDuplicates = 0;         // step 2
        int  removedWithOtherValues = 0;    // of those: another category, label, date…
        int  reusedReferences = 0;          // of those: same bank reference, another operation date
        int  roundedRows = 0;               // step 4: rows with an amount rounded to the cent
        int  removedHashLinks = 0;          // step 5: links of a hash to another account
        int  rewrittenRules = 0;            // step 6: a new pattern
        int  removedGenericRules = 0;       // step 6: the pattern had only generic words
        int  mergedRules = 0;               // step 6: a newer rule has the same pattern and category
        int  conflictingRules = 0;          // step 6: one pattern, different categories: removed
        int  cleanedRows = 0;               // step 7: rows with a bank identifier removed
        int  removedAccountHashes = 0;      // step 7: the 64-character hashes of the IBAN
        int  removedIdentifierRules = 0;    // step 7: category rules whose pattern held an identifier
        int  removedSnapshotRows = 0;       // step 10: rows of the removed snapshots / asset_entries tables
    };
    // The iban / bic / number columns that the accounts table still has.
    [[nodiscard]] QStringList accountNumberColumns() const;
    // Empties those columns in the copy that backUp() made, and compacts it,
    // so that the copy keeps no account number (maintainer decision).
    bool clearAccountNumbersInCopy(const QString& backupPath, const QStringList& columns);
    // The migration steps from `from` + 1 up to kSchemaVersion, then
    // PRAGMA user_version. Runs in the caller's SQL transaction, so that the
    // file is either at kSchemaVersion or unchanged.
    bool upgrade(int from, UpgradeStats& stats);
    bool migrateTo1(UpgradeStats& stats); // accounts: drop iban / bic / number
    bool migrateTo2(UpgradeStats& stats); // transactions: fingerprint + UNIQUE index
    bool migrateTo3();                    // settings table, with the defaults already written
    bool migrateTo4(UpgradeStats& stats); // amounts rounded to the cent (#33)
    // Step 4 for one table: rounds `columns` (REAL amounts) of each row to the
    // cent, and counts the rows that changed.
    bool roundAmountsToCents(const QString& table, const QStringList& columns, int& changedRows);
    bool migrateTo5(UpgradeStats& stats); // account hashes: lower case, one account each (#47)
    bool migrateTo6(UpgradeStats& stats); // category rules: the label keys of #40 and #55
    bool migrateTo7(UpgradeStats& stats); // privacy: no bank identifier, one-byte account tags (#203, #204)
    bool migrateTo8(UpgradeStats& stats); // accounts.in_net_worth (#206)
    bool migrateTo9(UpgradeStats& stats); // transactions.transfer_id (#207)
    bool migrateTo10(UpgradeStats& stats); // the snapshots and asset_entries tables are removed (#112)
    bool migrateTo11();                    // investment_assets and asset_operations
    bool migrateTo12();                    // accounts.kind: the fixed kind of each account
    bool migrateTo13();                    // asset_categories, investment_assets.category
    bool migrateTo14();                    // investment_assets.market_*
    bool migrateTo15();                    // asset_online_prices
    bool migrateTo16();                    // investment_assets.region, sector, risk_currency
    bool migrateTo17();                    // investment_goals
    bool migrateTo18();                    // asset_operations.transfer_id, transfer_refusals,
                                           // transactions.round_up
    bool migrateTo19();                    // regular_operations
    bool migrateTo20();                    // subcategories.is_transfer
    bool migrateTo21();                    // savings_rates, accounts.ceiling_cents
    bool migrateTo22();                    // the tables of the projects
    bool migrateTo23();                    // the income of a project
    bool migrateTo24();                    // the script of a project
    bool migrateTo25();                    // account_types.color, accounts.position
    // The clean-up of step 7 on `db` (the database, or the copy made before
    // the upgrade): see migrateTo7(). `error` gets the SQLite message.
    static bool removeBankIdentifiers(QSqlDatabase& db, UpgradeStats& stats, QString& error);
    // Runs removeBankIdentifiers() on the copy that backUp() made, on its own
    // connection, then compacts it: the copy keeps no identifier either.
    bool removeBankIdentifiersInCopy(const QString& backupPath);
    // Removes the fingerprint from before #50 (logged when it was on
    // another account than `accountId`). Inside the caller's transaction.
    bool removeLegacyHash(int accountId, const QString& legacyHash);
    // linkAccountHash() without its checks of the connection: also used by
    // saveImport(), inside its SQL transaction.
    // The two strings are a hash and a literal source, as in
    // AccountHashesTable::insert().
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    bool linkHashTo(int accountId, const QString& hash, const QString& source);
    // Records in the settings table that the defaults of `set` are written.
    // In the SQL transaction of writeDefaults() or resetAll().
    bool recordDefaults(Defaults set);
    [[nodiscard]] QStringList columnsOf(const QString& table) const;
    // Why a transaction typed by hand is refused, or an empty text.
    [[nodiscard]] static QString manualRowError(const Data::Transaction& tx);
    // The balance of an account with no checkpoint starts from its first row
    // (its balance_after minus its amount, NetWorthCalc). After a change of
    // the rows, the first one gets the balance_after that gives
    // `openingCents` again.
    bool keepOpening(int accountId, qint64 openingCents);
    // Runs `steps` in one SQL transaction: commit when they return true, roll
    // back otherwise. `what` names the operation in m_lastError and the log;
    // the message keeps what a failed step put in m_lastError. A BEGIN or a
    // COMMIT that fails makes it fail too (#49): inside an open transaction,
    // BEGIN fails, as SQLite has no nested transactions.
    bool inTransaction(const QString& what, const std::function<bool()>& steps);
    // Deletes every category and subcategory, then writes `categories`. The
    // caller has a transaction open.
    bool writeCategoryList(const QVector<Data::DefaultCategory>& categories);

    QSqlDatabase            m_db;
    QString                 m_lastError;
    QString                 m_upgradeReport;
    OpenError               m_openError = OpenError::None;
    CategoriesTable         m_categoriesTable;
    SubcategoriesTable      m_subcategoriesTable;
    AccountsTable           m_accountsTable;
    AccountHashesTable      m_accountHashesTable;
    AccountCategoriesTable  m_accountCategoriesTable;
    AccountTypesTable       m_accountTypesTable;
    TransactionsTable       m_transactionsTable;
    AccountBalanceCheckpointsTable m_balanceCheckpointsTable;
    CategoryRulesTable      m_categoryRulesTable;
    SettingsTable           m_settingsTable;
    InvestmentAssetsTable   m_investmentAssetsTable;
    AssetCategoriesTable    m_assetCategoriesTable;
    AssetOperationsTable    m_assetOperationsTable;
    AssetOnlinePricesTable  m_assetOnlinePricesTable;
    InvestmentGoalsTable    m_investmentGoalsTable;
    RegularOperationsTable  m_regularOperationsTable;
    TransferRefusalsTable   m_transferRefusalsTable;
    SavingsRatesTable       m_savingsRatesTable;
    ProjectsTable           m_projectsTable;
};

#endif // FINANCEDASHBOARD_DB_DATABASE_H