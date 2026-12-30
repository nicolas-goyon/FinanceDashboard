#include "Database.h"
#include "models/Account.h"
#include "models/Category.h"
#include "models/CategoryRule.h"
#include "models/Transaction.h"
#include "db/tables/SqlText.h"
#include "import/StatementSanitizer.h"
#include "predict/LabelNormalizer.h"
#include "utils/AccountHashing.h"
#include "utils/Money.h"
#include "calc/InvestmentCalc.h"
#include "calc/NetWorthCalc.h"

#include <QByteArray>
#include <QByteArrayList>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QIODevice>
#include <QLatin1Char>
#include <QLatin1String>
#include <QSet>

#include <tuple>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QString>
#include <QUuid>
#include <QVariant>
#include <QVector>
#include <QDebug>
#include <QtLogging>
#include <QtTypes>
#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <utility>

namespace {
// The digests of the sync files: Database::syncHistory().
const QString kSyncHistoryKey = QStringLiteral("sync.history");

// SQLite's own message. QSqlError::text() joins the database and driver texts
// with a space ("file is not a database Unable to fetch row").
QString sqlText(const QSqlError& error)
{
    const QString text = error.databaseText().isEmpty() ? error.text() : error.databaseText();
    return text.trimmed();
}

// `text` as a sentence, for a message that adds another sentence after it.
QString sentence(const QString& text)
{
    const QString trimmed = text.trimmed();
    return trimmed.endsWith(QLatin1Char('.')) ? trimmed : trimmed + QLatin1Char('.');
}

// A new file next to `path`: <name>.<tag>-<date and time>.<suffix>, then
// <name>.<tag>-<date and time>-2.<suffix>, -3… when that file exists.
// A private helper: its callers pass the open path and a literal tag.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
QString siblingPath(const QString& path, const QString& tag)
{
    const QFileInfo info(path);
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
    QString sibling = info.dir().filePath(
        QStringLiteral("%1.%2-%3.%4").arg(info.completeBaseName(), tag, stamp, info.suffix()));
    for (int n = 2; QFileInfo::exists(sibling); ++n) {
        sibling = info.dir().filePath(QStringLiteral("%1.%2-%3-%4.%5")
                                          .arg(info.completeBaseName(), tag, stamp)
                                          .arg(n)
                                          .arg(info.suffix()));
    }
    return sibling;
}

QString native(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

} // namespace

// ── Singleton ─────────────────────────────────────────────────────────────────

Database::Database()
    : m_categoriesTable(kConnection)
    , m_subcategoriesTable(kConnection)
    , m_accountsTable(kConnection)
    , m_accountHashesTable(kConnection)
    , m_accountCategoriesTable(kConnection)
    , m_accountTypesTable(kConnection)
    , m_transactionsTable(kConnection)
    , m_balanceCheckpointsTable(kConnection)
    , m_categoryRulesTable(kConnection)
    , m_settingsTable(kConnection)
    , m_investmentAssetsTable(kConnection)
    , m_assetCategoriesTable(kConnection)
    , m_assetOperationsTable(kConnection)
    , m_assetOnlinePricesTable(kConnection)
    , m_investmentGoalsTable(kConnection)
    , m_regularOperationsTable(kConnection)
    , m_transferRefusalsTable(kConnection)
    , m_savingsRatesTable(kConnection)
    , m_projectsTable(kConnection)
{}

Database& Database::instance()
{
    static Database database;
    return database;
}

// ── Open / init ───────────────────────────────────────────────────────────────

bool Database::open(const QString& path)
{
    m_upgradeReport.clear();
    m_openError = OpenError::None;
    if (openFile(path)) {
        return true;
    }
    // Nothing may write to a file that this version cannot use (newer
    // schema, failed upgrade): the connection is closed, so isOpen() is false
    // and every write fails with "Database not open".
    close();
    return false;
}

bool Database::openFile(const QString& path)
{
    // Read before the open: QSqlDatabase::open() creates the file.
    const QFileInfo fileBefore(path);
    const bool existedBefore = fileBefore.exists() && fileBefore.size() > 0;

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                      QLatin1String(kConnection));
    m_db.setDatabaseName(path);

    if (!m_db.open()) {
        return failOpen(OpenError::CannotOpen, QCoreApplication::translate("Database", "Cannot open: %1").arg(sqlText(m_db.lastError())));
    }

    // The first read: a file that is not a database fails here, with
    // SQLite's own message ("file is not a database").
    int from = 0;
    {
        QSqlQuery version(m_db);
        if (!version.exec(QStringLiteral("PRAGMA user_version;")) || !version.next()) {
            return failOpen(OpenError::CannotOpen,
                            QCoreApplication::translate("Database", "Cannot read the database: %1").arg(sqlText(version.lastError())));
        }
        from = version.value(0).toInt();
    }
    // A file from a newer version of the app: refuse it before any change.
    if (from > kSchemaVersion) {
        return failOpen(OpenError::NewerSchema,
                        QCoreApplication::translate("Database", "This database uses schema version %1. This version of the app "
                                       "knows schema version %2 at most: use a newer version of the app.")
                            .arg(from)
                            .arg(kSchemaVersion));
    }

    // An existing file that this version upgrades: a copy first, before any
    // change to the file.
    const bool upgrading = existedBefore && from < kSchemaVersion;
    QString backupPath;
    bool copyCleared = false;
    if (upgrading) {
        if (!backUp(path, backupPath)) {
            return false;
        }
        // Maintainer decision (2026-10-18): the copy keeps no IBAN, BIC or
        // account number either. The app does not use them since v0.2.0.
        const QStringList numbers = accountNumberColumns();
        if (!numbers.isEmpty()) {
            if (!clearAccountNumbersInCopy(backupPath, numbers)) {
                const QString detail = m_lastError;
                QFile::remove(backupPath);
                return failOpen(OpenError::UpgradeFailed,
                                QCoreApplication::translate("Database", "Could not remove the account numbers from the copy of the "
                                               "database, so it was not upgraded: %1 The file was not changed.")
                                    .arg(sentence(detail)));
            }
            copyCleared = true;
        }
        // The privacy rule (#204): the copy keeps no bank identifier either.
        if (from < kPrivacyVersion) {
            if (!removeBankIdentifiersInCopy(backupPath)) {
                const QString detail = m_lastError;
                QFile::remove(backupPath);
                return failOpen(OpenError::UpgradeFailed,
                                QCoreApplication::translate("Database", "Could not remove the bank identifiers from the copy of the "
                                               "database, so it was not upgraded: %1 The file was not changed.")
                                    .arg(sentence(detail)));
            }
            copyCleared = true;
        }
    }

    // secure_delete for every write of this connection (#204): SQLite writes
    // zeros over the pages that a delete or an update frees, so a deleted row
    // or an old value is not in the file any more. Also for the values that
    // the upgrade removes, even when the VACUUM below does not run (a crash
    // after the commit, a full disk).
    {
        QSqlQuery secureDelete(m_db);
        // Without it, the VACUUM below still writes the file again without
        // the freed pages (#49: the result was not checked).
        if (!secureDelete.exec(QStringLiteral("PRAGMA secure_delete = ON;"))) {
            qWarning() << "[Database] PRAGMA secure_delete = ON failed:" << sqlText(secureDelete.lastError());
        }
        secureDelete.finish();
    }

    // The base tables and every migration step in one SQL transaction: if a
    // step fails, the rollback leaves the file as it was.
    UpgradeStats stats;
    m_lastError.clear();
    const bool done = m_db.transaction() && createBaseTables() && upgrade(from, stats) && m_db.commit();
    if (!done) {
        const QString detail = m_lastError.isEmpty() ? sqlText(m_db.lastError()) : m_lastError;
        m_db.rollback();
        if (!upgrading) {
            return failOpen(OpenError::CannotOpen, detail);
        }
        // The file is unchanged, so this copy is not needed: without this, each
        // failed start would leave one more copy.
        QFile::remove(backupPath);
        return failOpen(OpenError::UpgradeFailed,
                        QCoreApplication::translate("Database", "Could not upgrade the database from schema version %1 to %2: %3 "
                                       "The file was not changed.")
                            .arg(from)
                            .arg(kSchemaVersion)
                            .arg(sentence(detail)));
    }

    // VACUUM writes the file again without free pages (the zeroed ones of
    // steps 1 and 7 too).
    const bool removedIdentifiers = stats.droppedAccountNumbers || (upgrading && from < kPrivacyVersion);
    if (removedIdentifiers) {
        QSqlQuery vacuum(m_db);
        if (!vacuum.exec(QStringLiteral("VACUUM;"))) {
            qWarning() << "[Database] VACUUM after the upgrade failed:" << sqlText(vacuum.lastError());
        }
        vacuum.finish();
    }

    // WAL mode: better read concurrency, faster writes. After the upgrade:
    // journal_mode cannot change inside a transaction.
    // The PRAGMA returns the journal mode that SQLite uses: a file system
    // without WAL support keeps the old mode. The app works in both modes, so
    // a mode other than "wal" is only logged (#49).
    QSqlQuery pragma(m_db);
    if (!pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL;"))) {
        qWarning() << "[Database] PRAGMA journal_mode = WAL failed:" << sqlText(pragma.lastError());
    } else if (pragma.next() && pragma.value(0).toString().compare(QLatin1String("wal"), Qt::CaseInsensitive) != 0) {
        qWarning() << "[Database] the journal mode stays" << pragma.value(0).toString() << "(WAL was asked)";
    }
    // The PRAGMA returns a row; finish() releases the statement, else the
    // next commit() fails with "SQL statements in progress".
    pragma.finish();
    if (removedIdentifiers) {
        // Write the WAL into the file and empty it: the old pages go too. The
        // first column is 1 when a reader or a writer blocked the checkpoint.
        if (!pragma.exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE);"))) {
            qWarning() << "[Database] PRAGMA wal_checkpoint(TRUNCATE) failed:" << sqlText(pragma.lastError());
        } else if (pragma.next() && pragma.value(0).toInt() != 0) {
            qWarning() << "[Database] PRAGMA wal_checkpoint(TRUNCATE) was blocked: the WAL file keeps old pages"
                          " until the next checkpoint";
        }
        pragma.finish();
    }

    if (upgrading) {
        m_upgradeReport = QCoreApplication::translate("Database", "The database was upgraded from schema version %1 to %2.\n\n"
                                         "A copy from before the upgrade is in:\n%3")
                              .arg(from)
                              .arg(kSchemaVersion)
                              .arg(QDir::toNativeSeparators(backupPath));
        if (stats.droppedAccountNumbers) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\nThe old IBAN, BIC and account numbers were removed, from "
                                              "the database and from the copy.");
        }
        if (from < kPrivacyVersion) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\nThe app now stores no bank identifier. The card numbers, "
                                              "bank references, IBANs and mandate ids were removed from %1 "
                                              "transaction(s), from the database and from the copy. The account "
                                              "links were removed: at the next import of each account, choose "
                                              "the account once, and the app suggests it again after that.")
                                   .arg(stats.cleanedRows);
        }
        if (stats.removedDuplicates > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\n%1 duplicate transaction(s) were removed: the same "
                                              "statement rows had been saved more than once. Of each row, "
                                              "the copy with a category stays (then the one with a "
                                              "subcategory, then the oldest one). If a statement really had "
                                              "the same row twice, import it again: the second row comes back.")
                                   .arg(stats.removedDuplicates);
        }
        if (stats.removedWithOtherValues > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\n%1 of the removed copies had another category, "
                                              "subcategory, label, date or balance. The copy from before "
                                              "the upgrade keeps them, and the application log gives the ids "
                                              "of the removed and the kept transactions.")
                                   .arg(stats.removedWithOtherValues);
        }
        if (stats.reusedReferences > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\nWarning: %1 of the removed copies have the bank reference "
                                              "and the amount of the copy that stays, but another operation "
                                              "date. If they are different transactions, the bank reuses its "
                                              "references, and the copy from before the upgrade keeps them. "
                                              "See:\n%2")
                                   .arg(stats.reusedReferences)
                                   .arg(QLatin1String(TransactionsTable::kReusedReferenceIssueUrl));
        }
        if (stats.removedSnapshotRows > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\nThe tables of the first data model (monthly snapshots of "
                                              "the assets) were removed, with %1 row(s). The app did not use "
                                              "them. The copy from before the upgrade keeps them.")
                                   .arg(stats.removedSnapshotRows);
        }
        if (stats.roundedRows > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\n%1 row(s) had an amount with more than two decimals. The "
                                              "amounts are now rounded to the cent; the copy from before the "
                                              "upgrade keeps the old values.")
                                   .arg(stats.roundedRows);
        }
        if (stats.removedGenericRules > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\n%1 category rule(s) were removed: their label had only "
                                              "generic words (such as \"CARD PAYMENT\"), so they also matched "
                                              "other merchants. Teach them again from an import.")
                                   .arg(stats.removedGenericRules);
        }
        if (stats.rewrittenRules > 0 || stats.mergedRules > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\nThe labels of the category rules follow the new rules for "
                                              "merchant names: %1 rule(s) were rewritten, and %2 merged with a "
                                              "newer rule for the same merchant and the same category.")
                                   .arg(stats.rewrittenRules)
                                   .arg(stats.mergedRules);
        }
        if (stats.conflictingRules > 0) {
            m_upgradeReport += QCoreApplication::translate("Database", "\n\n%1 category rule(s) were removed: with the new rules for "
                                              "merchant names, two or more rules with different categories "
                                              "have one label (such as \"TRANSFER TO JOHN DOE\" and \"RECEIVED "
                                              "FROM JOHN DOE\": both are \"JOHN DOE\" now). One rule cannot "
                                              "give two categories. Teach the correct rule again from an "
                                              "import.")
                                   .arg(stats.conflictingRules);
        }
        // stats.removedHashLinks (step 5) is not reported: step 7 removes
        // every account hash (#203).
        qInfo().noquote() << "[Database]" << m_upgradeReport;
    }
    return true;
}

bool Database::failOpen(OpenError error, const QString& message)
{
    m_openError = error;
    m_lastError = message;
    qWarning().noquote() << "[Database]" << message;
    return false;
}

void Database::close()
{
    if (m_db.isValid()) {
        m_db.close();
    }
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QLatin1String(kConnection));
}

bool Database::createBaseTables()
{
    // Each table class creates its own schema, and logs the SQLite error.
    const auto created = [this](bool ok, const char* table) {
        if (!ok) {
            m_lastError = QStringLiteral("Cannot create the table %1 (the application log has the SQLite "
                                         "error).").arg(QLatin1String(table));
        }
        return ok;
    };
    return created(m_categoriesTable.createTable(), "categories") &&
           created(m_subcategoriesTable.createTable(), "subcategories") &&
           created(m_accountCategoriesTable.createTable(), "account_categories") &&
           created(m_accountTypesTable.createTable(), "account_types") &&
           created(m_accountsTable.createTable(), "accounts") &&
           created(m_accountHashesTable.createTable(), "account_hashes") &&
           created(m_transactionsTable.createTable(), "transactions") &&
           created(m_balanceCheckpointsTable.createTable(), "account_balance_checkpoints") &&
           created(m_categoryRulesTable.createTable(), "category_rules");
}

// A copy of the file before the first change. VACUUM INTO writes a
// consistent copy that includes what is still in the WAL file; it must run
// outside a transaction, and the target must not exist yet.
bool Database::backUp(const QString& path, QString& backupPath)
{
    backupPath = siblingPath(path, QStringLiteral("backup"));
    QSqlQuery backup(m_db);
    // prepare() is checked too: its error is the real one (#49).
    bool done = backup.prepare(QStringLiteral("VACUUM INTO ?;"));
    if (done) {
        backup.addBindValue(QDir::toNativeSeparators(backupPath));
        done = backup.exec();
    }
    if (!done) {
        const QString detail = sqlText(backup.lastError());
        backup.finish();
        QFile::remove(backupPath); // a partial copy, if any
        return failOpen(OpenError::UpgradeFailed,
                        QCoreApplication::translate("Database", "Could not save a copy of the database before the upgrade, so it "
                                       "was not upgraded: %1 The file was not changed.")
                            .arg(sentence(detail)));
    }
    return true;
}

QStringList Database::accountNumberColumns() const
{
    const QStringList columns = columnsOf(QStringLiteral("accounts"));
    QStringList result;
    for (const QString& legacy : {QStringLiteral("iban"), QStringLiteral("bic"), QStringLiteral("number")}) {
        if (columns.contains(legacy, Qt::CaseInsensitive)) {
            result.append(legacy);
        }
    }
    return result;
}

