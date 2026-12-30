// db_migration_test — schema versioning and the migration steps (#20, #18).
//
// Builds databases with a second QSqlDatabase connection, the way an older
// version of the app left them, then opens them with the real Database:
//
//   - a new file gets the latest schema, without a backup or a report;
//   - an old file (user_version 0, accounts with iban / bic / number, the
//     same statement rows saved twice) is upgraded: a backup copy first, the
//     legacy columns dropped (and their values gone from both files), the
//     duplicates removed (the copy with a category stays, then the one with
//     a subcategory, then the oldest; a bank reference and an amount make the
//     identity of a row), fingerprints and the UNIQUE index added, a report;
//   - an upgraded file is not upgraded again;
//   - a file from a newer version of the app is refused, and closed;
//   - a file that is not a database is refused with SQLite's message;
//   - a failed upgrade leaves the file as it was (one SQL transaction for
//     every step), closes it, and leaves no backup copy;
//   - the backup copy is taken before any change to the file;
//   - the accounts rebuild keeps the AUTOINCREMENT counter;
//   - resetAll() keeps the latest schema;
//   - step 3 adds the settings table: an old file with accounts records that
//     the account defaults were written, a new file records nothing, and
//     resetAll() records both (#37);
//   - a file from v0.2.1 (schema version 2) gets only step 3: with data, its
//     defaults count as written; emptied by a reset, it records nothing (#37);
//   - step 4 rounds the stored amounts to the cent, keeps the fingerprints
//     and says how many rows changed; the backup copy keeps the old values
//     (#33);
//   - step 5 keeps the most recent link of each account hash, in lower
//     case, makes the hash UNIQUE, and says how many links to another
//     account it removed; a new file and a reset get the UNIQUE index, and
//     an open does not add the old index again (#47);
//   - step 6 normalizes the patterns of the category rules again: a pattern
//     with only generic words goes, two that become one keep the newer rule,
//     and the others are rewritten; the report counts them (#40, #55);
//   - step 11 adds the tables of the investment assets, and keeps the data.
//   - step 13 adds asset_categories and investment_assets.category.
//   - step 14 adds the online link of the investment assets, and keeps them.
//   - step 15 adds the table of the online prices, and keeps the links.
//   - step 20 adds subcategories.is_transfer, and links no subcategory.
//   - step 21 adds savings_rates and accounts.ceiling_cents (NULL: the legal ceiling).
//   - step 22 adds the four tables of the projects.
//   - step 23 adds projects.income_cents (NULL: the income of the app).
//   - step 25 adds account_types.color and accounts.position, and changes no data.
//   - step 12 gives each account its kind (accounts.kind), from its old names
//     or its assets.

#include "db/Database.h"
#include "db/tables/TransactionsTable.h"
#include "models/Account.h"

#include <QDir>
#include <QHash>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <array>
#include <memory>

namespace {

constexpr const char* kFixture = "fixture";

// The transactions table as createTable() makes it (the base schema).
constexpr const char* kTransactionsV0 =
    "CREATE TABLE transactions ("
    "  id                INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  account_id        INTEGER NOT NULL,"
    "  confirmation_date TEXT    NOT NULL DEFAULT '',"
    "  operation_date    TEXT    NOT NULL DEFAULT '',"
    "  name              TEXT    NOT NULL DEFAULT '',"
    "  description       TEXT    NOT NULL DEFAULT '',"
    "  debit             REAL    NOT NULL DEFAULT 0,"
    "  credit            REAL    NOT NULL DEFAULT 0,"
    "  balance_after     REAL    NOT NULL DEFAULT 0,"
    "  category          TEXT    NOT NULL DEFAULT '',"
    "  subcategory       TEXT    NOT NULL DEFAULT '',"
    "  source_template   TEXT    NOT NULL DEFAULT ''"
    ");";

// The accounts table with the columns that v0.2.0 decided not to store.
constexpr const char* kAccountsLegacy =
    "CREATE TABLE accounts ("
    "  id       INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  name     TEXT    NOT NULL UNIQUE,"
    "  type     TEXT    NOT NULL DEFAULT '',"
    "  category TEXT    NOT NULL DEFAULT '',"
    "  currency TEXT    NOT NULL DEFAULT 'EUR',"
    "  notes    TEXT    NOT NULL DEFAULT '',"
    "  iban     TEXT    NOT NULL DEFAULT '',"
    "  bic      TEXT    NOT NULL DEFAULT '',"
    "  number   TEXT    NOT NULL DEFAULT ''"
    ");";

// A transactions table from an old version: no `name` column yet.
constexpr const char* kTransactionsWithoutName =
    "CREATE TABLE transactions ("
    "  id                INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  account_id        INTEGER NOT NULL,"
    "  confirmation_date TEXT    NOT NULL DEFAULT '',"
    "  operation_date    TEXT    NOT NULL DEFAULT '',"
    "  description       TEXT    NOT NULL DEFAULT '',"
    "  debit             REAL    NOT NULL DEFAULT 0,"
    "  credit            REAL    NOT NULL DEFAULT 0,"
    "  balance_after     REAL    NOT NULL DEFAULT 0,"
    "  category          TEXT    NOT NULL DEFAULT '',"
    "  subcategory       TEXT    NOT NULL DEFAULT '',"
    "  source_template   TEXT    NOT NULL DEFAULT ''"
    ");";

// A damaged transactions table: no `description`, so that migration step 2
// fails after step 1 has rebuilt the accounts table.
constexpr const char* kTransactionsWithoutDescription =
    "CREATE TABLE transactions ("
    "  id                INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  account_id        INTEGER NOT NULL,"
    "  confirmation_date TEXT    NOT NULL DEFAULT '',"
    "  operation_date    TEXT    NOT NULL DEFAULT '',"
    "  debit             REAL    NOT NULL DEFAULT 0,"
    "  credit            REAL    NOT NULL DEFAULT 0,"
    "  balance_after     REAL    NOT NULL DEFAULT 0"
    ");";

} // namespace

class DbMigrationTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void newDatabaseGetsTheLatestSchema();
    void oldDatabaseIsUpgraded();
    void upgradedDatabaseIsNotUpgradedAgain();
    void newerSchemaIsRefused();
    void corruptFileIsRefused();
    void failedUpgradeChangesNothing();
    void backupIsTakenBeforeAnyChange();
    void accountCounterIsKept();
    void resetKeepsTheLatestSchema();
    void version2DatabaseIsUpgraded();
    void version3AmountsAreRoundedToTheCent();
    void version4HashesAreRemoved();
    void version6BankIdentifiersAreRemoved();
    void version5RulesAreNormalizedAgain();
    void version9SnapshotTablesAreRemoved();
    void version10InvestmentTablesAreAdded();
    void version11AccountsGetTheirKind();
    void version12AssetCategoriesAreAdded();
    void version13AssetsHaveNoOnlineLink();
    void version15GetsTheAssetProfile();
    void version16GetsTheGoals();
    void version17GetsTheLinksOfTheTrades();
    void version18GetsTheRegularOperations();
    void version19GetsTheTransferSubcategories();
    void version20GetsTheSavingsRates();
    void version21GetsTheProjects();
    void version22KeepsItsProjects();
    void version24GetsTheColorsAndTheOrder();
    void version14OnlinePricesAreAdded();

private:
    // Runs SQL on `path` through its own connection, then closes it.
    static void execOn(const QString& path, const QStringList& statements);
    static int countOn(const QString& path, const QString& sql);
    void createOldDatabase(const QString& path);
    [[nodiscard]] QStringList backups() const;
    [[nodiscard]] static int count(const QString& sql);
    [[nodiscard]] static QStringList columns(const QString& table);
    // Fails when a message of the app since init() holds one of `values`
    // (with the same case).
    static void logHasNo(const QStringList& values);

    std::unique_ptr<QTemporaryDir> m_dir;
    QtMessageHandler m_previousHandler = nullptr;
};

namespace {
// The messages of the app during a test (#205).
QStringList& capturedLog()
{
    static QStringList log;
    return log;
}
QtMessageHandler& forwardHandler()
{
    static QtMessageHandler handler = nullptr;
    return handler;
}
void captureMessage(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    capturedLog().append(message);
    if (forwardHandler() != nullptr) {
        forwardHandler()(type, context, message);
    }
}
} // namespace

void DbMigrationTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    capturedLog().clear();
    m_previousHandler = qInstallMessageHandler(captureMessage);
    forwardHandler() = m_previousHandler;
}

void DbMigrationTest::logHasNo(const QStringList& values)
{
    for (const QString& message : capturedLog()) {
        for (const QString& value : values) {
            QVERIFY2(!message.contains(value),
                     qPrintable(QStringLiteral("\"%1\" in the log: %2").arg(value, message)));
        }
    }
}

void DbMigrationTest::cleanup()
{
    qInstallMessageHandler(m_previousHandler);
    forwardHandler() = nullptr;
    Database::instance().close();
    m_dir.reset();
}