// Its own connection to the copy. secure_delete writes zeros over the old
// values, and VACUUM writes the file again without free pages, so the old
// bytes are not in the file any more. The copy uses a rollback journal: one
// file, no -wal next to it.
bool Database::clearAccountNumbersInCopy(const QString& backupPath, const QStringList& columns)
{
    static const QLatin1String kCopyConnection("finance_dashboard_copy");
    QStringList assignments;
    for (const QString& column : columns) {
        assignments.append(QStringLiteral("%1 = ''").arg(column));
    }
    bool ok = false;
    {
        QSqlDatabase copy = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kCopyConnection);
        copy.setDatabaseName(backupPath);
        if (copy.open()) {
            const QStringList statements = {
                QStringLiteral("PRAGMA journal_mode = DELETE;"),
                QStringLiteral("PRAGMA secure_delete = ON;"),
                QStringLiteral("UPDATE accounts SET %1;").arg(assignments.join(QStringLiteral(", "))),
                QStringLiteral("VACUUM;"),
            };
            ok = true;
            for (const QString& sql : statements) {
                QSqlQuery query(copy);
                if (!query.exec(sql)) {
                    m_lastError = sqlText(query.lastError());
                    ok = false;
                    break;
                }
                query.finish();
            }
            copy.close();
        } else {
            m_lastError = sqlText(copy.lastError());
        }
    }
    QSqlDatabase::removeDatabase(kCopyConnection);
    return ok;
}

// ── Schema migrations ─────────────────────────────────────────────────────────
//
// createTable() in each table class makes the base schema (version 0, the
// schema before versioning), and must not change: a database at any version
// starts from it. Every later change is one step here, so a new database and
// an old one go through the same steps and end with the same schema. Add a
// step: write migrateToN() with its own SQL (not a createTable() that changed),
// add its case below, raise kSchemaVersion, and add a test in
// tests/db_migration_test.cpp.

int Database::schemaVersion() const
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("PRAGMA user_version;")) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

QStringList Database::columnsOf(const QString& table) const
{
    QStringList columns;
    QSqlQuery query(m_db);
    if (query.exec(QStringLiteral("PRAGMA table_info(%1);").arg(table))) {
        while (query.next()) {
            columns.append(query.value(1).toString()); // cid, name, type, notnull, dflt_value, pk
        }
    }
    return columns;
}

bool Database::upgrade(int from, UpgradeStats& stats)
{
    m_lastError.clear();
    for (int step = from + 1; step <= kSchemaVersion; ++step) {
        bool ok = false;
        // The case labels are schema versions, not magic numbers.
        // NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
        switch (step) {
        case 1: ok = migrateTo1(stats); break;
        case 2: ok = migrateTo2(stats); break;
        case 3: ok = migrateTo3(); break;
        case 4: ok = migrateTo4(stats); break;
        case 5: ok = migrateTo5(stats); break;
        case 6: ok = migrateTo6(stats); break;
        case 7: ok = migrateTo7(stats); break;
        case 8: ok = migrateTo8(stats); break;
        case 9: ok = migrateTo9(stats); break;
        case 10: ok = migrateTo10(stats); break;
        case 11: ok = migrateTo11(); break;
        case 12: ok = migrateTo12(); break;
        case 13: ok = migrateTo13(); break;
        case 14: ok = migrateTo14(); break;
        case 15: ok = migrateTo15(); break;
        case 16: ok = migrateTo16(); break;
        case 17: ok = migrateTo17(); break;
        case 18: ok = migrateTo18(); break;
        case 19: ok = migrateTo19(); break;
        case 20: ok = migrateTo20(); break;
        case 21: ok = migrateTo21(); break;
        case 22: ok = migrateTo22(); break;
        case 23: ok = migrateTo23(); break;
        case 24: ok = migrateTo24(); break;
        case 25: ok = migrateTo25(); break;
        default: m_lastError = QStringLiteral("there is no migration step %1.").arg(step); break;
        }
        // NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
        if (!ok) {
            m_lastError = QStringLiteral("step %1 failed: %2").arg(step).arg(m_lastError);
            return false;
        }
        qInfo() << "[Database] migration step" << step << "done";
    }
    if (from == kSchemaVersion) {
        return true;
    }
    QSqlQuery setVersion(m_db);
    const bool ok = setVersion.exec(QStringLiteral("PRAGMA user_version = %1;").arg(kSchemaVersion));
    if (!ok) {
        m_lastError = sqlText(setVersion.lastError());
    }
    setVersion.finish();
    return ok;
}

// Version 7 — the privacy rule (maintainer, 2026-10-29, #202-#204): a person
// with full access to the files must see nothing more than the UI shows.
// See removeBankIdentifiers().
bool Database::migrateTo7(UpgradeStats& stats)
{
    return removeBankIdentifiers(m_db, stats, m_lastError);
}

// The clean-up of step 7, also run on the copy made before the upgrade:
//   - account_hashes: the 64-character hashes go (an HMAC of the IBAN, which
//     a person can reverse by brute force). The account tags of #203 (one
//     byte) come again at the next import of each account. A tag can be on
//     two accounts, so the UNIQUE index of step 5 becomes a plain one.
//   - transactions: name and description lose the bank identifiers
//     (StatementSanitizer). A row without a bank reference gets the
//     fingerprint of its clean description (with the occurrence it had),
//     the one that an import gives it now; a row with a reference keeps its
//     fingerprint (reference and amount).
//   - balance checkpoints: an automatic note loses the file name of the
//     statement ("Auto — statement start (<file>)").
//   - category rules: a pattern that holds an identifier goes.
bool Database::removeBankIdentifiers(QSqlDatabase& db, UpgradeStats& stats, QString& error)
{
    const auto run = [&](const QString& sql) {
        QSqlQuery query(db);
        if (!query.exec(sql)) {
            error = sqlText(query.lastError());
            return false;
        }
        query.finish();
        return true;
    };

    // The copy made before an upgrade has the schema of its version: a table
    // or a column that this version does not have yet is not there.
    const auto columns = [&](const QString& table) {
        QStringList names;
        QSqlQuery info(db);
        if (info.exec(QStringLiteral("PRAGMA table_info(%1);").arg(table))) {
            while (info.next()) {
                names << info.value(1).toString();
            }
        }
        return names;
    };

    if (!columns(QStringLiteral("account_hashes")).isEmpty()) {
        {
            QSqlQuery count(db);
            if (count.exec(QStringLiteral("SELECT COUNT(*) FROM account_hashes;")) && count.next()) {
                stats.removedAccountHashes = count.value(0).toInt();
            }
        }
        if (!run(QStringLiteral("DELETE FROM account_hashes;"))
            || !run(QStringLiteral("DROP INDEX IF EXISTS idx_account_hashes_hash;"))
            || !run(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_account_hashes_hash ON account_hashes(hash);"))) {
            return false;
        }
    }

    const QStringList txColumns = columns(QStringLiteral("transactions"));
    const bool hasTransactions = txColumns.contains(QLatin1String("name"))
                                 && txColumns.contains(QLatin1String("description"));
    const bool hasFingerprint = txColumns.contains(QLatin1String("fingerprint"));

    // Transactions, account by account: the new fingerprints must stay unique
    // in their account (two rows that differed only by an identifier).
    struct Row {
        int id = 0;
        int accountId = 0;
        QString operationDate, confirmationDate, name, description, fingerprint;
        double debit = 0, credit = 0, balanceAfter = 0;
    };
    QVector<Row> rows;
    if (hasTransactions) {
        QSqlQuery select(db);
        if (!select.exec(QStringLiteral("SELECT id, account_id, operation_date, confirmation_date, name, description, "
                                        "debit, credit, balance_after, %1 FROM transactions "
                                        "ORDER BY account_id, id;")
                             .arg(hasFingerprint ? QStringLiteral("fingerprint") : QStringLiteral("''")))) {
            error = sqlText(select.lastError());
            return false;
        }
        while (select.next()) {
            Row row;
            row.id = select.value(0).toInt();
            row.accountId = select.value(1).toInt();
            row.operationDate = select.value(2).toString();
            row.confirmationDate = select.value(3).toString();
            row.name = select.value(4).toString();
            row.description = select.value(5).toString();
            row.debit = select.value(6).toDouble();
            row.credit = select.value(7).toDouble();
            row.balanceAfter = select.value(8).toDouble();
            row.fingerprint = select.value(9).toString();
            rows.append(row);
        }
    }
    constexpr int kMaxOccurrence = 50;
    QHash<int, QSet<QString>> taken; // account -> new fingerprints
    for (const Row& row : rows) {
        taken[row.accountId].insert(row.fingerprint);
    }
    QSqlQuery update(db);
    if (hasTransactions
        && !update.prepare(hasFingerprint
                               ? QStringLiteral("UPDATE transactions SET name = ?, description = ?, fingerprint = ? "
                                                "WHERE id = ?;")
                               : QStringLiteral("UPDATE transactions SET name = ?, description = ? WHERE id = ?;"))) {
        error = sqlText(update.lastError());
        return false;
    }
    for (const Row& row : rows) {
        const QString name = StatementSanitizer::clean(row.name);
        const QString description = StatementSanitizer::cleanStoredDescription(row.description);
        QString fingerprint = row.fingerprint;
        if (hasFingerprint && TransactionsTable::bankReference(row.description).isEmpty()
            && description != row.description) {
            // The occurrence of the old fingerprint (1 for most rows).
            int occurrence = 1;
            for (int k = 1; k <= kMaxOccurrence; ++k) {
                if (TransactionsTable::fingerprint(row.operationDate, row.confirmationDate, row.debit, row.credit,
                                                   row.balanceAfter, row.description, k) == row.fingerprint) {
                    occurrence = k;
                    break;
                }
            }
            QSet<QString>& inAccount = taken[row.accountId];
            inAccount.remove(row.fingerprint);
            for (int k = occurrence;; ++k) {
                fingerprint = TransactionsTable::fingerprint(row.operationDate, row.confirmationDate, row.debit,
                                                             row.credit, row.balanceAfter, description, k);
                if (!inAccount.contains(fingerprint)) {
                    break;
                }
            }
            inAccount.insert(fingerprint);
        }
        if (name == row.name && description == row.description && fingerprint == row.fingerprint) {
            continue;
        }
        update.addBindValue(Sql::text(name));
        update.addBindValue(Sql::text(description));
        if (hasFingerprint) {
            update.addBindValue(Sql::text(fingerprint));
        }
        update.addBindValue(row.id);
        if (!update.exec()) {
            error = sqlText(update.lastError());
            return false;
        }
        ++stats.cleanedRows;
    }
    update.finish();

    // The automatic notes: "Auto — statement start (<file name>)".
    if (columns(QStringLiteral("account_balance_checkpoints")).contains(QLatin1String("note"))
        && !run(QStringLiteral("UPDATE account_balance_checkpoints SET note = substr(note, 1, instr(note, ' (') - 1) "
                               "WHERE note LIKE 'Auto %statement%(%' AND instr(note, ' (') > 0;"))) {
        return false;
    }

    // Category rules whose pattern holds an identifier.
    if (columns(QStringLiteral("category_rules")).isEmpty()) {
        return true;
    }
    QStringList identifierPatterns;
    {
        QSqlQuery select(db);
        if (!select.exec(QStringLiteral("SELECT pattern FROM category_rules;"))) {
            error = sqlText(select.lastError());
            return false;
        }
        while (select.next()) {
            const QString pattern = select.value(0).toString();
            if (StatementSanitizer::hasIdentifier(pattern)) {
                identifierPatterns.append(pattern);
            }
        }
    }
    QSqlQuery remove(db);
    if (!remove.prepare(QStringLiteral("DELETE FROM category_rules WHERE pattern = ?;"))) {
        error = sqlText(remove.lastError());
        return false;
    }
    for (const QString& pattern : identifierPatterns) {
        remove.addBindValue(pattern);
        if (!remove.exec()) {
            error = sqlText(remove.lastError());
            return false;
        }
        ++stats.removedIdentifierRules;
    }
    remove.finish();
    return true;
}

// Version 8 — the net worth (#206): the column accounts.in_net_worth. Every
// account is in the net worth, as before.
bool Database::migrateTo8(UpgradeStats& stats)
{
    Q_UNUSED(stats)
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(accounts);"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    while (query.next()) {
        if (query.value(1).toString() == QLatin1String("in_net_worth")) {
            return true; // already there (a file of this version with an older user_version)
        }
    }
    if (!query.exec(QStringLiteral("ALTER TABLE accounts ADD COLUMN in_net_worth INTEGER NOT NULL DEFAULT 1;"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    return true;
}

// Version 11 — the assets of the investment accounts: the tables
// investment_assets and asset_operations (InvestmentAssetsTable,
// AssetOperationsTable). New tables only, so an older database keeps all its
// data.
bool Database::migrateTo11()
{
    if (!m_investmentAssetsTable.createTable() || !m_assetOperationsTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the tables of the investment assets (the application log has "
                                     "the SQLite error).");
        return false;
    }
    return true;
}

// Version 13 — the categories of the investment assets (maintainer request of
// 2026-12-16): the table asset_categories, and the column
// investment_assets.category (the name of the category, as text). The
// default categories come at the next start (AccountController, Defaults::
// AssetCategories); the assets of before have no category.
bool Database::migrateTo13()
{
    if (!m_assetCategoriesTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the asset categories (the application log has "
                                     "the SQLite error).");
        return false;
    }
    if (!columnsOf(QStringLiteral("investment_assets")).contains(QLatin1String("category"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE investment_assets ADD COLUMN category TEXT NOT NULL DEFAULT '';"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 14 — the link of an investment asset to an asset of the market data
// source (maintainer request of 2026-12-22): its code, its name and its
// currency. The assets of before have no link.
bool Database::migrateTo14()
{
    const QStringList existing = columnsOf(QStringLiteral("investment_assets"));
    for (const QString& column : {QStringLiteral("market_symbol"), QStringLiteral("market_name"),
                                  QStringLiteral("market_currency")}) {
        if (existing.contains(column)) {
            continue;
        }
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE investment_assets ADD COLUMN %1 TEXT NOT NULL DEFAULT '';").arg(column))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 15 — the daily online prices of the linked investment assets
// (maintainer request of 2026-12-22): the table asset_online_prices. It is
// empty after the upgrade; the Investments page fills it.
bool Database::migrateTo15()
{
    if (!m_assetOnlinePricesTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the online prices (the application log has the "
                                     "SQLite error).");
        return false;
    }
    return true;
}

// Version 16 — the region, the sector and the risk currency of an investment
// asset (maintainer request of 2026-12-23): three columns. They are empty
// after the upgrade. The user fills them on the "Asset Allocation" page.
bool Database::migrateTo16()
{
    const QStringList existing = columnsOf(QStringLiteral("investment_assets"));
    for (const QString& column : {QStringLiteral("region"), QStringLiteral("sector"), QStringLiteral("risk_currency")}) {
        if (existing.contains(column)) {
            continue;
        }
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE investment_assets ADD COLUMN %1 TEXT NOT NULL DEFAULT '';").arg(column))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 17 — the goals of the Forecast page (maintainer request of
// 2026-12-23): the table investment_goals. It is empty after the upgrade.
bool Database::migrateTo17()
{
    if (!m_investmentGoalsTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the goals (the application log has the SQLite error).");
        return false;
    }
    return true;
}

// Version 18 — an internal transfer can have a buy or a sell on its other side
// (maintainer request of 2026-12-26): the column asset_operations.transfer_id,
// the table transfer_refusals, and the column transactions.round_up. No buy and no sell has a link after the
// upgrade. The rows that the user refused before stay refused
// (transactions.transfer_id = -1).
bool Database::migrateTo18()
{
    if (!m_transferRefusalsTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the refused transfers (the application log has the "
                                     "SQLite error).");
        return false;
    }
    if (!columnsOf(QStringLiteral("asset_operations")).contains(QLatin1String("transfer_id"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE asset_operations ADD COLUMN transfer_id INTEGER NOT NULL DEFAULT 0;"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    if (!columnsOf(QStringLiteral("transactions")).contains(QLatin1String("round_up"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE transactions ADD COLUMN round_up INTEGER NOT NULL DEFAULT 0;"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 19 — the regular operations (maintainer request of 2026-12-26): the
// table regular_operations. It is empty after the upgrade.
bool Database::migrateTo19()
{
    if (!m_regularOperationsTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the regular operations (the application log has the SQLite error).");
        return false;
    }
    return true;
}

// Version 20 — the subcategories that are internal transfers: the column
// subcategories.is_transfer. No subcategory has it after the upgrade.
bool Database::migrateTo20()
{
    if (columnsOf(QStringLiteral("subcategories")).contains(QLatin1String("is_transfer"))) {
        return true;
    }
    QSqlQuery alter(m_db);
    if (!alter.exec(QStringLiteral("ALTER TABLE subcategories ADD COLUMN is_transfer INTEGER NOT NULL DEFAULT 0;"))) {
        m_lastError = sqlText(alter.lastError());
        return false;
    }
    return true;
}

// Version 21 — the rates and the ceiling of a savings account (maintainer
// request of 2026-12-26): the table savings_rates, and the column
// accounts.ceiling_cents. After the upgrade, no account has a rate, and each one
// keeps the legal ceiling of its type (NULL).
bool Database::migrateTo21()
{
    if (!m_savingsRatesTable.createTable()) {
        m_lastError = QStringLiteral("Cannot create the table of the savings rates (the application log has the "
                                     "SQLite error).");
        return false;
    }
    if (!columnsOf(QStringLiteral("accounts")).contains(QLatin1String("ceiling_cents"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE accounts ADD COLUMN ceiling_cents INTEGER;"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 22 — the projects (maintainer request of 2026-12-27): the four tables
// of the projects. They are empty after the upgrade: the projects of before were
// examples, and were not saved.
bool Database::migrateTo22()
{
    if (!m_projectsTable.createTables()) {
        m_lastError = QStringLiteral("Cannot create the tables of the projects (the application log has the SQLite error).");
        return false;
    }
    return true;
}

// Version 23 — the monthly income of a project (maintainer request of 2026-12-28):
// the column projects.income_cents. NULL: the income that the app calculates, as
// before.
bool Database::migrateTo23()
{
    if (!columnsOf(QStringLiteral("projects")).contains(QLatin1String("income_cents"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE projects ADD COLUMN income_cents INTEGER;"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 24 — the script of a project (maintainer request of 2026-12-28): the
// column projects.script has all of the project, but its income and its accounts.
// The lines, the loans, the name and the date of before become a script
// (db/ProjectUpgrade.h), then their tables and columns go away.
bool Database::migrateTo24()
{
    const QByteArray before = contentDigest();
    if (!m_projectsTable.moveToScripts()) {
        m_lastError = QStringLiteral("Cannot write the scripts of the projects (the application log has the SQLite error).");
        return false;
    }
    // The data are the same, but not their digest. The history of the sync files
    // gets the new one, so that this step does not look like a change of the user.
    const QByteArray after = contentDigest();
    QByteArrayList history = syncHistory();
    const qsizetype at = history.lastIndexOf(before);
    if (after != before && at >= 0) {
        history.insert(at + 1, after);
        if (!m_settingsTable.setValue(kSyncHistoryKey, QString::fromLatin1(history.join(' ')))) {
            m_lastError = QStringLiteral("Could not write the settings.");
            return false;
        }
    }
    return true;
}

// Version 25 — the tabs of the savings accounts (maintainer request of
// 2026-12-30): the colour of an account type ('': the default one of its name),
// and the place of an account in the lists (NULL: after the others, by id). The
// new columns are empty, so the data keep their digest (contentDigest()).
bool Database::migrateTo25()
{
    struct NewColumn {
        const char* table;
        const char* name;
        const char* type;
    };
    static constexpr std::array<NewColumn, 2> kColumns = {{
        { "account_types", "color", "TEXT NOT NULL DEFAULT ''" },
        { "accounts", "position", "INTEGER" },
    }};
    for (const NewColumn& column : kColumns) {
        if (columnsOf(QLatin1String(column.table)).contains(QLatin1String(column.name))) {
            continue;
        }
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3;")
                            .arg(QLatin1String(column.table), QLatin1String(column.name), QLatin1String(column.type)))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    return true;
}

// Version 12 — the kind of each account (maintainer decision of 2026-12-16):
// the column accounts.kind, a fixed list in the code (Data::AccountKind).
// Before, the app guessed the kind from the names of the type and the
// category; the step writes that guess once (Data::guessKindFromNames()), so
// no account changes its behaviour. An account with assets is an investment
// account, whatever its names. The log has the counts only (#205).
bool Database::migrateTo12()
{
    if (!columnsOf(QStringLiteral("accounts")).contains(QLatin1String("kind"))) {
        QSqlQuery alter(m_db);
        if (!alter.exec(QStringLiteral("ALTER TABLE accounts ADD COLUMN kind TEXT NOT NULL DEFAULT 'current';"))) {
            m_lastError = sqlText(alter.lastError());
            return false;
        }
    }
    QSqlQuery select(m_db);
    if (!select.exec(QStringLiteral(
            "SELECT a.id, a.type, a.category,"
            " EXISTS (SELECT 1 FROM investment_assets i WHERE i.account_id = a.id)"
            " FROM accounts a;"))) {
        m_lastError = sqlText(select.lastError());
        return false;
    }
    QVector<std::pair<int, Data::AccountKind>> kinds;
    while (select.next()) {
        const Data::AccountKind kind = select.value(3).toInt() != 0
            ? Data::AccountKind::Investment
            : Data::guessKindFromNames(select.value(1).toString(), select.value(2).toString());
        kinds.append({ select.value(0).toInt(), kind });
    }
    select.finish();
    QSqlQuery update(m_db);
    if (!update.prepare(QStringLiteral("UPDATE accounts SET kind = ? WHERE id = ?;"))) {
        m_lastError = sqlText(update.lastError());
        return false;
    }
    int investments = 0;
    int savings = 0;
    for (const auto& [accountId, kind] : std::as_const(kinds)) {
        update.addBindValue(Data::kindToString(kind));
        update.addBindValue(accountId);
        if (!update.exec()) {
            m_lastError = sqlText(update.lastError());
            return false;
        }
        investments += kind == Data::AccountKind::Investment ? 1 : 0;
        savings += kind == Data::AccountKind::Savings ? 1 : 0;
    }
    qInfo().noquote() << "[Database] migration step 12:" << kinds.size() << "account(s):" << investments
                      << "investment," << savings << "savings," << (kinds.size() - investments - savings) << "current";
    return true;
}

// Version 10 — the snapshots and asset_entries tables are removed (#112).
// They are from the first model of the app (one snapshot of the assets for
// each month). Nothing has read or written them since the app saves each
// transaction. A database from that time can have rows in them: the step
// counts them for the report, and the copy from before the upgrade keeps them.
// The log has the number of rows only, not their text (#205).
bool Database::migrateTo10(UpgradeStats& stats)
{
    QSqlQuery query(m_db);
    for (const char* table : {"asset_entries", "snapshots"}) {
        const QString name = QLatin1String(table);
        if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = '%1';").arg(name))
            || !query.next()) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        if (query.value(0).toInt() == 0) {
            continue; // a database made by this version never had the table
        }
        if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM %1;").arg(name)) || !query.next()) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        const int rows = query.value(0).toInt();
        stats.removedSnapshotRows += rows;
        query.finish();
        if (!query.exec(QStringLiteral("DROP TABLE %1;").arg(name))) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        qInfo().noquote() << "[Database] migration step 10: the table" << name << "is removed," << rows << "row(s)";
    }
    return true;
}

// Version 9 — internal transfers (#207): the column transactions.transfer_id
// (0: not decided, -1: not a transfer, > 0: the id of the transfer).
bool Database::migrateTo9(UpgradeStats& stats)
{
    Q_UNUSED(stats)
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(transactions);"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    while (query.next()) {
        if (query.value(1).toString() == QLatin1String("transfer_id")) {
            return true; // already there (a file of this version with an older user_version)
        }
    }
    if (!query.exec(QStringLiteral("ALTER TABLE transactions ADD COLUMN transfer_id INTEGER NOT NULL DEFAULT 0;"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    return true;
}

bool Database::removeBankIdentifiersInCopy(const QString& backupPath)
{
    static const QLatin1String kCopyConnection("finance_dashboard_privacy_copy");
    bool ok = false;
    {
        QSqlDatabase copy = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kCopyConnection);
        copy.setDatabaseName(backupPath);
        if (copy.open()) {
            UpgradeStats ignored;
            QSqlQuery pragma(copy);
            ok = pragma.exec(QStringLiteral("PRAGMA journal_mode = DELETE;")) && (pragma.finish(), true)
                 && pragma.exec(QStringLiteral("PRAGMA secure_delete = ON;")) && (pragma.finish(), true)
                 && copy.transaction() && removeBankIdentifiers(copy, ignored, m_lastError) && copy.commit();
            if (!ok) {
                if (m_lastError.isEmpty()) {
                    m_lastError = sqlText(copy.lastError());
                }
                copy.rollback();
            } else {
                QSqlQuery vacuum(copy);
                ok = vacuum.exec(QStringLiteral("VACUUM;"));
                if (!ok) {
                    m_lastError = sqlText(vacuum.lastError());
                }
                vacuum.finish();
            }
            copy.close();
        } else {
            m_lastError = sqlText(copy.lastError());
        }
    }
    QSqlDatabase::removeDatabase(kCopyConnection);
    return ok;
}

// Version 1 — an accounts table from before the "no IBAN / BIC / account
// number" decision (version.md, v0.2.0) can still have those columns and their
// plain-text values. Rebuild the table without them (SQLite's procedure for a
// schema change that ALTER TABLE cannot always do: new table, copy, drop,
// rename). No-op when the columns are not there.
bool Database::migrateTo1(UpgradeStats& stats)
{
    if (accountNumberColumns().isEmpty()) {
        return true;
    }
    const QStringList columns = columnsOf(QStringLiteral("accounts"));

    const QStringList keep = {QStringLiteral("id"), QStringLiteral("name"), QStringLiteral("type"),
                              QStringLiteral("category"), QStringLiteral("currency"), QStringLiteral("notes")};
    QStringList copied;
    for (const QString& column : keep) {
        if (columns.contains(column, Qt::CaseInsensitive)) {
            copied.append(column);
        }
    }
    // AUTOINCREMENT: the new table takes over the counter of the old one
    // (RENAME moved its sqlite_sequence row), so that the id of a deleted
    // account is never given to a new one.
    QSqlQuery query(m_db);
    const bool ok =
        query.exec(QStringLiteral("ALTER TABLE accounts RENAME TO accounts_before_v1;")) &&
        m_accountsTable.createTable() &&
        query.exec(QStringLiteral("INSERT INTO accounts (%1) SELECT %1 FROM accounts_before_v1;")
                       .arg(copied.join(QStringLiteral(", ")))) &&
        query.exec(QStringLiteral(
            "UPDATE sqlite_sequence SET seq = MAX(seq, COALESCE("
            " (SELECT seq FROM sqlite_sequence WHERE name = 'accounts_before_v1'), 0))"
            " WHERE name = 'accounts';")) &&
        query.exec(QStringLiteral(
            "INSERT INTO sqlite_sequence (name, seq)"
            " SELECT 'accounts', seq FROM sqlite_sequence WHERE name = 'accounts_before_v1'"
            " AND NOT EXISTS (SELECT 1 FROM sqlite_sequence WHERE name = 'accounts');")) &&
        query.exec(QStringLiteral("DROP TABLE accounts_before_v1;"));
    if (!ok) {
        m_lastError = sqlText(query.lastError());
    }
    stats.droppedAccountNumbers = ok;
    return ok;
}

// Version 2 — one fingerprint per transaction (TransactionsTable), unique
// per account, so that a statement row is saved only once. Existing rows get
// their fingerprint from their stored values. The duplicates that re-imports
// saved before this version are removed (open() saved a copy first).
// Maintainer decision (2026-10-18): of each row, the copy with a category
// stays, then the one with a subcategory, then the oldest one. The removed
// copies that differ from the one that stays are counted and logged.
bool Database::migrateTo2(UpgradeStats& stats)
{
    QSqlQuery query(m_db);
    if (!columnsOf(QStringLiteral("transactions")).contains(QStringLiteral("fingerprint"), Qt::CaseInsensitive) &&
        !query.exec(QStringLiteral("ALTER TABLE transactions ADD COLUMN fingerprint TEXT NOT NULL DEFAULT '';"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }

    // Read every row first, then write: no UPDATE while the SELECT is open.
    struct Row { int id; QString fingerprint; };
    QVector<Row> rows;
    {
        QSqlQuery select(m_db);
        if (!select.exec(QStringLiteral("SELECT id, operation_date, confirmation_date, debit, credit,"
                                        " balance_after, description FROM transactions;"))) {
            m_lastError = sqlText(select.lastError());
            return false;
        }
        while (select.next()) {
            rows.append({select.value(0).toInt(),
                         TransactionsTable::fingerprint(select.value(1).toString(), select.value(2).toString(),
                                                        select.value(3).toDouble(), select.value(4).toDouble(),
                                                        select.value(5).toDouble(), select.value(6).toString())});
        }
    }
    QSqlQuery update(m_db);
    if (!update.prepare(QStringLiteral("UPDATE transactions SET fingerprint = ? WHERE id = ?;"))) {
        m_lastError = sqlText(update.lastError());
        return false;
    }
    for (const Row& row : rows) {
        update.addBindValue(row.fingerprint);
        update.addBindValue(row.id);
        if (!update.exec()) {
            m_lastError = sqlText(update.lastError());
            return false;
        }
    }

    // rank 1: the copy that stays.
    static const QString kRanked = QStringLiteral(
        "WITH ranked AS (SELECT *, ROW_NUMBER() OVER (PARTITION BY account_id, fingerprint"
        " ORDER BY (category <> '') DESC, (subcategory <> '') DESC, id) AS copy_rank FROM transactions) ");

    {
        QSqlQuery differ(m_db);
        if (!differ.exec(kRanked + QStringLiteral(
                "SELECT r.id, k.id, r.operation_date, r.description, r.category, r.subcategory, r.name,"
                " r.confirmation_date, r.balance_after, k.operation_date"
                " FROM ranked r JOIN ranked k ON k.account_id = r.account_id AND k.fingerprint = r.fingerprint"
                " AND k.copy_rank = 1"
                " WHERE r.copy_rank > 1 AND (r.category IS NOT k.category OR r.subcategory IS NOT k.subcategory"
                " OR r.name IS NOT k.name OR r.operation_date IS NOT k.operation_date"
                " OR r.confirmation_date IS NOT k.confirmation_date OR r.balance_after IS NOT k.balance_after);"))) {
            m_lastError = sqlText(differ.lastError());
            return false;
        }
        while (differ.next()) {
            ++stats.removedWithOtherValues;
            // Same reference and amount, another operation date: see
            // TransactionsTable::kReusedReferenceIssueUrl.
            if (!TransactionsTable::bankReference(differ.value(3).toString()).isEmpty() &&
                differ.value(2).toString() != differ.value(9).toString()) {
                ++stats.reusedReferences;
            }
            // Ids only: no statement data in the log (#205).
            qInfo().noquote() << QStringLiteral("[Database] duplicate transaction %1 removed (transaction %2 "
                                                "stays)")
                                     .arg(differ.value(0).toString(), differ.value(1).toString());
        }
    }

    if (!query.exec(kRanked + QStringLiteral(
            "DELETE FROM transactions WHERE id IN (SELECT id FROM ranked WHERE copy_rank > 1);"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    stats.removedDuplicates = query.numRowsAffected();

    if (!query.exec(QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS idx_transactions_fingerprint"
                                   " ON transactions(account_id, fingerprint);"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    return true;
}

// Version 3 — a settings table (key, value) for the state of the app that
// belongs to the database file (#37). Before it, the controllers took an
// empty table for a first run and wrote their default data again: after
// "Reset Database", at the next start. A database that already has data was
// already given its defaults (or its own data): record it, so that they do
// not come back once its tables are emptied. A new database (all tables
// empty) gets no record: the controllers write the defaults on its first run.
// resetAll() runs every step again on its new empty tables, and keeps this
// table: IF NOT EXISTS, and the records stay.
bool Database::migrateTo3()
{
    QSqlQuery query(m_db);
    const std::array<QString, 3> statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS settings ("
                       "  key   TEXT NOT NULL PRIMARY KEY,"
                       "  value TEXT NOT NULL"
                       ");"),
        QStringLiteral("INSERT OR IGNORE INTO settings (key, value)"
                       " SELECT 'seeded.categories', '1' WHERE EXISTS (SELECT 1 FROM categories);"),
        QStringLiteral("INSERT OR IGNORE INTO settings (key, value)"
                       " SELECT 'seeded.accounts', '1' WHERE EXISTS (SELECT 1 FROM accounts)"
                       " OR EXISTS (SELECT 1 FROM account_types) OR EXISTS (SELECT 1 FROM account_categories);"),
    };
    for (const QString& statement : statements) {
        if (!query.exec(statement)) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
    }
    return true;
}

// Version 4 — every stored amount is rounded to the cent (#33). Since this
// version, the app rounds each amount before it writes it (utils/Money.h).
// Before, an amount typed in a dialog (12.344) or a reconciliation adjustment
// (a difference of two doubles: 0.00999999999999995) could keep more
// decimals. The rounding keeps the cents that the fingerprints use, so the
// fingerprints and their UNIQUE index do not change. A new or reset database
// has no rows: nothing changes.
bool Database::migrateTo4(UpgradeStats& stats)
{
    return roundAmountsToCents(QStringLiteral("transactions"),
                               {QStringLiteral("debit"), QStringLiteral("credit"), QStringLiteral("balance_after")},
                               stats.roundedRows)
           && roundAmountsToCents(QStringLiteral("account_balance_checkpoints"), {QStringLiteral("balance")},
                                  stats.roundedRows);
}

bool Database::roundAmountsToCents(const QString& table, const QStringList& columns, int& changedRows)
{
    // Read every row first, then write the changed ones: no UPDATE while the
    // SELECT is still open.
    struct Change {
        qint64 id = 0;
        QVector<double> values;
    };
    QVector<Change> changes;
    QSqlQuery select(m_db);
    if (!select.exec(QStringLiteral("SELECT id, %1 FROM %2;").arg(columns.join(QStringLiteral(", ")), table))) {
        m_lastError = sqlText(select.lastError());
        return false;
    }
    while (select.next()) {
        Change change;
        change.id = select.value(0).toLongLong();
        bool changed = false;
        for (qsizetype column = 0; column < columns.size(); ++column) {
            const double stored = select.value(static_cast<int>(column) + 1).toDouble();
            const double rounded = Money::roundToCents(stored);
            // An exact comparison on purpose: any other value is rewritten.
            changed = changed || rounded != stored;
            change.values.append(rounded);
        }
        if (changed) {
            changes.append(change);
        }
    }
    select.finish();
    if (changes.isEmpty()) {
        return true;
    }

    QStringList assignments;
    for (const QString& column : columns) {
        assignments.append(column + QStringLiteral(" = ?"));
    }
    QSqlQuery update(m_db);
    if (!update.prepare(QStringLiteral("UPDATE %1 SET %2 WHERE id = ?;")
                            .arg(table, assignments.join(QStringLiteral(", "))))) {
        m_lastError = sqlText(update.lastError());
        return false;
    }
    for (const Change& change : changes) {
        for (const double value : change.values) {
            update.addBindValue(value);
        }
        update.addBindValue(change.id);
        if (!update.exec()) {
            m_lastError = sqlText(update.lastError());
            return false;
        }
    }
    update.finish();
    changedRows += static_cast<int>(changes.size());
    return true;
}

// Version 5 — an account hash belongs to one account, in lower case (#47).
// SQLite compares text with its case, but the import compared the hashes
// without it: a hash typed in upper case was not found, and Save added a
// second link. And several accounts could have one hash: the import always
// suggested the first one, also after the user picked another one. For each
// hash (in lower case), this step keeps its most recent link (the highest
// id: the last link that a save or the user made) and removes the others,
// then writes the hashes in lower case. The index on `hash` becomes UNIQUE,
// with the name of createTable(), so that createTable() does not create the
// old index again. The UNIQUE(account_id, hash) of the table stays: SQLite
// cannot drop it without a rebuild, and the new index includes it.
bool Database::migrateTo5(UpgradeStats& stats)
{
    // The stored form of AccountHashing::storedForm(): no white space around
    // it, in lower case. SQLite trim() removes spaces only, unless it gets
    // the characters to remove.
    const QString stored = QStringLiteral("lower(trim(hash, ' ' || char(9, 10, 11, 12, 13)))");

    // Count and log the links to other accounts that go: only the
    // fingerprints (a typed value that is not one never matched), with the
    // ids of the accounts and without the hashes (#205).
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT account_id, %1 FROM account_hashes ORDER BY id;").arg(stored))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    QHash<QString, int> keptAccount; // hash -> the account of its most recent link
    QVector<std::pair<QString, int>> links; // (hash, account), in id order
    while (query.next()) {
        const int account = query.value(0).toInt();
        const QString hash = query.value(1).toString();
        keptAccount.insert(hash, account); // ORDER BY id: the last one stays
        links.append({hash, account});
    }
    query.finish();
    QSet<QString> removed; // "hash/account": an account can have a hash in two cases
    for (const auto& [hash, account] : links) {
        const int kept = keptAccount.value(hash);
        const QString link = hash + QLatin1Char('/') + QString::number(account);
        if (account == kept || !AccountHashing::isFingerprint(hash) || removed.contains(link)) {
            continue;
        }
        removed.insert(link);
        qInfo().noquote() << "[Database] migration step 5: the account" << account
                          << "loses an account hash that the account" << kept << "keeps";
    }
    stats.removedHashLinks = static_cast<int>(removed.size());

    const std::array<QString, 4> statements = {
        QStringLiteral("DELETE FROM account_hashes WHERE id NOT IN"
                       " (SELECT MAX(id) FROM account_hashes GROUP BY %1);").arg(stored),
        QStringLiteral("UPDATE account_hashes SET hash = %1 WHERE hash <> %1;").arg(stored),
        QStringLiteral("DROP INDEX IF EXISTS idx_account_hashes_hash;"),
        QStringLiteral("CREATE UNIQUE INDEX idx_account_hashes_hash ON account_hashes(hash);"),
    };
    for (const QString& statement : statements) {
        if (!query.exec(statement)) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
    }
    return true;
}

namespace {

// A stored category rule, for step 6.
struct StoredRule {
    qint64  id = 0;
    QString pattern;
    QString category;
    QString subcategory;
    QString normalized; // normalize() of the pattern
};

// The writes of step 6: the rules in `removed` go, the rules in `rewritten`
// get their normalized pattern. On a failure, `error` is the SQLite error.
bool writeRuleChanges(QSqlQuery& query, const QVector<qint64>& removed, const QVector<const StoredRule*>& rewritten,
                      QString& error)
{
    if (!query.prepare(QStringLiteral("DELETE FROM category_rules WHERE id = ?;"))) {
        error = sqlText(query.lastError());
        return false;
    }
    for (const qint64 ruleId : removed) {
        query.addBindValue(ruleId);
        if (!query.exec()) {
            error = sqlText(query.lastError());
            return false;
        }
    }
    // Two passes, so that the UNIQUE pattern never sees two rules with one
    // value: first a value that no key can be (U+001F, the unit separator,
    // and the id), then the new pattern.
    constexpr char16_t kUnitSeparator = 0x1F;
    if (!query.prepare(QStringLiteral("UPDATE category_rules SET pattern = ? WHERE id = ?;"))) {
        error = sqlText(query.lastError());
        return false;
    }
    for (const bool lastPass : {false, true}) {
        for (const StoredRule* rule : rewritten) {
            query.addBindValue(lastPass ? rule->normalized : QChar(kUnitSeparator) + QString::number(rule->id));
            query.addBindValue(rule->id);
            if (!query.exec()) {
                error = sqlText(query.lastError());
                return false;
            }
        }
    }
    query.finish();
    return true;
}

} // namespace

// Version 6 — the patterns of the category rules are normalized again (#40,
// #55). A pattern is a key of Predict::LabelNormalizer::normalize(), and the
// keys of this version are different: short names keep their own key
// ("H&M", "AS24"), ligatures are folded, month names, masked card numbers and
// the English boilerplate go, and a label with only boilerplate has no key.
// normalize() of a key gives the key, so the step normalizes each pattern
// again:
//   - an empty result: the pattern had only generic words ("CARD PAYMENT",
//     which caught every short merchant), and the rule goes;
//   - two or more patterns with one result and one category: the most
//     recent rule (the highest id) stays, as for the ties of the predictor
//     (#51), with its subcategory;
//   - two or more patterns with one result and different categories
//     ("TRANSFER TO JOHN DOE" for the rent paid, "RECEIVED FROM JOHN DOE"
//     for a refund: both are "JOHN DOE" now): the rules go. One rule cannot
//     give two categories, and the most recent rule would give its category
//     to the rows of the other one, with full confidence;
//   - another result: the pattern is rewritten.
// The application log gives the id of each changed rule. The step calls the normalizer of
// the build that runs it, so the patterns are the keys of that build: a rule
// that the user teaches after the upgrade gets the same pattern. A later
// change of the keys needs a new step that does this again, for the files
// that are already at version 6 (see LabelNormalizer.h).
bool Database::migrateTo6(UpgradeStats& stats)
{
    QVector<StoredRule> rules;
    QHash<QString, QVector<int>> groups; // normalized pattern -> indexes in `rules`, in id order
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT id, pattern, category, subcategory FROM category_rules ORDER BY id;"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    while (query.next()) {
        StoredRule rule;
        rule.id = query.value(0).toLongLong();
        rule.pattern = query.value(1).toString();
        rule.category = query.value(2).toString();
        rule.subcategory = query.value(3).toString();
        rule.normalized = Predict::LabelNormalizer::normalize(rule.pattern).key;
        if (!rule.normalized.isEmpty()) {
            groups[rule.normalized].append(static_cast<int>(rules.size()));
        }
        rules.append(rule);
    }
    query.finish();

    QVector<qint64> removed;
    QVector<const StoredRule*> rewritten;
    for (const StoredRule& rule : rules) {
        if (rule.normalized.isEmpty()) {
            removed.append(rule.id);
            ++stats.removedGenericRules;
            qInfo().noquote() << "[Database] migration step 6: the category rule" << rule.id
                              << "is removed: it has only generic words";
            continue;
        }
        const QVector<int>& group = *groups.constFind(rule.normalized); // each rule with a key is in its group
        const bool oneCategory = std::all_of(group.cbegin(), group.cend(), [&rules, &rule](int index) {
            return rules.at(index).category == rule.category;
        });
        const StoredRule& newest = rules.at(group.constLast());
        if (!oneCategory) {
            removed.append(rule.id);
            ++stats.conflictingRules;
            qInfo().noquote() << "[Database] migration step 6: the category rule" << rule.id
                              << "is removed: a rule with another category gets the same pattern";
        } else if (newest.id != rule.id) {
            removed.append(rule.id);
            ++stats.mergedRules;
            qInfo().noquote() << "[Database] migration step 6: the category rule" << rule.id
                              << "is merged with the newer rule" << newest.id;
        } else if (rule.normalized != rule.pattern) {
            rewritten.append(&rule);
            ++stats.rewrittenRules;
            qInfo().noquote() << "[Database] migration step 6: the category rule" << rule.id
                              << "gets a new pattern";
        }
    }
    return writeRuleChanges(query, removed, rewritten, m_lastError);
}

bool    Database::isOpen()     const { return m_db.isOpen(); }
QString Database::lastError()  const { return m_lastError; }

// ── Categories ──────────────────────────────────────────────────────────────────

QVector<Data::Category> Database::loadCategories() const
{
    QVector<Data::Category> cats = m_categoriesTable.all();
    for (Data::Category& cat : cats) {
        cat.subcategories = m_subcategoriesTable.allForCategory(cat.id);
    }
    return cats;
}

namespace {
// A name (of a category, a subcategory, an account, an account type or an
// account category), the currency of an account, an account hash and its
// source, and a checkpoint date are required. An empty one is refused before
// any write, with a message in lastError(): a null QString would fail the
// write, and an empty name would be written, or a rename would empty every row
// that uses the name (#34, #125).
bool hasText(const QString& value)
{
    return !value.trimmed().isEmpty();
}

// A hash that the user typed must be a fingerprint as the app computes it:
// only such a value can match a statement (#47).
constexpr const char* kNotAFingerprint = QT_TRANSLATE_NOOP("Database", "An account tag has 2 hexadecimal characters (0-9, a-f).");

// An amount must be a number, not larger than Money::kMaxAmount (#33): the
// app rounds amounts to the cent before it writes them. Refused before any
// write, as an empty name.
constexpr const char* kInvalidAmount = QT_TRANSLATE_NOOP("Database", "An amount is not a number, or it is too large.");
constexpr const char* kNoImportToInvestment = QT_TRANSLATE_NOOP("Database", "An investment account has no transactions: pick a current or savings account for this statement.");

bool hasValidAmounts(const QVector<Data::Transaction>& txs)
{
    return std::all_of(txs.cbegin(), txs.cend(), [](const Data::Transaction& transaction) {
        return Money::isValid(transaction.debit) && Money::isValid(transaction.credit)
               && Money::isValid(transaction.balanceAfter);
    });
}
} // namespace

int Database::addCategory(const QString& name, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    return m_categoriesTable.insert(name, color);
}

// A rename reaches every row that uses the name (#34): transactions and
// category rules keep the category and subcategory names as text, accounts
// keep their type and category names as text. Each rename runs in one SQL
// transaction: all the rows change, or none.
bool Database::renameCategory(int categoryId, const QString& newName)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(newName)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    const QVector<Data::Category> categories = loadCategories();
    const auto category = std::find_if(categories.cbegin(), categories.cend(),
                                       [categoryId](const Data::Category& c) { return c.id == categoryId; });
    if (category == categories.cend()) {
        m_lastError = QCoreApplication::translate("Database", "No category with id %1.").arg(categoryId);
        return false;
    }
    const QString oldName = category->name;
    return inTransaction(QStringLiteral("renameCategory"), [&]() {
        return m_categoriesTable.rename(categoryId, newName)
            && m_transactionsTable.renameCategory(oldName, newName)
            && m_categoryRulesTable.renameCategory(oldName, newName);
    });
}

bool Database::setCategoryColor(int categoryId, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_categoriesTable.setColor(categoryId, color);
}

bool Database::removeCategory(int categoryId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }

    // Manual cascade: subcategories first, then the category row itself —
    // one "delete-then-insert" transaction.
    return inTransaction(QStringLiteral("removeCategory"), [this, categoryId]() {
        return m_subcategoriesTable.removeForCategory(categoryId) && m_categoriesTable.remove(categoryId);
    });
}

int Database::addSubcategory(int categoryId, const QString& name, const QString& color, bool internalTransfer)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    return m_subcategoriesTable.insert(categoryId, name, color, internalTransfer);
}

bool Database::renameSubcategory(int subcategoryId, const QString& newName)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(newName)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    QString categoryName;
    QString oldName;
    bool found = false;
    for (const Data::Category& category : loadCategories()) {
        for (const Data::Subcategory& subcategory : category.subcategories) {
            if (subcategory.id == subcategoryId) {
                categoryName = category.name;
                oldName = subcategory.name;
                found = true;
            }
        }
    }
    if (!found) {
        m_lastError = QCoreApplication::translate("Database", "No subcategory with id %1.").arg(subcategoryId);
        return false;
    }
    return inTransaction(QStringLiteral("renameSubcategory"), [&]() {
        return m_subcategoriesTable.rename(subcategoryId, newName)
            && m_transactionsTable.renameSubcategory(categoryName, oldName, newName)
            && m_categoryRulesTable.renameSubcategory(categoryName, oldName, newName);
    });
}

bool Database::setSubcategoryColor(int subcategoryId, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_subcategoriesTable.setColor(subcategoryId, color);
}

bool Database::setSubcategoryTransfer(int subcategoryId, bool on)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_subcategoriesTable.setInternalTransfer(subcategoryId, on);
}

bool Database::removeSubcategory(int subcategoryId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_subcategoriesTable.remove(subcategoryId);
}

// ── Accounts ──────────────────────────────────────────────────────────────────

QVector<Data::Account> Database::loadAccounts() const
{
    QVector<Data::Account> accs = m_accountsTable.all();
    for (Data::Account& acc : accs) {
        acc.hashes = m_accountHashesTable.allForAccount(acc.id);
    }
    return accs;
}

int Database::addAccount(const QString& name, const QString& type, const QString& category,
                          const QString& currency, const QString& notes, Data::AccountKind kind)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    if (!hasText(currency)) { m_lastError = QCoreApplication::translate("Database", "The currency is empty."); return -1; }
    return m_accountsTable.insert(name, type, category, currency, notes, kind);
}

bool Database::updateAccount(int accountId, const QString& name, const QString& type, const QString& category,
                              const QString& currency, const QString& notes, Data::AccountKind kind)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    if (!hasText(currency)) { m_lastError = QCoreApplication::translate("Database", "The currency is empty."); return false; }
    const QString blocker = kindChangeBlocker(accountId, kind);
    if (!blocker.isEmpty()) {
        m_lastError = blocker;
        return false;
    }
    return m_accountsTable.update(accountId, name, type, category, currency, notes, kind);
}

Data::AccountKind Database::accountKindOf(int accountId) const
{
    if (!isOpen()) {
        return Data::AccountKind::Current;
    }
    const QVector<Data::Account> accounts = m_accountsTable.all();
    const auto account = std::find_if(accounts.cbegin(), accounts.cend(),
        [accountId](const Data::Account& a) { return a.id == accountId; });
    return account != accounts.cend() ? account->kind : Data::AccountKind::Current;
}

QString Database::kindChangeBlocker(int accountId, Data::AccountKind kind) const
{
    if (!isOpen()) {
        return {};
    }
    const Data::AccountKind current = accountKindOf(accountId);
    if (current == kind) {
        return {};
    }
    if (current == Data::AccountKind::Investment && !loadInvestmentAssets(accountId).isEmpty()) {
        return QCoreApplication::translate("Database",
            "The account has assets. Remove its assets on the Investments page before you change its kind.");
    }
    if (kind == Data::AccountKind::Investment && transactionCountForAccount(accountId) > 0) {
        return QCoreApplication::translate("Database",
            "The account has transactions. An investment account has no transactions: clear them on the "
            "Database Management page before you change its kind.");
    }
    return {};
}

bool Database::setAccountInNetWorth(int accountId, bool inNetWorth)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!m_accountsTable.setInNetWorth(accountId, inNetWorth)) {
        m_lastError = QCoreApplication::translate("Database", "Could not change the net worth of the account.");
        return false;
    }
    return true;
}

bool Database::setAccountCeiling(int accountId, std::optional<qint64> cents)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if ((cents && *cents < 0) || !m_accountsTable.setCeiling(accountId, cents)) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the ceiling of the account.");
        return false;
    }
    return true;
}

bool Database::setAccountOrder(const QVector<int>& accountIds)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    QVector<int> known;
    for (const Data::Account& account : m_accountsTable.all()) {
        known.append(account.id);
    }
    if (!std::is_permutation(accountIds.cbegin(), accountIds.cend(), known.cbegin(), known.cend())) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the order of the accounts.");
        return false;
    }
    return inTransaction(QStringLiteral("setAccountOrder"), [&]() {
        int position = 0;
        return std::all_of(accountIds.cbegin(), accountIds.cend(), [&](int accountId) {
            return m_accountsTable.setPosition(accountId, ++position);
        });
    });
}

QVector<Data::SavingsRate> Database::loadSavingsRates(int accountId) const
{
    if (!isOpen()) { return {}; }
    return m_savingsRatesTable.allForAccount(accountId);
}

int Database::addSavingsRate(const Data::SavingsRate& rate)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    const int id = Data::isValidSavingsRate(rate) ? m_savingsRatesTable.insert(rate) : -1;
    if (id < 0) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the rate.");
    }
    return id;
}

bool Database::updateSavingsRate(const Data::SavingsRate& rate)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = Data::isValidSavingsRate(rate) && m_savingsRatesTable.update(rate);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the rate.");
    }
    return ok;
}

bool Database::removeSavingsRate(int rateId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = m_savingsRatesTable.remove(rateId);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not remove the rate.");
    }
    return ok;
}

bool Database::removeAccount(int accountId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }

    // Manual cascade: hashes, transactions, and balance checkpoints first,
    // then the account row itself — same "delete-then-insert" transaction
    // style as removeCategory().
    return inTransaction(QStringLiteral("removeAccount"), [this, accountId]() {
        return m_accountHashesTable.removeForAccount(accountId)      &&
               m_transactionsTable.removeForAccount(accountId)       &&
               m_balanceCheckpointsTable.removeForAccount(accountId) &&
               m_regularOperationsTable.removeForAccount(accountId)  &&
               m_assetOperationsTable.removeForAccount(accountId)    &&
               m_assetOnlinePricesTable.removeForAccount(accountId)  &&
               m_investmentAssetsTable.removeForAccount(accountId)   &&
               m_savingsRatesTable.removeForAccount(accountId)       &&
               m_projectsTable.removeForAccount(accountId)           &&
               m_accountsTable.remove(accountId);
    });
}

int Database::addAccountHash(int accountId, const QString& hash, const QString& source)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(hash)) { m_lastError = QCoreApplication::translate("Database", "The account hash is empty."); return -1; }
    if (!hasText(source)) { m_lastError = QCoreApplication::translate("Database", "The source of the account hash is empty."); return -1; }
    const QString stored = AccountHashing::storedForm(hash);
    if (!AccountHashing::isTag(stored)) { m_lastError = QCoreApplication::translate("Database", kNotAFingerprint); return -1; }
    // A tag can be on two accounts (#203), once on each.
    if (m_accountHashesTable.existsForAccount(accountId, stored)) {
        m_lastError = QCoreApplication::translate("Database", "The account already has this tag.");
        return -1;
    }
    const int hashId = m_accountHashesTable.insert(accountId, stored, source);
    if (hashId < 0) {
        m_lastError = QCoreApplication::translate("Database", "Could not add the account hash.");
    }
    return hashId;
}

bool Database::linkAccountHash(int accountId, const QString& hash, const QString& source, const QString& legacyHash)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(source)) { m_lastError = QCoreApplication::translate("Database", "The source of the account hash is empty."); return false; }
    if (legacyHash.isEmpty()) {
        return linkHashTo(accountId, hash, source);
    }
    return inTransaction(QStringLiteral("linkAccountHash"), [&]() {
        return removeLegacyHash(accountId, legacyHash) && linkHashTo(accountId, hash, source);
    });
}

bool Database::removeLegacyHash(int accountId, const QString& legacyHash)
{
    const int owner = m_accountHashesTable.accountOf(legacyHash);
    if (owner < 0) {
        return true; // no account has it
    }
    if (!m_accountHashesTable.removeHash(legacyHash)) {
        m_lastError = QCoreApplication::translate("Database", "Could not replace the old account fingerprint.");
        return false;
    }
    if (owner != accountId) {
        qInfo().noquote() << "[Database] the old account fingerprint (from before #50) moves from the account"
                          << owner << "to the account" << accountId;
    }
    return true;
}

// The two strings are a hash and a literal source ("auto"/"manual"), as in
// AccountHashesTable::insert(): not easily swapped.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
bool Database::linkHashTo(int accountId, const QString& hash, const QString& source)
{
    const QString stored = AccountHashing::storedForm(hash);
    if (!AccountHashing::isTag(stored)) {
        m_lastError = QCoreApplication::translate("Database", kNotAFingerprint);
        return false;
    }
    // A tag can be on two accounts (#203): it does not move, the account gets
    // it too.
    if (m_accountHashesTable.existsForAccount(accountId, stored)) {
        return true; // already linked
    }
    if (m_accountHashesTable.insert(accountId, stored, source) < 0) {
        m_lastError = QCoreApplication::translate("Database", "Could not link the account fingerprint.");
        return false;
    }
    return true;
}

bool Database::removeAccountHash(int hashId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_accountHashesTable.remove(hashId);
}

bool Database::accountHasHash(int accountId, const QString& hash) const
{
    if (!isOpen()) { return false; }
    return m_accountHashesTable.existsForAccount(accountId, hash);
}

QString Database::accountName(int accountId) const
{
    QSqlQuery query(m_db);
    if (!query.prepare(QStringLiteral("SELECT name FROM accounts WHERE id = ?;"))) {
        return QString::number(accountId);
    }
    query.addBindValue(accountId);
    return query.exec() && query.next() ? query.value(0).toString() : QString::number(accountId);
}

int Database::accountOfHash(const QString& hash) const
{
    if (!isOpen()) { return -1; }
    return m_accountHashesTable.accountOf(hash);
}

// ── Account categories ────────────────────────────────────────────────────────

QVector<Data::AccountCategory> Database::loadAccountCategories() const
{
    return m_accountCategoriesTable.all();
}

int Database::addAccountCategory(const QString& name, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    return m_accountCategoriesTable.insert(name, color);
}

bool Database::renameAccountCategory(int accountCategoryId, const QString& newName)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(newName)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    const QVector<Data::AccountCategory> categories = loadAccountCategories();
    const auto category = std::find_if(categories.cbegin(), categories.cend(),
        [accountCategoryId](const Data::AccountCategory& c) { return c.id == accountCategoryId; });
    if (category == categories.cend()) {
        m_lastError = QCoreApplication::translate("Database", "No account category with id %1.").arg(accountCategoryId);
        return false;
    }
    const QString oldName = category->name;
    return inTransaction(QStringLiteral("renameAccountCategory"), [&]() {
        return m_accountCategoriesTable.rename(accountCategoryId, newName)
            && m_accountsTable.renameCategory(oldName, newName);
    });
}

bool Database::setAccountCategoryColor(int accountCategoryId, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_accountCategoriesTable.setColor(accountCategoryId, color);
}

bool Database::removeAccountCategory(int accountCategoryId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_accountCategoriesTable.remove(accountCategoryId);
}

// ── Account types ─────────────────────────────────────────────────────────────

QVector<Data::AccountType> Database::loadAccountTypes() const
{
    return m_accountTypesTable.all();
}

int Database::addAccountType(const QString& name)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    return m_accountTypesTable.insert(name);
}

bool Database::renameAccountType(int typeId, const QString& newName)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(newName)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    const QVector<Data::AccountType> types = loadAccountTypes();
    const auto type = std::find_if(types.cbegin(), types.cend(),
                                   [typeId](const Data::AccountType& t) { return t.id == typeId; });
    if (type == types.cend()) {
        m_lastError = QCoreApplication::translate("Database", "No account type with id %1.").arg(typeId);
        return false;
    }
    const QString oldName = type->name;
    return inTransaction(QStringLiteral("renameAccountType"), [&]() {
        return m_accountTypesTable.rename(typeId, newName)
            && m_accountsTable.renameType(oldName, newName);
    });
}

bool Database::setAccountTypeColor(int typeId, const QString& color)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_accountTypesTable.setColor(typeId, color);
}

bool Database::inTransaction(const QString& what, const std::function<bool()>& steps)
{
    if (!m_db.transaction()) {
        m_lastError = QStringLiteral("%1: cannot start a transaction: %2").arg(what, m_db.lastError().text());
        qWarning() << "[Database]" << m_lastError;
        return false;
    }
    // A step that fails can say why in m_lastError: the message keeps it.
    m_lastError.clear();
    if (!steps()) {
        const QString detail = m_lastError;
        m_db.rollback();
        m_lastError = detail.isEmpty()
            ? QStringLiteral("%1 failed: rolled back, nothing changed.").arg(what)
            : QStringLiteral("%1 failed: %2 Rolled back, nothing changed.").arg(what, sentence(detail));
        qWarning() << "[Database]" << m_lastError;
        return false;
    }
    if (!m_db.commit()) {
        m_lastError = QStringLiteral("%1: cannot commit: %2").arg(what, m_db.lastError().text());
        m_db.rollback();
        qWarning() << "[Database]" << m_lastError;
        return false;
    }
    return true;
}

bool Database::removeAccountType(int typeId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_accountTypesTable.remove(typeId);
}

// ── Transactions ──────────────────────────────────────────────────────────────

bool Database::insertTransactions(int accountId, const QVector<Data::Transaction>& txs)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasValidAmounts(txs)) { m_lastError = QCoreApplication::translate("Database", kInvalidAmount); return false; }
    return m_transactionsTable.insertBatch(accountId, txs);
}