void DbMigrationTest::execOn(const QString& path, const QStringList& statements)
{
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QLatin1String(kFixture));
        db.setDatabaseName(path);
        QVERIFY2(db.open(), qPrintable(db.lastError().text()));
        QSqlQuery query(db);
        for (const QString& sql : statements) {
            QVERIFY2(query.exec(sql), qPrintable(sql + QStringLiteral(" — ") + query.lastError().text()));
        }
        query.finish();
        db.close();
    }
    QSqlDatabase::removeDatabase(QLatin1String(kFixture));
}

int DbMigrationTest::countOn(const QString& path, const QString& sql)
{
    int result = -1;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QLatin1String(kFixture));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(sql) && query.next()) {
                result = query.value(0).toInt();
            }
            query.finish();
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(QLatin1String(kFixture));
    return result;
}

void DbMigrationTest::createOldDatabase(const QString& path)
{
    execOn(path, {
        QString::fromLatin1(kAccountsLegacy),
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes, iban, bic, number) VALUES"
                       " ('Checking', 'CCP', 'Day-to-day', 'EUR', 'main', 'FR7630006000011234567890189',"
                       "  'PSSTFRPP', '00012345678'),"
                       " ('Savings', 'Livret A', 'Savings', 'EUR', '', '', '', '');"),
        QString::fromLatin1(kTransactionsV0),
        // Account 1, ids 1–4: row A twice (a re-import; the first copy has
        // the category), row B, and B' (same as B but another balance, so not
        // a duplicate). Account 2, id 5: the content of row A, which is not a
        // duplicate in another account. Account 1 again, ids 6–10: row C twice
        // (only the second copy has a category), row D twice with the same
        // bank reference and amount but another confirmation date and balance
        // (a later export), and an exact copy of row B.
        QStringLiteral("INSERT INTO transactions (account_id, confirmation_date, operation_date, name,"
                       " description, debit, credit, balance_after, category, subcategory) VALUES"
                       " (1, '2026-03-02', '2026-03-02', 'CARREFOUR', 'Card payment: CARREFOUR ref A1', 20.0, 0, 480.0, 'Groceries', ''),"
                       " (1, '2026-03-02', '2026-03-02', 'CARREFOUR', 'Card payment: CARREFOUR ref A1', 20.0, 0, 480.0, '', ''),"
                       " (1, '2026-03-05', '2026-03-05', 'SNCF', 'Card payment: SNCF ref A2', 30.0, 0, 450.0, '', ''),"
                       " (1, '2026-03-05', '2026-03-05', 'SNCF', 'Card payment: SNCF ref A2', 30.0, 0, 451.0, '', ''),"
                       " (2, '2026-03-02', '2026-03-02', 'CARREFOUR', 'Card payment: CARREFOUR ref A1', 20.0, 0, 480.0, '', ''),"
                       " (1, '2026-03-07', '2026-03-07', 'BAKERY', 'Card payment: BAKERY ref A5', 5.0, 0, 445.0, '', ''),"
                       " (1, '2026-03-07', '2026-03-07', 'BAKERY', 'Card payment: BAKERY ref A5', 5.0, 0, 445.0, 'Food', 'Bakery'),"
                       " (1, '2026-03-10', '2026-03-09', 'CINEMA', 'Card payment 1234: CINEMA Internal ref.: R9', 12.0, 0, 433.0, '', ''),"
                       " (1, '2026-03-11', '2026-03-09', 'CINEMA', 'Card payment 1234: CINEMA Internal ref.: R9', 12.0, 0, 421.0, '', ''),"
                       " (1, '2026-03-05', '2026-03-05', 'SNCF', 'Card payment: SNCF ref A2', 30.0, 0, 450.0, '', ''),"
                       // Ids 11–13: three monthly rent transfers. The sender's
                       // label looks like a reference; each has its own bank
                       // reference at the end, so none is a duplicate.
                       " (1, '2026-01-05', '2026-01-05', 'LANDLORD', 'Transfer to LANDLORD Rent internal ref: APT12 Internal ref.: K1', 950.0, 0, 2050.0, '', ''),"
                       " (1, '2026-02-05', '2026-02-05', 'LANDLORD', 'Transfer to LANDLORD Rent internal ref: APT12 Internal ref.: K2', 950.0, 0, 1100.0, '', ''),"
                       " (1, '2026-03-05', '2026-03-05', 'LANDLORD', 'Transfer to LANDLORD Rent internal ref: APT12 Internal ref.: K3', 950.0, 0, 150.0, '', ''),"
                       // Ids 14–15: the same bank reference and amount on two
                       // operation dates (a reused reference, issue #126).
                       " (1, '2026-02-10', '2026-02-10', 'POWER', 'Direct debit: POWER Internal ref.: M1', 60.0, 0, 1040.0, '', ''),"
                       " (1, '2026-03-10', '2026-03-10', 'POWER', 'Direct debit: POWER Internal ref.: M1', 60.0, 0, 90.0, '', '');"),
    });
}

QStringList DbMigrationTest::backups() const
{
    return QDir(m_dir->path()).entryList({QStringLiteral("*.backup-*")}, QDir::Files);
}

int DbMigrationTest::count(const QString& sql)
{
    QSqlQuery query(Database::instance().sqlDatabase());
    if (!query.exec(sql) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

QStringList DbMigrationTest::columns(const QString& table)
{
    QStringList result;
    QSqlQuery query(Database::instance().sqlDatabase());
    if (query.exec(QStringLiteral("PRAGMA table_info(%1);").arg(table))) {
        while (query.next()) {
            result.append(query.value(1).toString());
        }
    }
    return result;
}

void DbMigrationTest::newDatabaseGetsTheLatestSchema()
{
    Database& db = Database::instance();
    QVERIFY2(db.open(m_dir->filePath(QStringLiteral("new.db"))), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(db.upgradeReport().isEmpty());
    QVERIFY(backups().isEmpty());
    QVERIFY(columns(QStringLiteral("transactions")).contains(QStringLiteral("fingerprint")));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'index'"
                                  " AND name = 'idx_transactions_fingerprint';")), 1);
    // Step 3: the settings table, with no record. The first run writes the
    // defaults.
    QVERIFY(columns(QStringLiteral("settings")).contains(QStringLiteral("value")));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM settings;")), 0);
    QVERIFY(!db.defaultsWritten(Database::Defaults::Categories));
    QVERIFY(!db.defaultsWritten(Database::Defaults::Accounts));
}

void DbMigrationTest::oldDatabaseIsUpgraded()
{
    const QString path = m_dir->filePath(QStringLiteral("old.db"));
    createOldDatabase(path);
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    // The log gives ids, not statement data or account names (#205).
    logHasNo({QStringLiteral("CARREFOUR"), QStringLiteral("SNCF"), QStringLiteral("BAKERY"), QStringLiteral("CINEMA"),
              QStringLiteral("LANDLORD"), QStringLiteral("POWER"), QStringLiteral("Checking"),
              QStringLiteral("Savings"), QStringLiteral("FR7630006000011234567890189")});
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);

    // Accounts: legacy columns gone, rows and ids kept.
    const QStringList accountColumns = columns(QStringLiteral("accounts"));
    QVERIFY(!accountColumns.contains(QStringLiteral("iban")));
    QVERIFY(!accountColumns.contains(QStringLiteral("bic")));
    QVERIFY(!accountColumns.contains(QStringLiteral("number")));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM accounts;")), 2);
    // #206: every account of an old file is in the net worth.
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM accounts WHERE in_net_worth = 1;")), 2);
    // #207: no row of an old file is a transfer yet.
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE transfer_id <> 0;")), 0);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM accounts WHERE id = 1 AND name = 'Checking'"
                                  " AND type = 'CCP' AND currency = 'EUR' AND notes = 'main';")), 1);

    // Transactions: 5 duplicates removed (ids 2, 6, 9, 10, 15). Of each row,
    // the copy with a category stays (ids 1 and 7), else the oldest (ids 3,
    // 8, 14). The three rent transfers stay.
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE account_id = 1;")), 9);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE account_id = 2;")), 1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE id IN (1, 3, 4, 5, 7, 8, 11, 12, 13, 14);")), 10);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE id = 1 AND category = 'Groceries';")), 1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE id = 7 AND category = 'Food'"
                                  " AND subcategory = 'Bakery';")), 1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions WHERE fingerprint = '';")), 0);

    const QString report = db.upgradeReport();
    QVERIFY2(report.contains(QStringLiteral("from schema version 0 to %1").arg(Database::kSchemaVersion)),
             qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("5 duplicate transaction")), qPrintable(report));
    // Ids 2, 6, 9 and 15 differ from the copy that stays; id 10 is an exact
    // copy. Id 15 has the reference of id 14 with another operation date.
    QVERIFY2(report.contains(QStringLiteral("4 of the removed copies had another")), qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("Warning: 1 of the removed copies")), qPrintable(report));
    QVERIFY2(report.contains(QLatin1String(TransactionsTable::kReusedReferenceIssueUrl)), qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("IBAN, BIC and account numbers were removed")), qPrintable(report));
    // Step 3: the file has accounts, so their defaults count as written; it has
    // no category, so the default categories come on the next start.
    QVERIFY(db.defaultsWritten(Database::Defaults::Accounts));
    QVERIFY(!db.defaultsWritten(Database::Defaults::Categories));

    // The backup is the database as it was before the upgrade.
    const QStringList copies = backups();
    QCOMPARE(copies.size(), qsizetype(1));
    QVERIFY2(db.upgradeReport().contains(copies.first()), qPrintable(db.upgradeReport()));
    const QString backup = m_dir->filePath(copies.first());
    QCOMPARE(countOn(backup, QStringLiteral("PRAGMA user_version;")), 0);
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM transactions;")), 15);
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM accounts;")), 2);
    // No account number in the copy, and none left in either file.
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM accounts"
                                            " WHERE iban != '' OR bic != '' OR number != '';")), 0);
    for (const QString& file : {backup, path, path + QStringLiteral("-wal")}) {
        QFile bytes(file);
        if (!bytes.exists()) {
            continue;
        }
        QVERIFY(bytes.open(QIODevice::ReadOnly));
        const QByteArray content = bytes.readAll();
        QVERIFY2(!content.contains("FR7630006000011234567890189"), qPrintable(file));
        QVERIFY2(!content.contains("PSSTFRPP"), qPrintable(file));
        QVERIFY2(!content.contains("00012345678"), qPrintable(file));
    }
}