bool Database::saveImport(int accountId, const QVector<Data::Transaction>& txs, const QString& accountHash,
                          const QVector<Data::AccountBalanceCheckpoint>& checkpoints, int* inserted,
                          const QString& legacyHash)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool validCheckpoints =
        std::all_of(checkpoints.cbegin(), checkpoints.cend(),
                    [](const Data::AccountBalanceCheckpoint& checkpoint) { return Money::isValid(checkpoint.balance); });
    if (!hasValidAmounts(txs) || !validCheckpoints) {
        m_lastError = QCoreApplication::translate("Database", kInvalidAmount);
        qWarning() << "[Database] saveImport:" << m_lastError << "— nothing saved";
        return false;
    }
    if (accountKindOf(accountId) == Data::AccountKind::Investment) {
        m_lastError = QCoreApplication::translate("Database", kNoImportToInvestment);
        qWarning() << "[Database] saveImport: the account" << accountId << "is an investment account — nothing saved";
        return false;
    }

    if (!m_db.transaction()) {
        m_lastError = QStringLiteral("Cannot start a transaction: %1").arg(m_db.lastError().text());
        qWarning() << "[Database] saveImport:" << m_lastError;
        return false;
    }
    const auto fail = [this](const QString& what) {
        m_db.rollback();
        m_lastError = what;
        qWarning() << "[Database] saveImport:" << what << "— rolled back, nothing saved";
        return false;
    };

    const int lastId = m_transactionsTable.lastId();
    // A row whose subcategory is an internal transfer becomes one.
    if (!m_transactionsTable.insertBatch(accountId, txs, inserted)
        || !m_transactionsTable.markTransfersBySubcategory(lastId)) {
        return fail(QCoreApplication::translate("Database", "Could not save the transactions."));
    }
    // The fingerprint from before #50 goes, whichever account had it
    // (#50); the fingerprint is added, or moved from another account (#47).
    if (!accountHash.isEmpty() && !legacyHash.isEmpty() && !removeLegacyHash(accountId, legacyHash)) {
        const QString detail = m_lastError;
        return fail(detail);
    }
    if (!accountHash.isEmpty() && !linkHashTo(accountId, accountHash, QStringLiteral("auto"))) {
        const QString detail = m_lastError;
        return fail(detail);
    }
    for (const Data::AccountBalanceCheckpoint& checkpoint : checkpoints) {
        if (m_balanceCheckpointsTable.insert(accountId, checkpoint.date, checkpoint.balance, checkpoint.note) < 0) {
            return fail(QCoreApplication::translate("Database", "Could not save a balance checkpoint."));
        }
    }
    if (!m_db.commit()) {
        return fail(QStringLiteral("Could not commit the import: %1").arg(m_db.lastError().text()));
    }
    return true;
}