void DbMigrationTest::upgradedDatabaseIsNotUpgradedAgain()
{
    const QString path = m_dir->filePath(QStringLiteral("old.db"));
    createOldDatabase(path);
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(db.upgradeReport().isEmpty());
    QCOMPARE(backups().size(), qsizetype(1));
}

void DbMigrationTest::newerSchemaIsRefused()
{
    const QString path = m_dir->filePath(QStringLiteral("newer.db"));
    execOn(path, {QString::fromLatin1(kTransactionsV0), QStringLiteral("PRAGMA user_version = 99;")});
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY(!db.open(path));
    QVERIFY2(db.lastError().contains(QStringLiteral("schema version 99")), qPrintable(db.lastError()));
    QCOMPARE(db.openError(), Database::OpenError::NewerSchema);
    // Closed: nothing can write to the file.
    QVERIFY(!db.isOpen());
    QCOMPARE(db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(), QStringLiteral("EUR"),
                           QString()),
             -1);
    // Left as it was: same version, no table added.
    QCOMPARE(countOn(path, QStringLiteral("PRAGMA user_version;")), 99);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table'"
                                          " AND name != 'sqlite_sequence';")),
             1);
    QVERIFY(backups().isEmpty());
}

void DbMigrationTest::corruptFileIsRefused()
{
    const QString path = m_dir->filePath(QStringLiteral("corrupt.db"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray(8192, 'x'));
    file.close();

    Database& db = Database::instance();
    QVERIFY(!db.open(path));
    QCOMPARE(db.openError(), Database::OpenError::CannotOpen);
    QVERIFY2(db.lastError().contains(QStringLiteral("not a database")), qPrintable(db.lastError()));
    QVERIFY(!db.isOpen());
    QVERIFY(backups().isEmpty());
}

void DbMigrationTest::failedUpgradeChangesNothing()
{
    const QString path = m_dir->filePath(QStringLiteral("damaged.db"));
    execOn(path, {
        QString::fromLatin1(kAccountsLegacy),
        QStringLiteral("INSERT INTO accounts (name, iban) VALUES ('Checking', 'FR7630006000011234567890189');"),
        QString::fromLatin1(kTransactionsWithoutDescription),
        QStringLiteral("INSERT INTO transactions (account_id, debit) VALUES (1, 20.0);"),
    });
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY(!db.open(path));
    QCOMPARE(db.openError(), Database::OpenError::UpgradeFailed);
    QVERIFY2(db.lastError().contains(QStringLiteral("step 2")), qPrintable(db.lastError()));
    QVERIFY2(db.lastError().contains(QStringLiteral("not changed")), qPrintable(db.lastError()));
    QVERIFY(!db.isOpen());

    // Step 1 (the accounts rebuild) was rolled back with step 2, and so were
    // the base tables and the `name` column.
    QCOMPARE(countOn(path, QStringLiteral("PRAGMA user_version;")), 0);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM pragma_table_info('accounts') WHERE name = 'iban';")), 1);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM accounts WHERE iban != '';")), 1);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM pragma_table_info('transactions')"
                                          " WHERE name IN ('name', 'fingerprint');")),
             0);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE name = 'category_rules';")), 0);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM transactions;")), 1);
    // The file is unchanged, so the copy of this start was removed: a start
    // that fails again does not add one more.
    QVERIFY(backups().isEmpty());
    QVERIFY(!db.open(path));
    QVERIFY(backups().isEmpty());
}

void DbMigrationTest::backupIsTakenBeforeAnyChange()
{
    const QString path = m_dir->filePath(QStringLiteral("older.db"));
    execOn(path, {
        QString::fromLatin1(kAccountsLegacy),
        QStringLiteral("INSERT INTO accounts (name) VALUES ('Checking');"),
        QString::fromLatin1(kTransactionsWithoutName),
        QStringLiteral("INSERT INTO transactions (account_id, operation_date, description, debit)"
                       " VALUES (1, '2026-03-02', 'Card payment: CARREFOUR', 20.0);"),
    });
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QVERIFY(columns(QStringLiteral("transactions")).contains(QStringLiteral("name")));

    const QStringList copies = backups();
    QCOMPARE(copies.size(), qsizetype(1));
    const QString backup = m_dir->filePath(copies.first());
    // As the file was: no `name` column, no table that createTable() adds.
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM pragma_table_info('transactions') WHERE name = 'name';")), 0);
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE name = 'category_rules';")), 0);
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM transactions;")), 1);
}

void DbMigrationTest::accountCounterIsKept()
{
    const QString path = m_dir->filePath(QStringLiteral("deleted.db"));
    execOn(path, {
        QString::fromLatin1(kAccountsLegacy),
        QStringLiteral("INSERT INTO accounts (name) VALUES ('Checking'), ('Savings'), ('Closed');"),
        QStringLiteral("DELETE FROM accounts WHERE name = 'Closed';"), // id 3: counter 3, highest id 2
        QString::fromLatin1(kTransactionsV0),
    });
    QVERIFY(!QTest::currentTestFailed());

    Database& db = Database::instance();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(count(QStringLiteral("SELECT seq FROM sqlite_sequence WHERE name = 'accounts';")), 3);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM sqlite_sequence WHERE name = 'accounts_before_v1';")), 0);
    // The id of the deleted account is not given again.
    QCOMPARE(db.addAccount(QStringLiteral("New"), QStringLiteral("CCP"), QStringLiteral(""), QStringLiteral("EUR"),
                           QStringLiteral("")),
             4);
}

void DbMigrationTest::resetKeepsTheLatestSchema()
{
    Database& db = Database::instance();
    QVERIFY2(db.open(m_dir->filePath(QStringLiteral("reset.db"))), qPrintable(db.lastError()));
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(columns(QStringLiteral("transactions")).contains(QStringLiteral("fingerprint")));
    // After a reset, no default data comes back (#37).
    QVERIFY(db.defaultsWritten(Database::Defaults::Categories));
    QVERIFY(db.defaultsWritten(Database::Defaults::Accounts));
}

void DbMigrationTest::version2DatabaseIsUpgraded()
{
    // Two files as v0.2.1 left them: schema version 2, that is the latest
    // schema without the settings table. One has data, and "Reset Database"
    // of v0.2.1 emptied the other one.
    Database& db = Database::instance();
    const QString used = m_dir->filePath(QStringLiteral("used-v2.db"));
    const QString emptied = m_dir->filePath(QStringLiteral("emptied-v2.db"));
    for (const QString& path : {used, emptied}) {
        QVERIFY2(db.open(path), qPrintable(db.lastError()));
        db.close();
        execOn(path, {QStringLiteral("DROP TABLE settings;"), QStringLiteral("PRAGMA user_version = 2;")});
    }
    execOn(used, {
        QStringLiteral("INSERT INTO categories (name, color) VALUES ('Groceries', '#a6e3a1');"),
        QStringLiteral("INSERT INTO account_types (name) VALUES ('CCP');"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(used), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY2(db.upgradeReport().contains(QStringLiteral("from schema version 2 to %1").arg(Database::kSchemaVersion)),
             qPrintable(db.upgradeReport()));
    QCOMPARE(backups().size(), qsizetype(1));
    // It has data: its defaults count as written, and its data stays.
    QVERIFY(db.defaultsWritten(Database::Defaults::Categories));
    QVERIFY(db.defaultsWritten(Database::Defaults::Accounts));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM categories;")), 1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_types;")), 1);
    db.close();

    // Empty: step 3 cannot tell it from a new file, so it records nothing.
    // The defaults come one more time, at the first start after the upgrade
    // (the changelog says it).
    QVERIFY2(db.open(emptied), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(!db.defaultsWritten(Database::Defaults::Categories));
    QVERIFY(!db.defaultsWritten(Database::Defaults::Accounts));
}

void DbMigrationTest::version3AmountsAreRoundedToTheCent()
{
    // A file as the builds of v0.2.2 before #33 left it: schema version 3,
    // amounts with more than two decimals (a typed amount, a reconciliation
    // adjustment, a sum), and the fingerprints of the unrounded amounts.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v3.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    const QString typed = TransactionsTable::fingerprint(QStringLiteral("2026-03-02"), QStringLiteral("2026-03-02"),
                                                         12.344, 0.0, 487.656, QStringLiteral("Typed amount"));
    const QString adjustment = TransactionsTable::fingerprint(QStringLiteral("2026-03-31"), QStringLiteral("2026-03-31"),
                                                              0.0, 0.00999999999999995, 0.31,
                                                              QStringLiteral("Auto-added"));
    const QString exact = TransactionsTable::fingerprint(QStringLiteral("2026-03-05"), QStringLiteral("2026-03-05"),
                                                         5.0, 0.0, 482.66, QStringLiteral("Exact amount"));
    execOn(path, {
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes)"
                       " VALUES ('Checking', 'CCP', '', 'EUR', '');"),
        QStringLiteral("INSERT INTO transactions (account_id, confirmation_date, operation_date, name, description,"
                       " debit, credit, balance_after, fingerprint) VALUES"
                       " (1, '2026-03-02', '2026-03-02', 'SHOP', 'Typed amount', 12.344, 0, 487.656, '%1'),"
                       " (1, '2026-03-31', '2026-03-31', 'ADJUSTMENT', 'Auto-added', 0, 0.00999999999999995, 0.31, '%2'),"
                       " (1, '2026-03-05', '2026-03-05', 'BAKERY', 'Exact amount', 5, 0, 482.66, '%3');")
            .arg(typed, adjustment, exact),
        QStringLiteral("INSERT INTO account_balance_checkpoints (account_id, date, balance, note) VALUES"
                       " (1, '2026-03-01', 500.0000001, ''), (1, '2026-03-31', 0.31, '');"),
        QStringLiteral("PRAGMA user_version = 3;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    // Two transactions and one checkpoint changed.
    QVERIFY2(db.upgradeReport().contains(QStringLiteral("3 row(s) had an amount with more than two decimals")),
             qPrintable(db.upgradeReport()));

    // Exact comparisons: the stored doubles are the ones of whole cents.
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("SELECT debit, credit, balance_after, fingerprint FROM transactions ORDER BY id;")));
    const std::array<std::array<double, 3>, 3> expected = {{{12.34, 0.0, 487.66}, {0.0, 0.01, 0.31}, {5.0, 0.0, 482.66}}};
    const QStringList fingerprints = {typed, adjustment, exact};
    for (qsizetype row = 0; row < 3; ++row) {
        QVERIFY(query.next());
        const auto& amounts = expected.at(static_cast<size_t>(row));
        for (int column = 0; column < 3; ++column) {
            QVERIFY2(query.value(column).toDouble() == amounts.at(static_cast<size_t>(column)),
                     qPrintable(QStringLiteral("row %1, column %2: %3").arg(row).arg(column)
                                    .arg(query.value(column).toDouble(), 0, 'g', 17)));
        }
        // The fingerprint stays, and it is also the one of the rounded amounts.
        QCOMPARE(query.value(3).toString(), fingerprints.at(row));
    }
    QCOMPARE(TransactionsTable::fingerprint(QStringLiteral("2026-03-02"), QStringLiteral("2026-03-02"), 12.34, 0.0,
                                            487.66, QStringLiteral("Typed amount")),
             typed);
    QVERIFY(query.exec(QStringLiteral("SELECT balance FROM account_balance_checkpoints ORDER BY id;")));
    QVERIFY(query.next());
    QVERIFY(query.value(0).toDouble() == 500.0);
    QVERIFY(query.next());
    QVERIFY(query.value(0).toDouble() == 0.31);
    query.finish();
    db.close();

    // The copy from before the upgrade keeps the old values.
    QCOMPARE(backups().size(), qsizetype(1));
    const QString backup = m_dir->filePath(backups().first());
    QCOMPARE(countOn(backup, QStringLiteral("SELECT ROUND(debit * 1000) FROM transactions WHERE id = 1;")), 12344);
    QCOMPARE(countOn(backup, QStringLiteral("PRAGMA user_version;")), 3);
}

void DbMigrationTest::version4HashesAreRemoved()
{
    // A file at schema version 4: hashes in two cases, on two accounts, and a
    // value that is not a fingerprint. Step 5 makes them unique, then step 7
    // removes them all (#203: the 64-character fingerprints can be reversed).
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v4.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    const QString shared = QStringLiteral("ABCDEF0123456789").repeated(4);
    const QString own = QStringLiteral("0123456789abcdef").repeated(4);
    execOn(path, {
        QStringLiteral("DROP INDEX idx_account_hashes_hash;"),
        QStringLiteral("CREATE INDEX idx_account_hashes_hash ON account_hashes(hash);"),
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes) VALUES"
                       " ('Checking', 'CCP', '', 'EUR', ''), ('Savings', 'CCP', '', 'EUR', '');"),
        QStringLiteral("INSERT INTO account_hashes (account_id, hash, source) VALUES"
                       " (1, '%1', 'manual'), (2, '%2', 'auto'), (2, '%3', 'auto'), (1, 'MY OLD HASH', 'manual');")
            .arg(shared, shared.toLower(), own),
        QStringLiteral("PRAGMA user_version = 4;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_hashes;")), 0);
    QVERIFY2(db.upgradeReport().contains(QStringLiteral("account links were removed")), qPrintable(db.upgradeReport()));
    const QString uniqueIndex =
        QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name = 'idx_account_hashes_hash'"
                       " AND sql LIKE 'CREATE UNIQUE INDEX%';");
    const QString hashIndex = QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'index'"
                                             " AND name = 'idx_account_hashes_hash';");
    QCOMPARE(count(uniqueIndex), 0);
    QCOMPARE(count(hashIndex), 1);
    // A tag can be on two accounts; an account has a tag once.
    QVERIFY2(db.linkAccountHash(1, QStringLiteral("0c"), QStringLiteral("auto")), qPrintable(db.lastError()));
    QVERIFY2(db.linkAccountHash(2, QStringLiteral("0C"), QStringLiteral("auto")), qPrintable(db.lastError()));
    QVERIFY2(db.linkAccountHash(2, QStringLiteral("0c"), QStringLiteral("auto")), qPrintable(db.lastError()));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_hashes WHERE hash = '0c';")), 2);
    // A 64-character fingerprint is not a tag.
    QVERIFY(!db.linkAccountHash(1, own, QStringLiteral("auto")));
    db.close();

    // A reset and a new file have the plain index too.
    QVERIFY2(db.open(m_dir->filePath(QStringLiteral("new.db"))), qPrintable(db.lastError()));
    QCOMPARE(count(uniqueIndex), 0);
    QCOMPARE(count(hashIndex), 1);
}