QHash<QString, QDate> Database::transactionFingerprints(int accountId) const
{
    if (!isOpen()) { return {}; }
    return m_transactionsTable.operationDatesByFingerprint(accountId);
}

QVector<Data::Transaction> Database::transactionsForAccount(int accountId) const
{
    if (!isOpen()) { return {}; }
    return m_transactionsTable.allForAccount(accountId);
}

int Database::transactionCountForAccount(int accountId) const
{
    if (!isOpen()) { return 0; }
    return m_transactionsTable.countForAccount(accountId);
}

bool Database::updateTransaction(const Data::Transaction& tx)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!Money::isValid(tx.debit) || !Money::isValid(tx.credit)) {
        m_lastError = QCoreApplication::translate("Database", kInvalidAmount);
        return false;
    }
    const std::optional<Data::Transaction> before = m_transactionsTable.byId(tx.id);
    if (!before) {
        m_lastError = QCoreApplication::translate("Database", "The transaction does not exist.");
        return false;
    }
    // The amounts as the table stores them: whole cents (#33).
    Data::Transaction after = tx;
    after.debit = Money::roundToCents(tx.debit);
    after.credit = Money::roundToCents(tx.credit);
    const QHash<int, qint64> balances = NetWorthCalc::balancesAfterChange(
        m_transactionsTable.allForAccount(before->accountId), m_balanceCheckpointsTable.allForAccount(before->accountId),
        *before, after);
    return inTransaction(QStringLiteral("updateTransaction"), [&]() {
        if (!m_transactionsTable.updateById(after)) {
            return false;
        }
        for (auto it = balances.cbegin(); it != balances.cend(); ++it) {
            if (!m_transactionsTable.setBalanceAfter(it.key(), Money::fromCents(it.value()))) {
                return false;
            }
        }
        return true;
    });
}

QString Database::manualRowError(const Data::Transaction& tx)
{
    if (!Data::bookingDate(tx).isValid()) {
        return QCoreApplication::translate("Database", "The date of the operation is not valid.");
    }
    if (!Money::isValid(tx.debit) || !Money::isValid(tx.credit)) {
        return QCoreApplication::translate("Database", kInvalidAmount);
    }
    if (Money::toCents(tx.debit) == 0 && Money::toCents(tx.credit) == 0) {
        return QCoreApplication::translate("Database", "The amount of the operation is 0.");
    }
    return {};
}

bool Database::keepOpening(int accountId, qint64 openingCents)
{
    const QVector<Data::Transaction> rows = m_transactionsTable.allForAccount(accountId);
    const Data::Transaction* first = NetWorthCalc::firstBooked(rows);
    if (first == nullptr || NetWorthCalc::openingCents(rows) == openingCents) {
        return true;
    }
    return m_transactionsTable.setBalanceAfter(
        first->id, Money::fromCents(openingCents + Money::toCents(first->credit) - Money::toCents(first->debit)));
}

namespace {

constexpr const char* kStartingBalanceIsACredit = QT_TRANSLATE_NOOP(
    "Database", "Only money that is in the account can be a starting balance: choose an operation with a credit.");

} // namespace

int Database::addTransaction(int accountId, const Data::Transaction& tx)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    m_lastError = manualRowError(tx);
    if (!m_lastError.isEmpty()) { return -1; }
    if (accountKindOf(accountId) == Data::AccountKind::Investment) {
        m_lastError = QCoreApplication::translate("Database", "An investment account has no transactions.");
        return -1;
    }
    if (Data::isStartingBalance(tx) && tx.credit <= 0.0) {
        m_lastError = QCoreApplication::translate("Database", kStartingBalanceIsACredit);
        return -1;
    }
    const qint64 opening = NetWorthCalc::openingCents(m_transactionsTable.allForAccount(accountId));
    Data::Transaction row = tx;
    row.sourceTemplate.clear();
    row.fingerprint = QStringLiteral("manual-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    row.balanceAfter = 0.0;
    int newId = -1;
    const bool done = inTransaction(QStringLiteral("addTransaction"), [&]() {
        if (!m_transactionsTable.insertBatch(accountId, {row})) {
            return false;
        }
        for (const Data::Transaction& saved : m_transactionsTable.allForAccount(accountId)) {
            newId = std::max(newId, saved.id);
        }
        const int transferId = Data::isInternalTransfer(tx) ? newId : tx.transferId;
        return newId >= 0 && (transferId == 0 || m_transactionsTable.setTransferId(newId, transferId))
            && keepOpening(accountId, opening);
    });
    return done ? newId : -1;
}