void DbMigrationTest::version6BankIdentifiersAreRemoved()
{
    // A file at schema version 6, with what the imports of v0.2.x stored:
    // a raw description with the reference block of the bank, a card
    // number, an IBAN, a fingerprint of 64 characters, the file name of the
    // statement in a note, a rule taught from an identifier.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v6.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    const QString iban = QStringLiteral("FR7630006000011234567890189");
    const QString cardRow = QStringLiteral("Card payment 4321: STORE External ref.: 556677 Internal ref.: a1b2c3d4e5");
    const QString ibanRow = QStringLiteral("Transfer to %1 SAMPLE LANDLORD").arg(iban);
    const QString oldFingerprint = QStringLiteral("0123456789abcdef").repeated(4);
    // Two rows that differ only by the card number: they must stay two rows.
    const QString cardA = QStringLiteral("CB 1111 BAKERY");
    const QString cardB = QStringLiteral("CB 2222 BAKERY");
    execOn(path, {
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes) VALUES"
                       " ('Checking', 'CCP', '', 'EUR', '');"),
        QStringLiteral("INSERT INTO account_hashes (account_id, hash, source) VALUES (1, '%1', 'auto');")
            .arg(oldFingerprint),
        QStringLiteral("INSERT INTO transactions (account_id, operation_date, confirmation_date, name, description,"
                       " debit, credit, balance_after, fingerprint) VALUES"
                       " (1, '2026-03-02', '2026-03-02', 'Card payment 4321: STORE', '%1', 12.5, 0, 100, 'f1'),"
                       " (1, '2026-03-03', '2026-03-03', 'Transfer to %2', '%3', 500, 0, 0, 'f2'),"
                       " (1, '2026-03-04', '2026-03-04', 'BAKERY', '%4', 3, 0, 0, 'f3'),"
                       " (1, '2026-03-04', '2026-03-04', 'BAKERY', '%5', 3, 0, 0, 'f4');")
            .arg(cardRow, iban, ibanRow, cardA, cardB),
        QStringLiteral("INSERT INTO account_balance_checkpoints (account_id, date, balance, note) VALUES"
                       " (1, '2026-03-01', 100, 'Auto — statement start (Releve_%1.csv)'),"
                       " (1, '2026-03-02', 90, 'Paid back (Marc)');").arg(iban),
        QStringLiteral("INSERT INTO category_rules (pattern, category) VALUES ('%1', 'Housing'), ('BAKERY', 'Food');")
            .arg(iban),
        QStringLiteral("PRAGMA user_version = 6;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    // No statement data in the log either (#205).
    // (Not a short number alone: the log has the path of the copy, with a time.)
    logHasNo({iban, QStringLiteral("payment 4321"), QStringLiteral("556677"), QStringLiteral("STORE"),
              QStringLiteral("BAKERY"), QStringLiteral("LANDLORD"), QStringLiteral("Checking")});
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY2(db.upgradeReport().contains(QStringLiteral("stores no bank identifier")), qPrintable(db.upgradeReport()));
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_hashes;")), 0);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM transactions;")), 4);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(DISTINCT fingerprint) FROM transactions;")), 4);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM category_rules;")), 1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_balance_checkpoints WHERE note = 'Paid back (Marc)';")),
             1);
    QCOMPARE(count(QStringLiteral("SELECT COUNT(*) FROM account_balance_checkpoints"
                                  " WHERE note = 'Auto — statement start';")),
             1);
    {
        QSqlQuery query(db.sqlDatabase());
        QVERIFY(query.exec(QStringLiteral("SELECT name, description FROM transactions ORDER BY id;")));
        const QString mask = QStringLiteral("•••");
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toString(), QStringLiteral("Card payment %1: STORE").arg(mask));
        QCOMPARE(query.value(1).toString(), QStringLiteral("Card payment %1: STORE").arg(mask));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toString(), QStringLiteral("Transfer to %1").arg(mask));
        QCOMPARE(query.value(1).toString(), QStringLiteral("Transfer to %1 SAMPLE LANDLORD").arg(mask));
        query.finish();
    }
    db.close();

    // Neither the file nor the copy has an identifier in it, also in free
    // pages (secure_delete, VACUUM).
    QCOMPARE(backups().size(), qsizetype(1));
    const QStringList files = {path, m_dir->filePath(backups().first())};
    for (const QString& file : files) {
        QFile in(file);
        QVERIFY(in.open(QIODevice::ReadOnly));
        const QByteArray bytes = in.readAll();
        for (const QString& secret : {iban, QStringLiteral("4321"), QStringLiteral("556677"),
                                      QStringLiteral("a1b2c3d4e5"), QStringLiteral("1111 BAKERY"), oldFingerprint}) {
            QVERIFY2(!bytes.contains(secret.toUtf8()), qPrintable(file + QStringLiteral(": ") + secret));
        }
    }
}

void DbMigrationTest::version5RulesAreNormalizedAgain()
{
    // A file at schema version 5, with rules that the normalizer of v0.2.1
    // made: "CARD PAYMENT" (taught from an H&M row), a month name, a pattern
    // that becomes another rule with the same category, a ligature, English
    // boilerplate, three rules with different categories that become one
    // label, a month name alone, and a newer rule that takes the pattern of
    // an older one (the older one goes before the rename: UNIQUE pattern).
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v5.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("INSERT INTO category_rules (pattern, category, subcategory) VALUES"
                       " ('CARD PAYMENT', 'Shopping', 'Clothes'),"            // id 1: removed
                       " ('MARS CARREFOUR', 'Groceries', ''),"               // id 2: merged into id 3
                       " ('CARREFOUR', 'Groceries', 'Supermarket'),"         // id 3: stays
                       " ('CŒUR BŒUF', 'Restaurants', ''),"      // id 4: COEUR BOEUF
                       " ('RECEIVED FROM JANE ROE', 'Income', 'Rent'),"     // id 5: JANE ROE
                       " ('EDF', 'Utilities', 'Power'),"                     // id 6: unchanged
                       " ('TRANSFER TO JOHN DOE', 'Housing', 'Rent'),"      // id 7: removed (JOHN DOE)
                       " ('RECEIVED FROM JOHN DOE', 'Income', 'Refund'),"   // id 8: removed (JOHN DOE)
                       " ('JOHN DOE', 'Gifts', ''),"                         // id 9: removed (JOHN DOE)
                       " ('DIRECT DEBIT FREE MOBILE', 'Utilities', 'Phone')," // id 10: FREE MOBILE
                       " ('MARS', 'Groceries', 'Sweets'),"                    // id 11: unchanged
                       " ('CARREFOUR MARKET', 'Groceries', ''),"             // id 12: merged into id 13
                       " ('MARS CARREFOUR MARKET', 'Groceries', 'Market');"), // id 13: CARREFOUR MARKET
        QStringLiteral("PRAGMA user_version = 5;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    // The log gives rule ids, not patterns (#205).
    // ("JOHN DOE" and "CARD PAYMENT" are examples in the text of the report.)
    logHasNo({QStringLiteral("CARREFOUR"), QStringLiteral("JANE ROE")});
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const QString report = db.upgradeReport();
    QVERIFY2(report.contains(QStringLiteral("1 category rule(s) were removed: their label had only generic words")),
             qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("4 rule(s) were rewritten, and 2 merged")), qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("3 category rule(s) were removed: with the new rules for merchant names")),
             qPrintable(report));

    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("SELECT id, pattern, category, subcategory FROM category_rules ORDER BY id;")));
    const QStringList expected = {
        QStringLiteral("3|CARREFOUR|Groceries|Supermarket"), QStringLiteral("4|COEUR BOEUF|Restaurants|"),
        QStringLiteral("5|JANE ROE|Income|Rent"),            QStringLiteral("6|EDF|Utilities|Power"),
        QStringLiteral("10|FREE MOBILE|Utilities|Phone"),    QStringLiteral("11|MARS|Groceries|Sweets"),
        QStringLiteral("13|CARREFOUR MARKET|Groceries|Market"),
    };
    QStringList rows;
    while (query.next()) {
        rows.append(QStringLiteral("%1|%2|%3|%4").arg(query.value(0).toString(), query.value(1).toString(),
                                                     query.value(2).toString(), query.value(3).toString()));
    }
    query.finish();
    QCOMPARE(rows, expected);
}

void DbMigrationTest::version9SnapshotTablesAreRemoved()
{
    // A file of schema version 9 with the two tables of the first data model
    // (#112), and rows in them, as a database from July 2026 can have.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v9.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("CREATE TABLE snapshots (id INTEGER PRIMARY KEY AUTOINCREMENT, date TEXT UNIQUE NOT NULL);"),
        QStringLiteral("CREATE TABLE asset_entries (id INTEGER PRIMARY KEY AUTOINCREMENT, snapshot_id INTEGER NOT NULL,"
                       " category TEXT NOT NULL, name TEXT NOT NULL, value REAL NOT NULL);"),
        QStringLiteral("INSERT INTO snapshots (date) VALUES ('2026-07-01');"),
        QStringLiteral("INSERT INTO asset_entries (snapshot_id, category, name, value) VALUES"
                       " (1, 'stocks', 'SECRETSTOCK', 1200.5), (1, 'etfs', 'SECRETETF', 800);"),
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes)"
                       " VALUES ('Checking', 'CCP', '', 'EUR', '');"),
        QStringLiteral("PRAGMA user_version = 9;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const QString tables = QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table'"
                                          " AND name IN ('snapshots', 'asset_entries');");
    const QString report = db.upgradeReport();
    db.close();
    QCOMPARE(countOn(path, tables), 0);
    // The other data stays.
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM accounts;")), 1);
    // The report tells the number of rows (1 snapshot + 2 entries), and the
    // log does not have their text (#205).
    QVERIFY2(report.contains(QStringLiteral("were removed, with 3 row(s)")), qPrintable(report));
    logHasNo({QStringLiteral("SECRETSTOCK"), QStringLiteral("SECRETETF")});

    // The copy from before the upgrade keeps the two tables and their rows.
    const QStringList copies = QDir(m_dir->path()).entryList({QStringLiteral("v9.backup-*.db")}, QDir::Files);
    QCOMPARE(copies.size(), 1);
    const QString backup = m_dir->filePath(copies.first());
    QCOMPARE(countOn(backup, tables), 2);
    QCOMPARE(countOn(backup, QStringLiteral("SELECT COUNT(*) FROM asset_entries;")), 2);

    // A database made by this version never has the tables.
    const QString fresh = m_dir->filePath(QStringLiteral("fresh10.db"));
    QVERIFY2(db.open(fresh), qPrintable(db.lastError()));
    QVERIFY(db.upgradeReport().isEmpty());
    db.close();
    QCOMPARE(countOn(fresh, tables), 0);
}