bool Database::changeTransaction(const Data::Transaction& tx)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    m_lastError = manualRowError(tx);
    if (!m_lastError.isEmpty()) { return false; }
    const std::optional<Data::Transaction> before = m_transactionsTable.byId(tx.id);
    if (!before) {
        m_lastError = QCoreApplication::translate("Database", "The transaction does not exist.");
        return false;
    }
    const qint64 opening = NetWorthCalc::openingCents(m_transactionsTable.allForAccount(before->accountId));
    return inTransaction(QStringLiteral("changeTransaction"), [&]() {
        return m_transactionsTable.updateById(tx) && keepOpening(before->accountId, opening);
    });
}

bool Database::removeTransaction(int transactionId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const std::optional<Data::Transaction> before = m_transactionsTable.byId(transactionId);
    if (!before) {
        m_lastError = QCoreApplication::translate("Database", "The transaction does not exist.");
        return false;
    }
    const qint64 opening = NetWorthCalc::openingCents(m_transactionsTable.allForAccount(before->accountId));
    return inTransaction(QStringLiteral("removeTransaction"), [&]() {
        return m_transactionsTable.removeById(transactionId)
            && (!Data::isInternalTransfer(*before)
                || (m_transactionsTable.reopenTransfer(before->transferId)
                    && m_assetOperationsTable.reopenTransfer(before->transferId)))
            && keepOpening(before->accountId, opening);
    });
}

bool Database::clearTransactionsForAccount(int accountId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_transactionsTable.removeForAccount(accountId);
}

std::optional<Data::Transaction> Database::latestTransactionOnOrBefore(int accountId, const QDate& date) const
{
    if (!isOpen()) { return std::nullopt; }
    return m_transactionsTable.latestOnOrBefore(accountId, date);
}

QVector<Data::Transaction> Database::allTransactions() const
{
    if (!isOpen()) { return {}; }
    return m_transactionsTable.all();
}

QVector<Data::AssetTrade> Database::allAssetTrades() const
{
    if (!isOpen()) { return {}; }
    return m_assetOperationsTable.allTrades();
}

bool Database::confirmTransfer(const Data::TransferSide& from, const Data::TransferSide& to)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!from.isTransaction() && !to.isTransaction()) {
        m_lastError = QStringLiteral("a transfer needs a transaction"); // a bug of the caller, not shown
        return false;
    }
    const int transferId = from.isTransaction() ? from.id : to.id;
    const auto link = [&](const Data::TransferSide& side) {
        return side.isTransaction() ? m_transactionsTable.setTransferId(side.id, transferId)
                                    : m_assetOperationsTable.setTransferId(side.id, transferId);
    };
    return inTransaction(QStringLiteral("confirmTransfer"), [&]() {
        if (!link(from) || !link(to)) {
            m_lastError = QCoreApplication::translate("Database", "Could not save the transfer.");
            return false;
        }
        return true;
    });
}

bool Database::linkRoundUps(const QVector<std::pair<int, int>>& pairs)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return inTransaction(QStringLiteral("linkRoundUps"), [&]() {
        return std::all_of(pairs.cbegin(), pairs.cend(), [this](const std::pair<int, int>& pair) {
            const auto [debitId, creditId] = pair;
            return m_transactionsTable.setTransferId(debitId, debitId) && m_transactionsTable.setTransferId(creditId, debitId)
                && m_transactionsTable.markRoundUp(debitId) && m_transactionsTable.markRoundUp(creditId);
        });
    });
}

bool Database::markRoundUps(const QVector<int>& transactionIds)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return inTransaction(QStringLiteral("markRoundUps"), [&]() {
        return std::all_of(transactionIds.cbegin(), transactionIds.cend(),
                           [this](int id) { return m_transactionsTable.markRoundUp(id); });
    });
}

bool Database::refuseTransfer(const Data::TransferSide& from, const Data::TransferSide& to)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!m_transferRefusalsTable.insert({from, to})) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the answer.");
        return false;
    }
    return true;
}

QVector<Data::TransferRefusal> Database::loadTransferRefusals() const
{
    if (!isOpen()) { return {}; }
    return m_transferRefusalsTable.all();
}

bool Database::setStartingBalance(int transactionId, bool on)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const std::optional<Data::Transaction> row = m_transactionsTable.byId(transactionId);
    if (!row) {
        m_lastError = QCoreApplication::translate("Database", "The transaction does not exist.");
        return false;
    }
    if (on && row->credit <= 0.0) {
        m_lastError = QCoreApplication::translate("Database", kStartingBalanceIsACredit);
        return false;
    }
    if (on == Data::isStartingBalance(*row)) {
        return true;
    }
    return inTransaction(QStringLiteral("setStartingBalance"), [&]() {
        const bool done = (!Data::isInternalTransfer(*row)
                           || (m_transactionsTable.reopenTransfer(row->transferId)
                               && m_assetOperationsTable.reopenTransfer(row->transferId)))
            && m_transactionsTable.setTransferId(transactionId, on ? Data::kStartingBalance : 0);
        if (!done) {
            m_lastError = QCoreApplication::translate("Database", "Could not change the transaction.");
        }
        return done;
    });
}

bool Database::setInternalTransfer(int transactionId, bool on)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const std::optional<Data::Transaction> row = m_transactionsTable.byId(transactionId);
    if (!row) {
        m_lastError = QCoreApplication::translate("Database", "The transaction does not exist.");
        return false;
    }
    bool done = true;
    if (on) {
        done = Data::isInternalTransfer(*row) || m_transactionsTable.setTransferId(transactionId, transactionId);
    } else if (Data::isInternalTransfer(*row)) {
        done = inTransaction(QStringLiteral("setInternalTransfer"), [&]() {
            return m_transactionsTable.clearTransfer(row->transferId)
                && m_assetOperationsTable.reopenTransfer(row->transferId);
        });
    } else {
        done = m_transactionsTable.setTransferId(transactionId, Data::kNotATransfer);
    }
    if (!done) {
        m_lastError = QCoreApplication::translate("Database", "Could not change the transaction.");
    }
    return done;
}

QVector<Data::Transaction> Database::allCategorizedTransactions() const
{
    if (!isOpen()) { return {}; }
    return m_transactionsTable.allCategorized();
}

// ── Category rules ────────────────────────────────────────────────────────────

QVector<Data::CategoryRule> Database::loadCategoryRules() const
{
    if (!isOpen()) { return {}; }
    return m_categoryRulesTable.all();
}

int Database::addCategoryRule(const QString& pattern, const QString& category, const QString& subcategory)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (pattern.isEmpty() || category.isEmpty()) {
        m_lastError = "A category rule needs both a pattern and a category.";
        return -1;
    }

    // Upsert rather than insert: the table has UNIQUE(pattern), and the
    // realistic sequence is "teach a rule, then later correct it". A second
    // insert would just fail with a constraint violation, and stacking two
    // rules for the same merchant would leave the predictor picking between
    // contradictory instructions — see CategoryRulesTable's class comment.
    const Data::CategoryRule existing = m_categoryRulesTable.byPattern(pattern);
    if (existing.id >= 0) {
        if (existing.category == category && existing.subcategory == subcategory) {
            return existing.id; // already says exactly this — nothing to write
        }
        if (!m_categoryRulesTable.updateTarget(existing.id, category, subcategory)) {
            m_lastError = "Failed to update category rule.";
            return -1;
        }
        return existing.id;
    }

    Data::CategoryRule rule;
    rule.pattern = pattern;
    rule.category = category;
    rule.subcategory = subcategory;
    return m_categoryRulesTable.insert(rule);
}

bool Database::removeCategoryRule(int ruleId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_categoryRulesTable.remove(ruleId);
}

// ── Balance checkpoints ───────────────────────────────────────────────────────

QVector<Data::AccountBalanceCheckpoint> Database::loadBalanceCheckpoints(int accountId) const
{
    if (!isOpen()) { return {}; }
    return m_balanceCheckpointsTable.allForAccount(accountId);
}

int Database::addBalanceCheckpoint(int accountId, const QDate& date, double balance, const QString& note)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!date.isValid()) { m_lastError = QCoreApplication::translate("Database", "The date of the checkpoint is not valid."); return -1; }
    if (!Money::isValid(balance)) { m_lastError = QCoreApplication::translate("Database", kInvalidAmount); return -1; }
    return m_balanceCheckpointsTable.insert(accountId, date, balance, note);
}

bool Database::updateBalanceCheckpoint(int checkpointId, const QDate& date, double balance, const QString& note)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!date.isValid()) { m_lastError = QCoreApplication::translate("Database", "The date of the checkpoint is not valid."); return false; }
    if (!Money::isValid(balance)) { m_lastError = QCoreApplication::translate("Database", kInvalidAmount); return false; }
    if (!m_balanceCheckpointsTable.update(checkpointId, date, balance, note)) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the valuation.");
        return false;
    }
    return true;
}

bool Database::removeBalanceCheckpoint(int checkpointId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return m_balanceCheckpointsTable.remove(checkpointId);
}

std::optional<Data::AccountBalanceCheckpoint> Database::latestCheckpointOnOrBefore(int accountId, const QDate& date) const
{
    if (!isOpen()) { return std::nullopt; }
    return m_balanceCheckpointsTable.latestOnOrBefore(accountId, date);
}

// ── Assets of the investment accounts (schema step 11) ───────────────────────

namespace {

// The checks of a buy or a sell before any write; a message, or empty.
QString tradeError(const Data::AssetOperation& trade)
{
    if (trade.kind == Data::AssetOperationKind::Price) {
        return QStringLiteral("not a buy or a sell"); // a bug of the caller, not shown
    }
    if (!trade.date.isValid()) {
        return QCoreApplication::translate("Database", "The date of the operation is not valid.");
    }
    if (!InvestmentCalc::isValidQuantity(trade.quantity)) {
        return QCoreApplication::translate("Database", "The number of units must be more than 0.");
    }
    if (!InvestmentCalc::isValidPrice(trade.unitPrice)) {
        return QCoreApplication::translate("Database", "The unit price must be a number, 0 or more.");
    }
    if (!Money::isValid(trade.fees) || trade.fees < 0) {
        return QCoreApplication::translate("Database", "The fees must be a number, 0 or more.");
    }
    return {};
}

constexpr const char* kTooManyUnitsSold = QT_TRANSLATE_NOOP(
    "Database", "The asset does not have that many units on that date: a sell cannot sell more units than the asset has.");

} // namespace

QVector<Data::InvestmentAsset> Database::loadInvestmentAssets(int accountId) const
{
    if (!isOpen()) { return {}; }
    QVector<Data::InvestmentAsset> assets = m_investmentAssetsTable.allForAccount(accountId);
    for (Data::InvestmentAsset& asset : assets) {
        asset.operations = m_assetOperationsTable.allForAsset(asset.id);
        asset.onlinePrices = m_assetOnlinePricesTable.allForAsset(asset.id);
    }
    return assets;
}

int Database::addInvestmentAsset(int accountId, const QString& name, const Data::AssetOperation& firstBuy,
                                 const QString& category)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    if (firstBuy.kind != Data::AssetOperationKind::Buy) { m_lastError = QStringLiteral("The first operation is not a buy."); return -1; }
    if (const QString error = tradeError(firstBuy); !error.isEmpty()) { m_lastError = error; return -1; }

    int assetId = -1;
    const bool ok = inTransaction(QStringLiteral("addInvestmentAsset"), [&]() {
        assetId = m_investmentAssetsTable.insert(accountId, name.trimmed(), category);
        if (assetId < 0) {
            return false;
        }
        Data::AssetOperation buy = firstBuy;
        buy.assetId = assetId;
        return m_assetOperationsTable.insert(buy) >= 0;
    });
    return ok ? assetId : -1;
}

bool Database::renameInvestmentAsset(int assetId, const QString& name)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    return m_investmentAssetsTable.rename(assetId, name.trimmed());
}

bool Database::setInvestmentAssetCategory(int assetId, const QString& category)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!m_investmentAssetsTable.setCategory(assetId, category)) {
        m_lastError = QCoreApplication::translate("Database", "Could not change the category of the asset.");
        return false;
    }
    return true;
}

bool Database::setInvestmentAssetMarketLink(int assetId, const Data::MarketLink& link)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = inTransaction(QStringLiteral("setInvestmentAssetMarketLink"), [&]() {
        return m_investmentAssetsTable.setMarketLink(assetId, link) && m_assetOnlinePricesTable.removeForAsset(assetId);
    });
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not change the online link of the asset.");
    }
    return ok;
}

bool Database::setAssetProfiles(const QHash<int, Data::AssetProfile>& profiles)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    for (const Data::AssetProfile& profile : profiles) {
        if (!Data::isValidProfile(profile)) {
            m_lastError = QStringLiteral("A region, a sector or a currency is not a known key.");
            return false;
        }
    }
    const bool ok = inTransaction(QStringLiteral("setAssetProfiles"), [&]() {
        for (auto it = profiles.cbegin(); it != profiles.cend(); ++it) {
            if (!m_investmentAssetsTable.setProfile(it.key(), it.value())) {
                return false;
            }
        }
        return true;
    });
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the location, the sector and the currency of the assets.");
    }
    return ok;
}

bool Database::setAssetOnlinePrices(int assetId, const QString& symbol, const QVector<Data::DatedPrice>& prices)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    for (const Data::DatedPrice& price : prices) {
        if (!price.date.isValid() || !InvestmentCalc::isValidPrice(price.price)) {
            m_lastError = QStringLiteral("An online price is not valid.");
            return false;
        }
    }
    const QVector<Data::InvestmentAsset> assets =
        m_investmentAssetsTable.allForAccount(m_investmentAssetsTable.accountOf(assetId));
    const bool linked = !symbol.isEmpty()
        && std::any_of(assets.cbegin(), assets.cend(), [&](const Data::InvestmentAsset& asset) {
               return asset.id == assetId && asset.market.symbol == symbol;
           });
    if (!linked) {
        m_lastError = QStringLiteral("The asset %1 is not linked to this code.").arg(assetId);
        return false;
    }
    return inTransaction(QStringLiteral("setAssetOnlinePrices"), [&]() {
        return m_assetOnlinePricesTable.removeForAsset(assetId) && m_assetOnlinePricesTable.insert(assetId, prices);
    });
}

QVector<Data::InvestmentGoal> Database::loadInvestmentGoals() const
{
    if (!isOpen()) { return {}; }
    return m_investmentGoalsTable.all();
}

int Database::addInvestmentGoal(const Data::InvestmentGoal& goal)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    const int id = Data::isValidGoal(goal) ? m_investmentGoalsTable.insert(goal) : -1;
    if (id < 0) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the goal.");
    }
    return id;
}

bool Database::updateInvestmentGoal(const Data::InvestmentGoal& goal)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = Data::isValidGoal(goal) && m_investmentGoalsTable.update(goal);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the goal.");
    }
    return ok;
}

bool Database::removeInvestmentGoal(int goalId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = m_investmentGoalsTable.remove(goalId);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not remove the goal.");
    }
    return ok;
}

QVector<Data::Project> Database::loadProjects() const
{
    if (!isOpen()) { return {}; }
    return m_projectsTable.all();
}

int Database::saveProject(const Data::Project& project)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    int id = -1;
    const bool ok = Data::isValidProject(project) && inTransaction(QStringLiteral("saveProject"), [this, &project, &id]() {
        id = m_projectsTable.save(project);
        return id >= 0;
    });
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the project.");
        return -1;
    }
    return id;
}

bool Database::removeProject(int projectId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = inTransaction(QStringLiteral("removeProject"), [this, projectId]() {
        return m_projectsTable.remove(projectId);
    });
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not remove the project.");
    }
    return ok;
}

QVector<Data::RegularOperation> Database::loadRegularOperations() const
{
    if (!isOpen()) { return {}; }
    return m_regularOperationsTable.all();
}

int Database::addRegularOperation(const Data::RegularOperation& operation)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    const int id = Data::isValidRegularOperation(operation) ? m_regularOperationsTable.insert(operation) : -1;
    if (id < 0) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the regular operation.");
    }
    return id;
}

bool Database::updateRegularOperation(const Data::RegularOperation& operation)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = Data::isValidRegularOperation(operation) && m_regularOperationsTable.update(operation);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not save the regular operation.");
    }
    return ok;
}

bool Database::removeRegularOperation(int operationId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const bool ok = m_regularOperationsTable.remove(operationId);
    if (!ok) {
        m_lastError = QCoreApplication::translate("Database", "Could not remove the regular operation.");
    }
    return ok;
}

QVector<Data::AssetCategory> Database::loadAssetCategories() const
{
    if (!isOpen()) { return {}; }
    return m_assetCategoriesTable.all();
}

int Database::addAssetCategory(const QString& name)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (!hasText(name)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return -1; }
    return m_assetCategoriesTable.insert(name);
}

bool Database::renameAssetCategory(int categoryId, const QString& newName)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!hasText(newName)) { m_lastError = QCoreApplication::translate("Database", "The name is empty."); return false; }
    const QVector<Data::AssetCategory> categories = loadAssetCategories();
    const auto category = std::find_if(categories.cbegin(), categories.cend(),
                                       [categoryId](const Data::AssetCategory& c) { return c.id == categoryId; });
    if (category == categories.cend()) {
        m_lastError = QStringLiteral("No asset category with id %1.").arg(categoryId);
        return false;
    }
    const QString oldName = category->name;
    return inTransaction(QStringLiteral("renameAssetCategory"), [&]() {
        return m_assetCategoriesTable.rename(categoryId, newName)
            && m_investmentAssetsTable.renameCategory(oldName, newName);
    });
}

bool Database::removeAssetCategory(int categoryId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const QVector<Data::AssetCategory> categories = loadAssetCategories();
    const auto category = std::find_if(categories.cbegin(), categories.cend(),
                                       [categoryId](const Data::AssetCategory& c) { return c.id == categoryId; });
    if (category == categories.cend()) {
        m_lastError = QStringLiteral("No asset category with id %1.").arg(categoryId);
        return false;
    }
    const QString name = category->name;
    return inTransaction(QStringLiteral("removeAssetCategory"), [&]() {
        return m_investmentAssetsTable.clearCategory(name) && m_assetCategoriesTable.remove(categoryId);
    });
}

bool Database::removeInvestmentAsset(int assetId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return inTransaction(QStringLiteral("removeInvestmentAsset"), [this, assetId]() {
        return m_assetOperationsTable.removeForAsset(assetId) && m_assetOnlinePricesTable.removeForAsset(assetId)
            && m_investmentAssetsTable.remove(assetId);
    });
}

int Database::addAssetTrade(const Data::AssetOperation& trade)
{
    if (!isOpen()) { m_lastError = "Database not open."; return -1; }
    if (const QString error = tradeError(trade); !error.isEmpty()) { m_lastError = error; return -1; }
    if (m_investmentAssetsTable.accountOf(trade.assetId) < 0) {
        m_lastError = QStringLiteral("The asset %1 does not exist.").arg(trade.assetId);
        return -1;
    }
    if (trade.kind == Data::AssetOperationKind::Sell) {
        QVector<Data::AssetOperation> operations = m_assetOperationsTable.allForAsset(trade.assetId);
        operations.append(trade);
        if (!InvestmentCalc::unitsNeverNegative(operations)) {
            m_lastError = QCoreApplication::translate("Database", kTooManyUnitsSold);
            return -1;
        }
    }
    return m_assetOperationsTable.insert(trade);
}

bool Database::setAssetPrices(const QDate& date, const QHash<int, double>& prices)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (!date.isValid()) { m_lastError = QCoreApplication::translate("Database", "The date of the operation is not valid."); return false; }
    for (auto it = prices.cbegin(); it != prices.cend(); ++it) {
        if (!InvestmentCalc::isValidPrice(it.value())) {
            m_lastError = QCoreApplication::translate("Database", "The unit price must be a number, 0 or more.");
            return false;
        }
        if (m_investmentAssetsTable.accountOf(it.key()) < 0) {
            m_lastError = QStringLiteral("The asset %1 does not exist.").arg(it.key());
            return false;
        }
    }
    return inTransaction(QStringLiteral("setAssetPrices"), [&]() {
        for (auto it = prices.cbegin(); it != prices.cend(); ++it) {
            Data::AssetOperation price;
            price.assetId = it.key();
            price.date = date;
            price.kind = Data::AssetOperationKind::Price;
            price.unitPrice = it.value();
            if (!m_assetOperationsTable.removePricesOn(it.key(), date) || m_assetOperationsTable.insert(price) < 0) {
                return false;
            }
        }
        return true;
    });
}

bool Database::removeAssetOperation(int operationId)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const Data::AssetOperation operation = m_assetOperationsTable.byId(operationId);
    if (operation.id < 0) {
        m_lastError = QStringLiteral("The operation %1 does not exist.").arg(operationId);
        return false;
    }
    if (operation.kind == Data::AssetOperationKind::Buy) {
        QVector<Data::AssetOperation> operations = m_assetOperationsTable.allForAsset(operation.assetId);
        operations.removeIf([operationId](const Data::AssetOperation& op) { return op.id == operationId; });
        if (!InvestmentCalc::unitsNeverNegative(operations)) {
            m_lastError = QCoreApplication::translate(
                "Database", "Could not remove this buy: a later sell would sell more units than the asset has. "
                            "Remove that sell first.");
            return false;
        }
    }
    if (operation.transferId <= 0) {
        return m_assetOperationsTable.remove(operationId);
    }
    return inTransaction(QStringLiteral("removeAssetOperation"), [&]() {
        return m_assetOperationsTable.remove(operationId) && m_transactionsTable.reopenTransfer(operation.transferId)
            && m_assetOperationsTable.reopenTransfer(operation.transferId);
    });
}

bool Database::updateAssetOperation(const Data::AssetOperation& operation)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const Data::AssetOperation stored = m_assetOperationsTable.byId(operation.id);
    if (stored.id < 0) {
        m_lastError = QStringLiteral("The operation %1 does not exist.").arg(operation.id);
        return false;
    }
    Data::AssetOperation changed = operation;
    changed.assetId = stored.assetId;
    const bool wasPrice = stored.kind == Data::AssetOperationKind::Price;
    if (wasPrice != (changed.kind == Data::AssetOperationKind::Price)) {
        m_lastError = QStringLiteral("a price cannot become a trade"); // a bug of the caller, not shown
        return false;
    }
    if (wasPrice) {
        if (!changed.date.isValid()) {
            m_lastError = QCoreApplication::translate("Database", "The date of the operation is not valid.");
            return false;
        }
        if (!InvestmentCalc::isValidPrice(changed.unitPrice)) {
            m_lastError = QCoreApplication::translate("Database", "The unit price must be a number, 0 or more.");
            return false;
        }
        // One price a day: a price of the same asset on the new date is replaced.
        return inTransaction(QStringLiteral("updateAssetOperation"), [&]() {
            QVector<Data::AssetOperation> others = m_assetOperationsTable.allForAsset(changed.assetId);
            for (const Data::AssetOperation& op : others) {
                if (op.id != changed.id && op.kind == Data::AssetOperationKind::Price && op.date == changed.date
                    && !m_assetOperationsTable.remove(op.id)) {
                    return false;
                }
            }
            return m_assetOperationsTable.update(changed);
        });
    }
    if (const QString error = tradeError(changed); !error.isEmpty()) { m_lastError = error; return false; }
    QVector<Data::AssetOperation> operations = m_assetOperationsTable.allForAsset(changed.assetId);
    for (Data::AssetOperation& op : operations) {
        if (op.id == changed.id) {
            op = changed;
        }
    }
    if (!InvestmentCalc::unitsNeverNegative(operations)) {
        m_lastError = QCoreApplication::translate("Database", kTooManyUnitsSold);
        return false;
    }
    return m_assetOperationsTable.update(changed);
}

bool Database::importAssetOperations(int accountId, const QVector<ImportedAssetOperation>& rows, int* newAssets)
{
    if (newAssets != nullptr) { *newAssets = 0; }
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    if (accountKindOf(accountId) != Data::AccountKind::Investment) {
        m_lastError = QCoreApplication::translate("Database", "The history can only be imported into an investment account.");
        return false;
    }
    if (rows.isEmpty()) {
        m_lastError = QCoreApplication::translate("Database", "There is no operation to import.");
        return false;
    }

    // The checks, before any write: the values, then the units of each asset.
    QVector<Data::InvestmentAsset> assets = m_investmentAssetsTable.allForAccount(accountId);
    for (Data::InvestmentAsset& asset : assets) {
        asset.operations = m_assetOperationsTable.allForAsset(asset.id);
    }
    QHash<QString, int> indexOf; // the case-folded name → index in `assets`
    for (int i = 0; i < assets.size(); ++i) {
        indexOf.insert(assets.at(i).name.trimmed().toCaseFolded(), i);
    }
    QVector<int> assetOfRow(rows.size(), -1);
    for (int r = 0; r < rows.size(); ++r) {
        const ImportedAssetOperation& row = rows.at(r);
        if (!hasText(row.assetName)) {
            m_lastError = QCoreApplication::translate("Database", "The name is empty.");
            return false;
        }
        const Data::AssetOperation& op = row.operation;
        if (op.kind == Data::AssetOperationKind::Price) {
            if (!op.date.isValid()) {
                m_lastError = QCoreApplication::translate("Database", "The date of the operation is not valid.");
                return false;
            }
            if (!InvestmentCalc::isValidPrice(op.unitPrice)) {
                m_lastError = QCoreApplication::translate("Database", "The unit price must be a number, 0 or more.");
                return false;
            }
        } else if (const QString error = tradeError(op); !error.isEmpty()) {
            m_lastError = error;
            return false;
        }
        const QString key = row.assetName.trimmed().toCaseFolded();
        if (!indexOf.contains(key)) {
            Data::InvestmentAsset asset; // id -1: created below
            asset.accountId = accountId;
            asset.name = row.assetName.trimmed();
            asset.category = row.category.trimmed();
            indexOf.insert(key, static_cast<int>(assets.size()));
            assets.append(asset);
        }
        const int index = indexOf.value(key);
        assetOfRow[r] = index;
        Data::AssetOperation copy = op;
        if (copy.kind == Data::AssetOperationKind::Price) {
            assets[index].operations.removeIf([&copy](const Data::AssetOperation& other) {
                return other.kind == Data::AssetOperationKind::Price && other.date == copy.date;
            });
        }
        assets[index].operations.append(copy);
    }
    for (const Data::InvestmentAsset& asset : std::as_const(assets)) {
        if (!InvestmentCalc::unitsNeverNegative(asset.operations)) {
            m_lastError = QStringLiteral("%1: %2").arg(asset.name, QCoreApplication::translate("Database", kTooManyUnitsSold));
            return false;
        }
    }

    // The categories of the new assets that the list does not have yet.
    QHash<QString, QString> categories; // case-folded → stored name
    for (const Data::AssetCategory& category : m_assetCategoriesTable.all()) {
        categories.insert(category.name.toCaseFolded(), category.name);
    }

    int created = 0;
    const bool ok = inTransaction(QStringLiteral("importAssetOperations"), [&]() {
        for (Data::InvestmentAsset& asset : assets) {
            if (asset.id >= 0) {
                continue;
            }
            if (!asset.category.isEmpty()) {
                const QString folded = asset.category.toCaseFolded();
                if (const auto found = categories.constFind(folded); found != categories.cend()) {
                    asset.category = *found;
                } else {
                    if (m_assetCategoriesTable.insert(asset.category) < 0) {
                        return false;
                    }
                    categories.insert(folded, asset.category);
                }
            }
            asset.id = m_investmentAssetsTable.insert(accountId, asset.name, asset.category);
            if (asset.id < 0) {
                return false;
            }
            ++created;
        }
        for (int r = 0; r < rows.size(); ++r) {
            Data::AssetOperation op = rows.at(r).operation;
            op.assetId = assets.at(assetOfRow.at(r)).id;
            if (op.kind == Data::AssetOperationKind::Price && !m_assetOperationsTable.removePricesOn(op.assetId, op.date)) {
                return false;
            }
            if (m_assetOperationsTable.insert(op) < 0) {
                return false;
            }
        }
        return true;
    });
    if (ok && newAssets != nullptr) {
        *newAssets = created;
    }
    return ok;
}

// ── Whole-database reset ──────────────────────────────────────────────────────

namespace {
QString defaultsKey(Database::Defaults set)
{
    switch (set) {
    case Database::Defaults::Categories:      return QStringLiteral("seeded.categories");
    case Database::Defaults::AssetCategories: return QStringLiteral("seeded.asset_categories");
    case Database::Defaults::Accounts:        break;
    }
    return QStringLiteral("seeded.accounts");
}
} // namespace

bool Database::defaultsWritten(Defaults set) const
{
    if (!isOpen()) { return false; }
    return m_settingsTable.value(defaultsKey(set)) == QStringLiteral("1");
}

bool Database::writeDefaults(Defaults set, const std::function<bool()>& write)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    return inTransaction(QStringLiteral("Writing the default data"), [this, set, &write]() {
        return write() && recordDefaults(set);
    });
}

bool Database::recordDefaults(Defaults set)
{
    return m_settingsTable.setValue(defaultsKey(set), QStringLiteral("1"));
}

bool Database::writeCategoryList(const QVector<Data::DefaultCategory>& categories)
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("DELETE FROM subcategories;")) || !query.exec(QStringLiteral("DELETE FROM categories;"))) {
        m_lastError = sqlText(query.lastError());
        return false;
    }
    for (const Data::DefaultCategory& category : categories) {
        const int id = m_categoriesTable.insert(category.name, category.color);
        if (id < 0) {
            m_lastError = QCoreApplication::translate("Database", "Could not add the category.");
            return false;
        }
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            if (m_subcategoriesTable.insert(id, sub.name, sub.color, sub.internalTransfer) < 0) {
                m_lastError = QCoreApplication::translate("Database", "Could not add the subcategory.");
                return false;
            }
        }
    }
    return true;
}

Database::CategoryUpgradePlan Database::categoryUpgradePlan() const
{
    CategoryUpgradePlan plan;
    if (!isOpen()) { return plan; }
    const QVector<Data::Category> current = loadCategories();

    QSet<std::pair<QString, QString>> linked; // the internal transfers after the upgrade
    for (const Data::DefaultCategory& category : Data::upgradedCategories(current)) {
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            if (sub.internalTransfer) {
                linked.insert({category.name, sub.name});
            }
        }
    }

    const auto moveOf = [&plan](const Data::CategoryPair& from) -> CategoryUpgradeMove* {
        const Data::CategoryPair to = Data::upgradedCategory(from);
        if (to == from) {
            return nullptr;
        }
        const auto known = std::find_if(plan.moves.begin(), plan.moves.end(),
                                        [&from](const CategoryUpgradeMove& m) { return m.from == from; });
        if (known != plan.moves.end()) {
            return &*known;
        }
        plan.moves.append(CategoryUpgradeMove{from, to, 0});
        plan.available = plan.available || Data::isOldDefault(from);
        return &plan.moves.last();
    };
    for (const Data::Category& category : current) {
        moveOf({category.name, QString()});
        for (const Data::Subcategory& sub : category.subcategories) {
            moveOf({category.name, sub.name});
        }
    }
    for (const Data::CategoryRule& rule : loadCategoryRules()) {
        moveOf({rule.category, rule.subcategory});
    }

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT category, subcategory, COUNT(*), SUM(transfer_id = 0) FROM transactions "
                                   "WHERE category <> '' GROUP BY category, subcategory;"))) {
        qWarning() << "[Database] categoryUpgradePlan:" << query.lastError().text();
        return {};
    }
    while (query.next()) {
        const Data::CategoryPair from{query.value(0).toString(), query.value(1).toString()};
        if (CategoryUpgradeMove* move = moveOf(from)) {
            move->transactions = query.value(2).toInt();
        }
        const Data::CategoryPair to = Data::upgradedCategory(from);
        if (linked.contains({to.category, to.subcategory})) {
            plan.undecidedTransfers += query.value(3).toInt();
        }
    }
    std::stable_sort(plan.moves.begin(), plan.moves.end(), [](const CategoryUpgradeMove& a, const CategoryUpgradeMove& b) {
        return a.transactions > b.transactions;
    });
    return plan;
}

bool Database::upgradeCategories(bool markTransfers)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    const CategoryUpgradePlan plan = categoryUpgradePlan();
    const QVector<Data::DefaultCategory> categories = Data::upgradedCategories(loadCategories());

    return inTransaction(QStringLiteral("upgradeCategories"), [&]() {
        if (!writeCategoryList(categories)) {
            return false;
        }
        // No new pair is an old pair: the order of the moves does not matter.
        for (const QString& table : {QStringLiteral("transactions"), QStringLiteral("category_rules")}) {
            QSqlQuery update(m_db);
            if (!update.prepare(QStringLiteral("UPDATE %1 SET category = ?, subcategory = ? "
                                               "WHERE category = ? AND subcategory = ?;").arg(table))) {
                m_lastError = sqlText(update.lastError());
                return false;
            }
            for (const CategoryUpgradeMove& move : plan.moves) {
                update.addBindValue(Sql::text(move.to.category));
                update.addBindValue(Sql::text(move.to.subcategory));
                update.addBindValue(Sql::text(move.from.category));
                update.addBindValue(Sql::text(move.from.subcategory));
                if (!update.exec()) {
                    m_lastError = sqlText(update.lastError());
                    return false;
                }
            }
        }
        if (markTransfers && !m_transactionsTable.markTransfersBySubcategory(0)) {
            m_lastError = QCoreApplication::translate("Database", "Could not save the transfer.");
            return false;
        }
        return true;
    });
}