void DbMigrationTest::version10InvestmentTablesAreAdded()
{
    // A file of schema version 10: no table for the investment assets.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v10.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE asset_operations;"),
        QStringLiteral("DROP TABLE investment_assets;"),
        QStringLiteral("INSERT INTO accounts (name, type, category, currency, notes)"
                       " VALUES ('PEA', 'PEA', '', 'EUR', '');"),
        QStringLiteral("PRAGMA user_version = 10;"),
    });
    QVERIFY(!QTest::currentTestFailed());
    const QString tables = QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table'"
                                          " AND name IN ('investment_assets', 'asset_operations');");
    QCOMPARE(countOn(path, tables), 0);

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    // The new tables work at once.
    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = QDate(2026, 12, 1);
    buy.quantity = 1.5;
    buy.unitPrice = 100.0;
    QVERIFY2(db.addInvestmentAsset(1, QStringLiteral("ETF World"), buy) > 0, qPrintable(db.lastError()));
    db.close();
    QCOMPARE(countOn(path, tables), 2);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM accounts;")), 1);
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM asset_operations WHERE kind = 'buy';")), 1);
}

void DbMigrationTest::version11AccountsGetTheirKind()
{
    // A file of schema version 11: no accounts.kind. The step writes the kind
    // that the app guessed from the names before (Data::guessKindFromNames()),
    // and an account with assets is an investment account.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v11.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("ALTER TABLE accounts DROP COLUMN kind;"),
        QStringLiteral("INSERT INTO accounts (id, name, type, category, currency, notes) VALUES"
                       " (1, 'Checking', 'CCP', 'Day-to-day', 'EUR', ''),"
                       " (2, 'Livret', 'Livret A', '', 'EUR', ''),"
                       " (3, 'Rainy day', 'Other', '\u00c9pargne', 'EUR', ''),"
                       " (4, 'Shares', 'PEA', '', 'EUR', ''),"
                       " (5, 'Broker', 'Other', '', 'EUR', ''),"
                       " (6, 'Life', 'Other', 'Investissements', 'EUR', '');"),
        QStringLiteral("INSERT INTO investment_assets (account_id, name) VALUES (5, 'ETF');"),
        QStringLiteral("PRAGMA user_version = 11;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QHash<QString, Data::AccountKind> kinds;
    for (const Data::Account& account : db.loadAccounts()) {
        kinds.insert(account.name, account.kind);
    }
    QCOMPARE(kinds.size(), 6);
    QCOMPARE(kinds.value(QStringLiteral("Checking")), Data::AccountKind::Current);
    QCOMPARE(kinds.value(QStringLiteral("Livret")), Data::AccountKind::Savings);
    QCOMPARE(kinds.value(QStringLiteral("Rainy day")), Data::AccountKind::Savings);
    QCOMPARE(kinds.value(QStringLiteral("Shares")), Data::AccountKind::Investment);
    QCOMPARE(kinds.value(QStringLiteral("Broker")), Data::AccountKind::Investment);
    QCOMPARE(kinds.value(QStringLiteral("Life")), Data::AccountKind::Investment);
    db.close();
    QCOMPARE(countOn(path, QStringLiteral("SELECT COUNT(*) FROM accounts WHERE kind NOT IN"
                                          " ('current', 'investment', 'savings');")), 0);
}

void DbMigrationTest::version12AssetCategoriesAreAdded()
{
    // A file of schema version 12: no asset_categories table, no
    // investment_assets.category. The assets keep their data, with no
    // category.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v12.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE asset_categories;"),
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN category;"),
        QStringLiteral("INSERT INTO accounts (id, name, type, category, currency, notes, kind)"
                       " VALUES (1, 'PEA', 'PEA', '', 'EUR', '', 'investment');"),
        QStringLiteral("INSERT INTO investment_assets (account_id, name) VALUES (1, 'ETF World');"),
        QStringLiteral("PRAGMA user_version = 12;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(columns(QStringLiteral("investment_assets")).contains(QStringLiteral("category")));
    const QVector<Data::InvestmentAsset> assets = db.loadInvestmentAssets(1);
    QCOMPARE(assets.size(), 1);
    QCOMPARE(assets.first().name, QStringLiteral("ETF World"));
    QVERIFY(assets.first().category.isEmpty());
    // The new table works at once.
    QVERIFY(db.addAssetCategory(QStringLiteral("ETF")) > 0);
    QVERIFY(db.setInvestmentAssetCategory(assets.first().id, QStringLiteral("ETF")));
    QCOMPARE(db.loadInvestmentAssets(1).first().category, QStringLiteral("ETF"));
}

void DbMigrationTest::version14OnlinePricesAreAdded()
{
    // A file of schema version 14: no table asset_online_prices.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v14.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE asset_online_prices;"),
        QStringLiteral("INSERT INTO accounts (id, name, type, category, currency, notes, kind)"
                       " VALUES (1, 'PEA', 'PEA', '', 'EUR', '', 'investment');"),
        QStringLiteral("INSERT INTO investment_assets (account_id, name, category, market_symbol, market_name, market_currency)"
                       " VALUES (1, 'ETF World', 'ETF', 'CW8.PA', 'Amundi', 'EUR');"),
        QStringLiteral("PRAGMA user_version = 14;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const Data::InvestmentAsset asset = db.loadInvestmentAssets(1).first();
    QCOMPARE(asset.market.symbol, QStringLiteral("CW8.PA"));
    QVERIFY(asset.onlinePrices.isEmpty());
    // The new table works at once.
    const QVector<Data::DatedPrice> prices = {{QDate(2026, 5, 4), 600.5}, {QDate(2026, 5, 5), 601.0}};
    QVERIFY2(db.setAssetOnlinePrices(asset.id, QStringLiteral("CW8.PA"), prices), qPrintable(db.lastError()));
    QCOMPARE(db.loadInvestmentAssets(1).first().onlinePrices, prices);
}

void DbMigrationTest::version13AssetsHaveNoOnlineLink()
{
    // A file of schema version 13: no market_* columns. The assets keep their
    // data, with no link.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v13.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN market_symbol;"),
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN market_name;"),
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN market_currency;"),
        QStringLiteral("INSERT INTO accounts (id, name, type, category, currency, notes, kind)"
                       " VALUES (1, 'PEA', 'PEA', '', 'EUR', '', 'investment');"),
        QStringLiteral("INSERT INTO investment_assets (account_id, name, category) VALUES (1, 'ETF World', 'ETF');"),
        QStringLiteral("PRAGMA user_version = 13;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const QVector<Data::InvestmentAsset> assets = db.loadInvestmentAssets(1);
    QCOMPARE(assets.size(), 1);
    QCOMPARE(assets.first().name, QStringLiteral("ETF World"));
    QCOMPARE(assets.first().category, QStringLiteral("ETF"));
    QVERIFY(!assets.first().market.isSet());
    // The new columns work at once.
    QVERIFY(db.setInvestmentAssetMarketLink(assets.first().id,
                                            {QStringLiteral("CW8.PA"), QStringLiteral("Amundi"), QStringLiteral("EUR")}));
    QCOMPARE(db.loadInvestmentAssets(1).first().market.symbol, QStringLiteral("CW8.PA"));
}

void DbMigrationTest::version15GetsTheAssetProfile()
{
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v15.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN region;"),
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN sector;"),
        QStringLiteral("ALTER TABLE investment_assets DROP COLUMN risk_currency;"),
        QStringLiteral("INSERT INTO accounts (id, name, type, category, currency, notes, kind)"
                       " VALUES (1, 'PEA', 'PEA', '', 'EUR', '', 'investment');"),
        QStringLiteral("INSERT INTO investment_assets (account_id, name, category, market_symbol)"
                       " VALUES (1, 'Orange', 'Stocks', 'ORA.PA');"),
        QStringLiteral("PRAGMA user_version = 15;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const QVector<Data::InvestmentAsset> assets = db.loadInvestmentAssets(1);
    QCOMPARE(assets.size(), 1);
    QCOMPARE(assets.first().market.symbol, QStringLiteral("ORA.PA"));
    QVERIFY(assets.first().profile == Data::AssetProfile{});

    // The new columns work at once. A value that is not a key is refused, for
    // every asset of the call.
    const Data::AssetProfile profile{QStringLiteral("france"), QStringLiteral("communication"), QStringLiteral("EUR")};
    QVERIFY(db.setAssetProfiles({{assets.first().id, profile}}));
    QVERIFY(db.loadInvestmentAssets(1).first().profile == profile);
    QVERIFY(!db.setAssetProfiles({{assets.first().id, {QStringLiteral("Mars"), QString(), QString()}}}));
    QVERIFY(!db.setAssetProfiles({{assets.first().id, {}}, {assets.first().id + 1, {}}}));
    QVERIFY(db.loadInvestmentAssets(1).first().profile == profile);
}

void DbMigrationTest::version17GetsTheLinksOfTheTrades()
{
    // A file of schema version 17: no column transfer_id on the operations of
    // the assets, no table transfer_refusals.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v17.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    const int account = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                      Data::AccountKind::Investment);
    QVERIFY(db.addInvestmentAsset(account, QStringLiteral("ETF"),
                                  {-1, -1, QDate(2026, 3, 2), Data::AssetOperationKind::Buy, 2, 50.0, 1.0}) >= 0);
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE transfer_refusals;"),
        QStringLiteral("ALTER TABLE asset_operations DROP COLUMN transfer_id;"),
        QStringLiteral("ALTER TABLE transactions DROP COLUMN round_up;"),
        QStringLiteral("PRAGMA user_version = 17;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const QVector<Data::AssetTrade> trades = db.allAssetTrades();
    QCOMPARE(trades.size(), qsizetype(1));
    QCOMPARE(trades.first().operation.quantity, 2.0);
    QCOMPARE(trades.first().operation.transferId, 0);
    QVERIFY(db.loadTransferRefusals().isEmpty());
    QVERIFY(db.refuseTransfer({Data::TransferSource::Transaction, 1}, {Data::TransferSource::AssetOperation, 1}));
    QCOMPARE(db.loadTransferRefusals().size(), qsizetype(1));
}

void DbMigrationTest::version20GetsTheSavingsRates()
{
    // A file of schema version 20: no table savings_rates, no column ceiling_cents.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v20.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    const int livret = db.addAccount(QStringLiteral("Livret"), QStringLiteral("Livret A"), QString(),
                                     QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    const QByteArray digest = db.contentDigest();
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE savings_rates;"),
        QStringLiteral("ALTER TABLE accounts DROP COLUMN ceiling_cents;"),
        QStringLiteral("PRAGMA user_version = 20;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(!db.loadAccounts().first().ceilingCents); // the legal one
    QVERIFY(db.loadSavingsRates(livret).isEmpty());
    // The upgrade does not look like a change of the data to the sync.
    QCOMPARE(db.contentDigest(), digest);

    QVERIFY(db.setAccountCeiling(livret, 160000));
    QCOMPARE(db.loadAccounts().first().ceilingCents.value_or(-1), qint64(160000));
    QVERIFY(db.setAccountCeiling(livret, 0));
    QCOMPARE(db.loadAccounts().first().ceilingCents.value_or(-1), qint64(0));
    QVERIFY(!db.setAccountCeiling(livret, -1));
    QVERIFY(!db.setAccountCeiling(livret + 1, 100));
    QVERIFY(db.setAccountCeiling(livret, std::nullopt));
    QVERIFY(!db.loadAccounts().first().ceilingCents);

    // Oldest first, one a day, a rate that has a sense.
    const int august = db.addSavingsRate({-1, livret, QDate(2026, 8, 1), 1.7});
    QVERIFY(august >= 0);
    QVERIFY(db.addSavingsRate({-1, livret, QDate(2026, 2, 1), 1.5}) >= 0);
    QCOMPARE(db.loadSavingsRates(livret).first().percent, 1.5);
    QCOMPARE(db.addSavingsRate({-1, livret, QDate(2026, 8, 1), 2.0}), -1);
    QCOMPARE(db.addSavingsRate({-1, livret, QDate(), 2.0}), -1);
    QCOMPARE(db.addSavingsRate({-1, livret, QDate(2026, 9, 1), -1.0}), -1);
    QVERIFY(db.updateSavingsRate({august, livret, QDate(2026, 8, 2), 1.75}));
    QCOMPARE(db.loadSavingsRates(livret).last().since, QDate(2026, 8, 2));
    QVERIFY(db.removeSavingsRate(august));
    QCOMPARE(db.loadSavingsRates(livret).size(), qsizetype(1));

    // The rates go with the account.
    QVERIFY(db.removeAccount(livret));
    QVERIFY(db.loadSavingsRates(livret).isEmpty());
    QVERIFY(db.addSavingsRate({-1, livret, QDate(2026, 2, 1), 1.5}) >= 0);
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    QVERIFY(db.loadSavingsRates(livret).isEmpty());
}

void DbMigrationTest::version21GetsTheProjects()
{
    // A file of schema version 21: no table of projects.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v21.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    const int account = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                      Data::AccountKind::Investment);
    const QByteArray digest = db.contentDigest();
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE projects;"),
        QStringLiteral("DROP TABLE project_accounts;"),
        QStringLiteral("PRAGMA user_version = 21;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(db.loadProjects().isEmpty());
    QCOMPARE(db.contentDigest(), digest);

    Data::Project project;
    project.script = QStringLiteral("project \"House\"\npurchase \"House\" in December 2029\n price = 250 000 # to check\n");
    project.accounts = {{account, 100000, 6.5, 20000}};
    project.incomeCents = 320000;
    project.id = db.saveProject(project);
    QVERIFY2(project.id >= 0, qPrintable(db.lastError()));
    QCOMPARE(db.loadProjects().size(), qsizetype(1));
    QVERIFY(db.loadProjects().first() == project);

    // A second save replaces the rows.
    QCOMPARE(db.loadProjects().first().name, QStringLiteral("House"));
    QCOMPARE(db.loadProjects().first().lines.size(), qsizetype(1));
    project.incomeCents.reset();
    project.script += QStringLiteral("this line has an error\n");
    QCOMPARE(db.saveProject(project), project.id);
    QVERIFY(db.loadProjects().first() == project);

    // Refused, and nothing changes.
    Data::Project wrong = project;
    wrong.script = QStringLiteral(" \n");
    QCOMPARE(db.saveProject(wrong), -1);
    wrong = project;
    wrong.accounts.first().percent = -1;
    QCOMPARE(db.saveProject(wrong), -1);
    wrong = project;
    wrong.id = project.id + 1;
    QCOMPARE(db.saveProject(wrong), -1);
    QCOMPARE(db.loadProjects().size(), qsizetype(1));

    QVERIFY(db.removeAccount(account));
    QVERIFY(db.loadProjects().first().accounts.isEmpty());
    QVERIFY(db.removeProject(project.id));
    QVERIFY(db.loadProjects().isEmpty());
    project.id = -1;
    project.accounts.clear();
    QVERIFY(db.saveProject(project) >= 0);
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    QVERIFY(db.loadProjects().isEmpty());
}

void DbMigrationTest::version22KeepsItsProjects()
{
    // A file of schema version 22: the lines and the loans are in tables.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v22.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    const int account = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                      Data::AccountKind::Investment);
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE projects;"),
        QStringLiteral("CREATE TABLE projects (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, style TEXT NOT NULL, "
                       "purchase_date TEXT NOT NULL);"),
        QStringLiteral("CREATE TABLE project_lines (id INTEGER PRIMARY KEY, project_id INTEGER NOT NULL, position INTEGER NOT NULL, "
                       "section TEXT NOT NULL, step INTEGER NOT NULL DEFAULT 1, name TEXT NOT NULL, formula TEXT NOT NULL, "
                       "unit TEXT NOT NULL, holding INTEGER NOT NULL DEFAULT 0);"),
        QStringLiteral("CREATE TABLE project_loans (id INTEGER PRIMARY KEY, project_id INTEGER NOT NULL, position INTEGER NOT NULL, "
                       "step INTEGER NOT NULL DEFAULT 1, name TEXT NOT NULL, unknown TEXT NOT NULL, amount TEXT NOT NULL, rate TEXT NOT NULL, "
                       "insurance TEXT NOT NULL, months TEXT NOT NULL, payment TEXT NOT NULL, fees TEXT NOT NULL, max_payment TEXT NOT NULL, "
                       "latest_end TEXT NOT NULL);"),
        QStringLiteral("INSERT INTO projects VALUES (3, 'My house', 'large', '2029-12-01'), (5, 'Trip', 'generic', '2028-02-01');"),
        QStringLiteral("INSERT INTO project_lines (project_id, position, section, name, formula, unit) VALUES "
                       "(3, 1, 'cost', 'Notary', '8 % * [Price of the house]', 'money'), (3, 0, 'cost', 'Price of the house', '250 000', 'money'), "
                       "(5, 0, 'cost', 'Plane', '900', 'money');"),
        QStringLiteral("INSERT INTO project_loans (project_id, position, name, unknown, amount, rate, insurance, months, payment, fees, "
                       "max_payment, latest_end) VALUES (3, 0, 'Bank', 'payment', '100 000', '4 %', '', '240', '', '0', '', '2055-01-01');"),
        QStringLiteral("INSERT INTO project_accounts (project_id, position, account_id, keep_cents) VALUES (3, 0, %1, 500);").arg(account),
    });
    QVERIFY(!QTest::currentTestFailed());
    // A sync file with these data: the new version number keeps the old tables.
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QVERIFY(db.recordSync());
    const QByteArray digest = db.contentDigest();
    db.close();
    execOn(path, {QStringLiteral("PRAGMA user_version = 22;")});
    QVERIFY(!QTest::currentTestFailed());

    // Twice: the second time has nothing to do.
    for (int i = 0; i < 2; ++i) {
        QVERIFY2(db.open(path), qPrintable(db.lastError()));
        QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
        // The sync still knows its data, of before and of now.
        QCOMPARE(db.syncHistory(), (QByteArrayList{digest, db.contentDigest()}));
        const QVector<Data::Project> projects = db.loadProjects();
        QCOMPARE(projects.size(), qsizetype(2));
        const Data::Project& house = projects.first();
        QVERIFY2(house.problems.isEmpty(), qPrintable(house.script));
        QCOMPARE(house.id, 3);
        QCOMPARE(house.name, QStringLiteral("My house"));
        QCOMPARE(house.events.first().name, QStringLiteral("House"));
        QCOMPARE(house.events.first().date, QDate(2029, 12, 1));
        QCOMPARE(house.lines.first().formula, QStringLiteral("250 000"));
        QCOMPARE(house.loans.first().latestEnd, QDate(2055, 1, 1));
        QCOMPARE(house.accounts.first().keepCents, qint64(500));
        QVERIFY(!house.incomeCents.has_value());
        QCOMPARE(projects.last().events.first().name, QStringLiteral("Trip"));
        db.close();
    }
}

void DbMigrationTest::version16GetsTheGoals()
{
    // A file of schema version 16: no table investment_goals.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v16.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE investment_goals;"),
        QStringLiteral("PRAGMA user_version = 16;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(db.loadInvestmentGoals().isEmpty());

    // The new table works at once, and gives the goals in the order of the page.
    using Kind = Data::GoalKind;
    QVERIFY(db.addInvestmentGoal({-1, Kind::Index, 0, 0}) >= 0);
    QVERIFY(db.addInvestmentGoal({-1, Kind::Value, 7'500'000, 2031}) >= 0);
    const int early = db.addInvestmentGoal({-1, Kind::Value, 3'000'000, 2028});
    QVERIFY(early >= 0);
    QVERIFY(db.addInvestmentGoal({-1, Kind::Payment, 600'000, 0}) >= 0);
    QVector<Data::InvestmentGoal> goals = db.loadInvestmentGoals();
    QCOMPARE(goals.size(), qsizetype(4));
    QVERIFY(goals.at(0).kind == Kind::Payment && goals.at(3).kind == Kind::Index);
    QCOMPARE(goals.at(1).id, early);
    QCOMPARE(goals.at(2).amountCents, qint64(7'500'000));

    // One goal of a kind for a year. No amount, or a year that has no sense: refused.
    QCOMPARE(db.addInvestmentGoal({-1, Kind::Value, 100, 2031}), -1);
    QCOMPARE(db.addInvestmentGoal({-1, Kind::Index, 0, 0}), -1);
    QCOMPARE(db.addInvestmentGoal({-1, Kind::Value, 0, 2040}), -1);
    QCOMPARE(db.addInvestmentGoal({-1, Kind::Value, 100, 0}), -1);
    QVERIFY(!db.updateInvestmentGoal({early, Kind::Value, 100, 2031}));
    QVERIFY(db.updateInvestmentGoal({early, Kind::Value, 100, 2029}));
    QCOMPARE(db.loadInvestmentGoals().at(1).year, 2029);
    QVERIFY(db.removeInvestmentGoal(early));
    QCOMPARE(db.loadInvestmentGoals().size(), qsizetype(3));

    // The reset of the database removes the goals.
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    QVERIFY(db.loadInvestmentGoals().isEmpty());
}

void DbMigrationTest::version19GetsTheTransferSubcategories()
{
    // A file of schema version 19: no column subcategories.is_transfer.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v19.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("ALTER TABLE subcategories DROP COLUMN is_transfer;"),
        QStringLiteral("INSERT INTO categories (id, name, color) VALUES (1, 'Transfers', '#89b4fa');"),
        QStringLiteral("INSERT INTO subcategories (category_id, name, color) VALUES (1, 'To my savings', '#89b4fa');"),
        QStringLiteral("PRAGMA user_version = 19;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    const Data::Subcategory sub = db.loadCategories().first().subcategories.first();
    QCOMPARE(sub.name, QStringLiteral("To my savings"));
    QVERIFY(!sub.internalTransfer);
    QVERIFY(db.setSubcategoryTransfer(sub.id, true));
    QVERIFY(db.loadCategories().first().subcategories.first().internalTransfer);
}

void DbMigrationTest::version24GetsTheColorsAndTheOrder()
{
    // A file of schema version 24: no account_types.color, no accounts.position.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v24.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    const int first = db.addAccount(QStringLiteral("Livret A"), QStringLiteral("Livret A"), QString(),
                                    QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    const int second = db.addAccount(QStringLiteral("LDDS"), QStringLiteral("LDDS"), QString(),
                                     QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    const int type = db.addAccountType(QStringLiteral("LDDS"));
    QVERIFY(first >= 0 && second >= 0 && type >= 0);
    const QByteArray digest = db.contentDigest();
    db.close();
    execOn(path, {
        QStringLiteral("ALTER TABLE account_types DROP COLUMN color;"),
        QStringLiteral("ALTER TABLE accounts DROP COLUMN position;"),
        QStringLiteral("PRAGMA user_version = 24;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QCOMPARE(db.loadAccounts().first().id, first);
    QVERIFY(db.loadAccountTypes().first().color.isEmpty());
    // The sync still knows the data.
    QCOMPARE(db.contentDigest(), digest);

    QVERIFY(db.setAccountOrder({second, first}));
    QVERIFY(db.setAccountTypeColor(type, QStringLiteral("#112233")));
    QCOMPARE(db.loadAccounts().first().id, second);
    QCOMPARE(db.loadAccountTypes().first().color, QStringLiteral("#112233"));
}

void DbMigrationTest::version18GetsTheRegularOperations()
{
    // A file of schema version 18: no table regular_operations.
    Database& db = Database::instance();
    const QString path = m_dir->filePath(QStringLiteral("v18.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    db.close();
    execOn(path, {
        QStringLiteral("DROP TABLE regular_operations;"),
        QStringLiteral("PRAGMA user_version = 18;"),
    });
    QVERIFY(!QTest::currentTestFailed());

    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QVERIFY(db.loadRegularOperations().isEmpty());

    // The new table works at once.
    Data::RegularOperation operation;
    operation.accountId = db.addAccount(QStringLiteral("Main"), QString(), QString(), QStringLiteral("EUR"), QString());
    operation.name = QStringLiteral("Netflix");
    operation.pattern = QStringLiteral("NETFLIX COM");
    operation.amountCents = 1349;
    operation.date = QDate(2026, 11, 14);
    operation.kind = Data::RegularKind::Subscription;
    operation.id = db.addRegularOperation(operation);
    QVERIFY2(operation.id >= 0, qPrintable(db.lastError()));
    operation.periodMonths = 12;
    operation.refused = true;
    QVERIFY(db.updateRegularOperation(operation));
    const Data::RegularOperation saved = db.loadRegularOperations().first();
    QCOMPARE(saved.name, operation.name);
    QCOMPARE(saved.pattern, operation.pattern);
    QCOMPARE(saved.amountCents, operation.amountCents);
    QCOMPARE(saved.date, operation.date);
    QCOMPARE(saved.periodMonths, 12);
    QVERIFY(saved.kind == Data::RegularKind::Subscription && saved.refused && !saved.credit);

    // Refused: a rhythm that the app does not know, and a cost for money received.
    Data::RegularOperation wrong = operation;
    wrong.periodMonths = 5;
    QCOMPARE(db.addRegularOperation(wrong), -1);
    wrong = operation;
    wrong.credit = true;
    QVERIFY(!db.updateRegularOperation(wrong));

    // The removal of the account and the reset remove the operations.
    QVERIFY(db.removeAccount(operation.accountId));
    QVERIFY(db.loadRegularOperations().isEmpty());
    QVERIFY(db.addRegularOperation(operation) >= 0);
    QVERIFY2(db.resetAll(), qPrintable(db.lastError()));
    QVERIFY(db.loadRegularOperations().isEmpty());
}

QTEST_GUILESS_MAIN(DbMigrationTest)
#include "db_migration_test.moc"