bool Database::replaceCategories(const QVector<Data::DefaultCategory>& categories, CategoryResetStats& stats)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    stats = CategoryResetStats{};

    // The names that stay, with their subcategories.
    QHash<QString, QSet<QString>> kept;
    for (const Data::DefaultCategory& category : categories) {
        QSet<QString>& subs = kept[category.name];
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            subs.insert(sub.name);
        }
    }
    // The category and subcategory of a row after the reset.
    const auto after = [&kept](const QString& category, const QString& subcategory) {
        const auto found = kept.constFind(category);
        if (found == kept.cend()) {
            return std::pair<QString, QString>{QString(), QString()};
        }
        return std::pair<QString, QString>{category, found->contains(subcategory) ? subcategory : QString()};
    };

    return inTransaction(QStringLiteral("replaceCategories"), [&]() {
        if (!writeCategoryList(categories)) {
            return false;
        }
        QSqlQuery query(m_db);

        // The transactions: one UPDATE for each pair (category, subcategory).
        QVector<std::pair<QString, QString>> pairs;
        if (!query.exec(QStringLiteral("SELECT DISTINCT category, subcategory FROM transactions "
                                       "WHERE category <> '' OR subcategory <> '';"))) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        while (query.next()) {
            pairs.append({query.value(0).toString(), query.value(1).toString()});
        }
        query.finish();
        QSqlQuery update(m_db);
        if (!update.prepare(QStringLiteral("UPDATE transactions SET category = ?, subcategory = ? "
                                           "WHERE category = ? AND subcategory = ?;"))) {
            m_lastError = sqlText(update.lastError());
            return false;
        }
        for (const auto& [category, subcategory] : std::as_const(pairs)) {
            const auto [newCategory, newSubcategory] = after(category, subcategory);
            if (newCategory == category && newSubcategory == subcategory) {
                continue;
            }
            update.addBindValue(Sql::text(newCategory));
            update.addBindValue(Sql::text(newSubcategory));
            update.addBindValue(Sql::text(category));
            update.addBindValue(Sql::text(subcategory));
            if (!update.exec()) {
                m_lastError = sqlText(update.lastError());
                return false;
            }
            if (newCategory.isEmpty()) {
                stats.uncategorizedTransactions += update.numRowsAffected();
            }
        }

        // The category rules.
        QVector<std::tuple<int, QString, QString>> rules;
        if (!query.exec(QStringLiteral("SELECT id, category, subcategory FROM category_rules;"))) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        while (query.next()) {
            rules.append({query.value(0).toInt(), query.value(1).toString(), query.value(2).toString()});
        }
        query.finish();
        QSqlQuery remove(m_db);
        QSqlQuery fix(m_db);
        if (!remove.prepare(QStringLiteral("DELETE FROM category_rules WHERE id = ?;"))
            || !fix.prepare(QStringLiteral("UPDATE category_rules SET subcategory = '' WHERE id = ?;"))) {
            m_lastError = sqlText(remove.lastError());
            return false;
        }
        for (const auto& [id, category, subcategory] : std::as_const(rules)) {
            const auto [newCategory, newSubcategory] = after(category, subcategory);
            if (newCategory.isEmpty()) {
                remove.addBindValue(id);
                if (!remove.exec()) {
                    m_lastError = sqlText(remove.lastError());
                    return false;
                }
                ++stats.removedRules;
            } else if (newSubcategory != subcategory) {
                fix.addBindValue(id);
                if (!fix.exec()) {
                    m_lastError = sqlText(fix.lastError());
                    return false;
                }
            }
        }
        return true;
    });
}

bool Database::replaceAccountTypes(const QStringList& types, int& clearedAccounts)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    clearedAccounts = 0;
    return inTransaction(QStringLiteral("replaceAccountTypes"), [&]() {
        QSqlQuery query(m_db);
        if (!query.exec(QStringLiteral("DELETE FROM account_types;"))) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        for (const QString& name : types) {
            if (m_accountTypesTable.insert(name) < 0) {
                m_lastError = QCoreApplication::translate("Database", "Could not add the account type.");
                return false;
            }
        }
        return m_accountsTable.clearTypesExcept(types, clearedAccounts);
    });
}

bool Database::replaceAccountCategories(const QVector<Data::DefaultAccountCategory>& categories, int& clearedAccounts)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    clearedAccounts = 0;
    QStringList names;
    names.reserve(categories.size());
    for (const Data::DefaultAccountCategory& category : categories) {
        names.append(category.name);
    }
    return inTransaction(QStringLiteral("replaceAccountCategories"), [&]() {
        QSqlQuery query(m_db);
        if (!query.exec(QStringLiteral("DELETE FROM account_categories;"))) {
            m_lastError = sqlText(query.lastError());
            return false;
        }
        for (const Data::DefaultAccountCategory& category : categories) {
            if (m_accountCategoriesTable.insert(category.name, category.color) < 0) {
                m_lastError = QCoreApplication::translate("Database", "Could not add the account category.");
                return false;
            }
        }
        return m_accountsTable.clearCategoriesExcept(names, clearedAccounts);
    });
}

bool Database::resetAll()
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }

    // Without a transaction, each DROP below would commit on its own, and a
    // failure half way could not be rolled back (#49).
    if (!m_db.transaction()) {
        m_lastError = QStringLiteral("Failed to start the reset: %1").arg(m_db.lastError().text());
        return false;
    }

    // Drop every table this app owns (children before parents doesn't
    // actually matter here — no FK constraints are declared anywhere in
    // this schema — but listed in roughly the same order tables were
    // introduced for readability). Not the settings table: it records that
    // the defaults were written, so that they do not come back (#37).
    static const std::array<const char*, 21> kTables = {
        "subcategories", "categories",
        "account_hashes", "transactions", "account_balance_checkpoints", "accounts",
        "account_categories", "account_types",
        "category_rules",
        "asset_operations", "asset_online_prices", "investment_assets", "asset_categories",
        "investment_goals", "regular_operations", "transfer_refusals", "savings_rates",
        "project_accounts", "project_loans", "project_lines", "projects",
    };

    QSqlQuery query(m_db);
    for (const char* table : kTables) {
        if (!query.exec(QStringLiteral("DROP TABLE IF EXISTS %1;").arg(QLatin1String(table)))) {
            m_db.rollback();
            m_lastError = QStringLiteral("Failed to drop table %1: %2")
                              .arg(QLatin1String(table), query.lastError().text());
            return false;
        }
    }

    // Recreate every table empty (each createTable() is CREATE TABLE IF NOT
    // EXISTS, so this is safe to call again right after dropping them all),
    // then bring them to the latest schema, in the same transaction: if a
    // step fails, the rollback keeps the data as it was.
    UpgradeStats stats;
    m_lastError.clear();
    if (!createBaseTables() || !upgrade(0, stats)) {
        const QString detail = m_lastError;
        m_db.rollback();
        m_lastError = QStringLiteral("Failed to recreate the tables after the reset: %1").arg(detail);
        return false;
    }
    // The user asked for an empty database: no default data at the next start.
    if (!recordDefaults(Defaults::Categories) || !recordDefaults(Defaults::Accounts)
        || !recordDefaults(Defaults::AssetCategories)) {
        m_db.rollback();
        m_lastError = QStringLiteral("Failed to record the reset in the settings table.");
        return false;
    }

    if (!m_db.commit()) {
        m_lastError = QStringLiteral("Failed to commit the reset: %1").arg(m_db.lastError().text());
        m_db.rollback();
        return false;
    }
    return true;
}

// ── Copy of another database (#130) ───────────────────────────────────────────
//
// The Test app replaces its database with a copy of the prod database, to try
// a new version (and its schema upgrade) on the real data. The copy comes
// first and changes nothing; then the open file is closed and renamed (kept),
// the copy takes its name, and open() opens it as at a start. Every failure
// puts the file from before back.

bool Database::replaceWithCopyOf(const QString& sourcePath, QString& keptPath, const QString& keptTag)
{
    keptPath.clear();
    if (!isOpen()) {
        m_lastError = QCoreApplication::translate("Database", "The database is not open.");
        return false;
    }
    const QString path = m_db.databaseName();
    const QFileInfo source(sourcePath);
    if (!source.isFile()) {
        m_lastError = QCoreApplication::translate("Database", "There is no database at %1.").arg(native(sourcePath));
        return false;
    }
    if (source.canonicalFilePath() == QFileInfo(path).canonicalFilePath()) {
        m_lastError = QCoreApplication::translate("Database", "%1 is the open database.").arg(native(sourcePath));
        return false;
    }

    // The copy, next to the open file. A failure changes nothing.
    const QString copyPath = siblingPath(path, QStringLiteral("copy"));
    if (!copyReadOnly(sourcePath, copyPath)) {
        QFile::remove(copyPath); // a partial copy, if any
        return false;
    }

    // After a failure: the file from before is open again, and `error` is in
    // lastError(). With `reopen` false (the file in its place is not the file
    // from before), or when no file is in its place (a rename failed), nothing
    // is opened: open() would open the wrong file, or make a new, empty
    // database there.
    const auto fail = [this, &path, &sourcePath](const QString& error, bool reopen = true) {
        QString message = error;
        if (!reopen || !QFileInfo::exists(path)) {
            message += QCoreApplication::translate("Database", " Then restart the app.");
        } else if (!open(path)) {
            message += QCoreApplication::translate("Database", " The database could not be opened again (%1) Restart the app.")
                           .arg(sentence(m_lastError));
        }
        m_lastError = message;
        m_upgradeReport.clear();
        qWarning().noquote() << "[Database] copy of" << native(sourcePath) << "failed:" << message;
        return false;
    };

    // The close of the last connection writes the WAL into the file and
    // deletes the -wal and -shm files. A -wal file that stays means that
    // another connection uses the file (the app is open twice): a rename
    // would separate the file from its WAL.
    close();
    if (QFileInfo::exists(path + QStringLiteral("-wal"))) {
        QFile::remove(copyPath);
        return fail(QCoreApplication::translate("Database", "Another connection uses the database (is the app open twice?). "
                                   "Nothing was changed."));
    }
    keptPath = siblingPath(path, keptTag);
    if (!moveFile(path, keptPath)) {
        keptPath.clear();
        QFile::remove(copyPath);
        return fail(m_lastError + QCoreApplication::translate("Database", " Nothing was changed."));
    }
    if (!moveFile(copyPath, path)) {
        const QString error = m_lastError;
        QFile::remove(copyPath);
        if (moveFile(keptPath, path)) {
            keptPath.clear();
            return fail(error + QCoreApplication::translate("Database", " Nothing was changed."));
        }
        return fail(QCoreApplication::translate("Database", "%1 The database from before is in %2: rename it to %3.")
                        .arg(sentence(error), native(keptPath), QFileInfo(path).fileName()));
    }

    if (open(path)) {
        qInfo().noquote() << "[Database] the database is now a copy of" << native(sourcePath)
                          << "— the database from before is in" << native(keptPath);
        return true;
    }

    // The copy does not open (an upgrade that failed): keep it, for the
    // maintainer, and put the file from before back.
    const QString error = m_lastError;
    const QString failedPath = siblingPath(path, QStringLiteral("copy-failed"));
    if (!moveFile(path, failedPath)) {
        // The copy that does not open is still in place: do not open it again.
        return fail(QCoreApplication::translate("Database", "The copy was made, but it does not open: %1 It could not be moved away "
                                   "(%2) Move %3 out of its folder, and rename %4 to %5.")
                        .arg(sentence(error), sentence(m_lastError), native(path), native(keptPath),
                             QFileInfo(path).fileName()),
                    false);
    }
    if (!moveFile(keptPath, path)) {
        return fail(QCoreApplication::translate("Database", "The copy was made, but it does not open: %1 The copy is in %2. The "
                                   "database from before is in %3: rename it to %4.")
                        .arg(sentence(error), native(failedPath), native(keptPath), QFileInfo(path).fileName()));
    }
    keptPath.clear();
    return fail(QCoreApplication::translate("Database", "The copy was made, but it does not open: %1 The database from before is "
                               "back. The copy is in %2.")
                    .arg(sentence(error), native(failedPath)));
}

// Its own connection, read-only: SQLite does not write to the source and does
// not create it. VACUUM INTO reads the WAL of the source too, so the copy has
// what the prod app committed, also while it runs. The copy is checked again
// by open(): a source that a newer version upgraded between the two
// statements is refused there.
bool Database::copyReadOnly(const QString& sourcePath, const QString& copyPath)
{
    static const QLatin1String kSourceConnection("finance_dashboard_source");
    QString error;
    {
        QSqlDatabase source = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kSourceConnection);
        source.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        source.setDatabaseName(sourcePath);
        if (!source.open()) {
            error = QCoreApplication::translate("Database", "Cannot open %1: %2").arg(native(sourcePath), sentence(sqlText(source.lastError())));
        } else {
            QSqlQuery query(source);
            if (!query.exec(QStringLiteral("PRAGMA user_version;")) || !query.next()) {
                error = QCoreApplication::translate("Database", "Cannot read %1: %2").arg(native(sourcePath), sentence(sqlText(query.lastError())));
            } else if (const int version = query.value(0).toInt(); version > kSchemaVersion) {
                error = QCoreApplication::translate("Database", "%1 uses schema version %2. This version of the app knows schema "
                                       "version %3 at most: use a newer version of the app.")
                            .arg(native(sourcePath))
                            .arg(version)
                            .arg(kSchemaVersion);
            } else {
                query.finish();
                bool copied = query.prepare(QStringLiteral("VACUUM INTO ?;"));
                if (copied) {
                    query.addBindValue(native(copyPath));
                    copied = query.exec();
                }
                if (!copied) {
                    error = QCoreApplication::translate("Database", "Cannot copy %1: %2").arg(native(sourcePath), sentence(sqlText(query.lastError())));
                }
            }
            query.finish();
            source.close();
        }
    }
    QSqlDatabase::removeDatabase(kSourceConnection);
    if (!error.isEmpty()) {
        m_lastError = error + QCoreApplication::translate("Database", " Nothing was changed.");
        qWarning().noquote() << "[Database]" << m_lastError;
        return false;
    }
    return true;
}

bool Database::moveFile(const QString& source, const QString& target)
{
    QFile file(source);
    if (file.rename(target)) {
        return true;
    }
    m_lastError = QCoreApplication::translate("Database", "Cannot move %1 to %2: %3").arg(native(source), native(target), sentence(file.errorString()));
    qWarning().noquote() << "[Database]" << m_lastError;
    return false;
}

// ── Sync between two computers ────────────────────────────────────────────────

bool Database::copyTo(const QString& path)
{
    if (!isOpen()) { m_lastError = "Database not open."; return false; }
    QSqlQuery query(m_db);
    bool copied = query.prepare(QStringLiteral("VACUUM INTO ?;"));
    if (copied) {
        query.addBindValue(native(path));
        copied = query.exec();
    }
    if (!copied) {
        m_lastError = sqlText(query.lastError());
        qWarning().noquote() << "[Database] copy failed:" << m_lastError;
    }
    return copied;
}

QByteArray Database::contentDigest() const
{
    if (!isOpen()) { return {}; }
    QStringList tables;
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%' "
                                   "AND name NOT IN ('settings', 'asset_online_prices') ORDER BY name;"))) {
        qWarning().noquote() << "[Database] digest failed:" << sqlText(query.lastError());
        return {};
    }
    while (query.next()) {
        tables.append(query.value(0).toString());
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QString& table : std::as_const(tables)) {
        // Every table here has an INTEGER PRIMARY KEY, which is its rowid.
        if (!query.exec(QStringLiteral("SELECT * FROM %1 ORDER BY rowid;").arg(table))) {
            qWarning().noquote() << "[Database] digest failed:" << sqlText(query.lastError());
            return {};
        }
        const QSqlRecord columns = query.record();
        while (query.next()) {
            // The empty values are left out, and so is a table with no row: a
            // schema step that adds an empty column or a table does not
            // change the digest. Two computers with two versions of the app
            // then still know each other's data.
            QByteArray row;
            QDataStream stream(&row, QIODevice::WriteOnly);
            stream.setVersion(QDataStream::Qt_6_0);
            stream << table;
            for (int column = 0; column < columns.count(); ++column) {
                const QVariant value = query.value(column);
                if (!value.isNull() && !value.toString().isEmpty()) {
                    stream << columns.fieldName(column) << value;
                }
            }
            hash.addData(row);
        }
    }
    return hash.result().toHex();
}

QByteArrayList Database::syncHistory() const
{
    if (!isOpen()) { return {}; }
    const QByteArray value = m_settingsTable.value(kSyncHistoryKey).toLatin1();
    return value.isEmpty() ? QByteArrayList() : value.split(' ');
}

bool Database::recordSync()
{
    const QByteArray digest = contentDigest();
    if (digest.isEmpty()) {
        m_lastError = QStringLiteral("Could not read the data.");
        return false;
    }
    QByteArrayList history = syncHistory();
    history.removeAll(digest);
    history.append(digest);
    if (history.size() > kMaxSyncHistory) {
        history = history.last(kMaxSyncHistory);
    }
    if (!m_settingsTable.setValue(kSyncHistoryKey, QString::fromLatin1(history.join(' ')))) {
        m_lastError = QStringLiteral("Could not write the settings.");
        return false;
    }
    return true;
}
