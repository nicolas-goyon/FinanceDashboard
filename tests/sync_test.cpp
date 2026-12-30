// sync_test — "Sync two computers" (SyncFile, DatabaseSyncController).
//
// The two computers are two databases in a temporary folder. The app has one
// open database, so use() closes one and opens the other.

#include "DatabaseSyncController.h"
#include "db/Database.h"
#include "models/Account.h"
#include "sync/SyncFile.h"
#include "third_party/monocypher/monocypher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QUrl>

#include <memory>
#include <vector>

namespace {

const QString kPassword = QStringLiteral("correct horse é");

const uint8_t* bytes(const QByteArray& data) { return reinterpret_cast<const uint8_t*>(data.constData()); }
uint8_t* bytes(QByteArray& data) { return reinterpret_cast<uint8_t*>(data.data()); }

} // namespace

class SyncTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void encryptionMatchesOtherLibraries();
    void fileOpensWithItsPasswordOnly();
    void changedFileIsRefused();
    void fileHidesTheData();

    void digestFollowsTheData();
    void exportThenImport();
    void changesGoBackAndForth();
    void changesOnBothSidesAreReported();
    void olderFileIsReported();
    void changesExportedOnBothSidesAreReported();
    void failuresChangeNothing();
    void newerSchemaIsRefused();
    void olderSchemaIsUpgraded();
    void everyColumnTravels();
    void keepsTheLastReplacedDatabases();
    void passwordRules();

private:
    using State = DatabaseSyncController::State;

    void use(const QString& path);
    static void add(const QString& category);
    static QStringList categories();
    [[nodiscard]] QUrl file(const QString& name) const { return QUrl::fromLocalFile(m_dir->filePath(name)); }
    void exportAs(const QString& name);
    void openAs(const QString& name, State expected, bool losesData);
    [[nodiscard]] QStringList filesOf(const QString& folder) const;

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<DatabaseSyncController> m_sync;
    QString m_desktop;
    QString m_laptop;
};

void SyncTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    QVERIFY(QDir(m_dir->path()).mkpath(QStringLiteral("desktop")));
    QVERIFY(QDir(m_dir->path()).mkpath(QStringLiteral("laptop")));
    m_desktop = m_dir->filePath(QStringLiteral("desktop/finance_dashboard.db"));
    m_laptop = m_dir->filePath(QStringLiteral("laptop/finance_dashboard.db"));
    m_sync = std::make_unique<DatabaseSyncController>();

    use(m_laptop);
    add(QStringLiteral("Laptop"));
    use(m_desktop);
    add(QStringLiteral("Desktop"));
}

void SyncTest::cleanup()
{
    m_sync.reset();
    Database::instance().close();
    m_dir.reset();
}

void SyncTest::use(const QString& path)
{
    Database::instance().close();
    QVERIFY2(Database::instance().open(path), qPrintable(Database::instance().lastError()));
}

void SyncTest::add(const QString& category)
{
    QVERIFY(Database::instance().addAccountCategory(category, QStringLiteral("#89b4fa")) >= 0);
}

QStringList SyncTest::categories()
{
    QStringList names;
    for (const Data::AccountCategory& category : Database::instance().loadAccountCategories()) {
        names.append(category.name);
    }
    return names;
}

void SyncTest::exportAs(const QString& name)
{
    QVERIFY2(m_sync->exportTo(file(name), kPassword), qPrintable(m_sync->report()));
    QVERIFY(!m_sync->failed());
}

void SyncTest::openAs(const QString& name, State expected, bool losesData)
{
    QCOMPARE(m_sync->openFile(file(name), kPassword), QString());
    QCOMPARE(m_sync->state(), expected);
    QCOMPARE(m_sync->losesData(), losesData);
    QVERIFY(!m_sync->stateText().isEmpty());
}

QStringList SyncTest::filesOf(const QString& folder) const
{
    return QDir(m_dir->filePath(folder)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name);
}

// ── SyncFile ──────────────────────────────────────────────────────────────────

void SyncTest::encryptionMatchesOtherLibraries()
{
    // The expected values come from argon2-cffi (Argon2id, 3 passes, 1 MiB, one
    // lane) and from libsodium (XChaCha20-Poly1305, IETF).
    const QByteArray password("motdepasse-\xc3\xa9");
    QByteArray salt;
    for (char i = 0; i < 16; ++i) { salt.append(i); }
    QByteArray nonce;
    for (char i = 100; i < 124; ++i) { nonce.append(i); }

    QByteArray key(32, '\0');
    std::vector<uint64_t> work(1024 * 1024 / sizeof(uint64_t));
    crypto_argon2_config config{};
    config.algorithm = CRYPTO_ARGON2_ID;
    config.nb_blocks = 1024;
    config.nb_passes = 3;
    config.nb_lanes = 1;
    crypto_argon2_inputs inputs{};
    inputs.pass = bytes(password);
    inputs.pass_size = static_cast<uint32_t>(password.size());
    inputs.salt = bytes(salt);
    inputs.salt_size = 16;
    crypto_argon2(bytes(key), 32, work.data(), config, inputs, crypto_argon2_no_extras);
    QCOMPARE(key.toHex(), QByteArray("41c8c04b8cb4dc426f1557d23169e3be1d1de5ccb50210fde9811ee3609a990c"));

    const QByteArray header("header");
    const QByteArray message("message");
    QByteArray cipher(message.size(), '\0');
    QByteArray tag(16, '\0');
    crypto_aead_lock(bytes(cipher), bytes(tag), bytes(key), bytes(nonce), bytes(header), 6, bytes(message), 7);
    QCOMPARE((cipher + tag).toHex(), QByteArray("4a3293fc04ffbb7831cbe0d8a3b47393fddb0c3616665a"));
}

void SyncTest::fileOpensWithItsPasswordOnly()
{
    SyncFile::Content content;
    content.database = QByteArray(5000, 'd');
    content.summary.computer = QStringLiteral("Bureau é");
    content.summary.exportedAt = QDateTime(QDate(2026, 12, 23), QTime(16, 11, 5), QTimeZone::UTC);
    content.summary.schemaVersion = 15;
    content.summary.transactions = 42;
    content.summary.lastOperation = QDate(2026, 12, 20);
    content.summary.digest = "aa";
    content.summary.history = {"bb", "aa"};
    const QByteArray sealed = SyncFile::seal(content, kPassword);
    QVERIFY(!sealed.isEmpty());
    // A new salt and nonce each time.
    QVERIFY(SyncFile::seal(content, kPassword) != sealed);

    SyncFile::Content read;
    // "é" as "e" and an accent: the same password.
    const QString decomposed = kPassword.normalized(QString::NormalizationForm_D);
    QVERIFY(decomposed != kPassword);
    QCOMPARE(SyncFile::open(sealed, decomposed, read), SyncFile::Error::None);
    QCOMPARE(read.database, content.database);
    QCOMPARE(read.summary.computer, content.summary.computer);
    QCOMPARE(read.summary.exportedAt, content.summary.exportedAt);
    QCOMPARE(read.summary.schemaVersion, 15);
    QCOMPARE(read.summary.transactions, 42);
    QCOMPARE(read.summary.lastOperation, content.summary.lastOperation);
    QCOMPARE(read.summary.digest, content.summary.digest);
    QCOMPARE(read.summary.history, content.summary.history);

    QCOMPARE(SyncFile::open(sealed, QStringLiteral("correct horse e"), read),
             SyncFile::Error::WrongPasswordOrDamaged);
}

void SyncTest::changedFileIsRefused()
{
    SyncFile::Content content;
    content.database = QByteArray(100, 'd');
    const QByteArray sealed = SyncFile::seal(content, kPassword);
    SyncFile::Content read;

    // One bit of the salt, the nonce, the tag, the first and the last byte of the content.
    for (const qsizetype at : {qsizetype{16}, qsizetype{32}, qsizetype{56}, qsizetype{72}, sealed.size() - 1}) {
        QByteArray changed = sealed;
        changed[at] = static_cast<char>(changed.at(at) ^ 1);
        QCOMPARE(SyncFile::open(changed, kPassword, read), SyncFile::Error::WrongPasswordOrDamaged);
    }
    QCOMPARE(SyncFile::open(sealed.chopped(1), kPassword, read), SyncFile::Error::WrongPasswordOrDamaged);
    // An absurd amount of memory in the header is refused before its use.
    QByteArray huge = sealed;
    huge.replace(8, 4, QByteArray(4, '\xff'));
    QCOMPARE(SyncFile::open(huge, kPassword, read), SyncFile::Error::WrongPasswordOrDamaged);

    QByteArray newer = sealed;
    newer[7] = 2;
    QCOMPARE(SyncFile::open(newer, kPassword, read), SyncFile::Error::NewerFormat);
    QCOMPARE(SyncFile::open({}, kPassword, read), SyncFile::Error::NotASyncFile);
    QCOMPARE(SyncFile::open(QByteArray(500, 'x'), kPassword, read), SyncFile::Error::NotASyncFile);
    QVERIFY(read.database.isEmpty());
}

void SyncTest::fileHidesTheData()
{
    exportAs(QStringLiteral("a.fdsync"));
    QFile exported(m_dir->filePath(QStringLiteral("a.fdsync")));
    QVERIFY(exported.open(QIODevice::ReadOnly));
    const QByteArray data = exported.readAll();
    QVERIFY(!data.contains("SQLite"));
    QVERIFY(!data.contains("Desktop"));
    QVERIFY(!data.contains("computer"));
    // The unencrypted copy is gone.
    for (const QString& name : filesOf(QStringLiteral("desktop"))) {
        QVERIFY2(name.startsWith(QLatin1String("finance_dashboard.db")), qPrintable(name));
    }
}

// ── Database and controller ───────────────────────────────────────────────────

void SyncTest::digestFollowsTheData()
{
    Database& db = Database::instance();
    const QByteArray before = db.contentDigest();
    QCOMPARE(before.size(), 64);
    QCOMPARE(db.contentDigest(), before);
    // The history itself and the online prices are not data of the user.
    QVERIFY(db.recordSync());
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("INSERT INTO asset_online_prices (asset_id, date, price) VALUES (1, '2026-01-01', 2);")));
    query.finish();
    QCOMPARE(db.contentDigest(), before);
    QCOMPARE(db.syncHistory(), QByteArrayList{before});

    add(QStringLiteral("More"));
    QVERIFY(db.contentDigest() != before);
    // A copy has the same digest.
    const QByteArray after = db.contentDigest();
    const QString copy = m_dir->filePath(QStringLiteral("copy.db"));
    QVERIFY(db.copyTo(copy));
    use(copy);
    QCOMPARE(db.contentDigest(), after);
}

void SyncTest::exportThenImport()
{
    exportAs(QStringLiteral("a.fdsync"));
    // The same computer: nothing to import.
    openAs(QStringLiteral("a.fdsync"), State::Same, false);
    QVERIFY(!m_sync->canImport());
    QVERIFY(!m_sync->importOpened());

    use(m_laptop);
    openAs(QStringLiteral("a.fdsync"), State::FirstSync, true);
    QVERIFY(m_sync->canImport());
    QCOMPARE(m_sync->comparison().size(), 6);
    // Opening changes nothing.
    QCOMPARE(categories(), QStringList{QStringLiteral("Laptop")});

    QSignalSpy reset(m_sync.get(), &DatabaseSyncController::databaseReset);
    QVERIFY2(m_sync->importOpened(), qPrintable(m_sync->report()));
    QCOMPARE(reset.count(), 1);
    QVERIFY(!m_sync->canImport());
    QVERIFY(m_sync->comparison().isEmpty());
    QCOMPARE(categories(), QStringList{QStringLiteral("Desktop")});
    QCOMPARE(Database::instance().sqlDatabase().databaseName(), m_laptop);

    // The data from before are kept, and the report tells where.
    const QStringList kept = filesOf(QStringLiteral("laptop")).filter(QStringLiteral(".before-import-"));
    QCOMPARE(kept.size(), 1);
    QVERIFY(m_sync->report().contains(kept.first()));
    QVERIFY(filesOf(QStringLiteral("laptop")).filter(QStringLiteral("sync-")).isEmpty());
    use(m_dir->filePath(QStringLiteral("laptop/") + kept.first()));
    QCOMPARE(categories(), QStringList{QStringLiteral("Laptop")});
}

void SyncTest::changesGoBackAndForth()
{
    exportAs(QStringLiteral("1.fdsync"));
    use(m_laptop);
    openAs(QStringLiteral("1.fdsync"), State::FirstSync, true);
    QVERIFY(m_sync->importOpened());
    add(QStringLiteral("From the laptop"));
    exportAs(QStringLiteral("2.fdsync"));

    use(m_desktop);
    openAs(QStringLiteral("2.fdsync"), State::Newer, false);
    QVERIFY(m_sync->importOpened());
    add(QStringLiteral("From the desktop"));
    // Several exports, and only the last one goes to the laptop.
    exportAs(QStringLiteral("3.fdsync"));
    add(QStringLiteral("Again"));
    exportAs(QStringLiteral("4.fdsync"));

    use(m_laptop);
    openAs(QStringLiteral("4.fdsync"), State::Newer, false);
    QVERIFY(m_sync->importOpened());
    QCOMPARE(categories(), (QStringList{QStringLiteral("Desktop"), QStringLiteral("From the laptop"),
                                        QStringLiteral("From the desktop"), QStringLiteral("Again")}));
}

void SyncTest::changesOnBothSidesAreReported()
{
    exportAs(QStringLiteral("1.fdsync"));
    use(m_laptop);
    QCOMPARE(m_sync->openFile(file(QStringLiteral("1.fdsync")), kPassword), QString());
    QVERIFY(m_sync->importOpened());
    add(QStringLiteral("From the laptop"));
    exportAs(QStringLiteral("2.fdsync"));

    // A change of the desktop that no file has.
    use(m_desktop);
    add(QStringLiteral("Not exported"));
    openAs(QStringLiteral("2.fdsync"), State::Diverged, true);
}

void SyncTest::changesExportedOnBothSidesAreReported()
{
    exportAs(QStringLiteral("1.fdsync"));
    use(m_laptop);
    QCOMPARE(m_sync->openFile(file(QStringLiteral("1.fdsync")), kPassword), QString());
    QVERIFY(m_sync->importOpened());
    add(QStringLiteral("From the laptop"));
    exportAs(QStringLiteral("laptop.fdsync"));

    // The desktop exported its change, but the laptop never imported it.
    use(m_desktop);
    add(QStringLiteral("From the desktop"));
    exportAs(QStringLiteral("desktop.fdsync"));
    openAs(QStringLiteral("laptop.fdsync"), State::Diverged, true);
}

void SyncTest::olderFileIsReported()
{
    exportAs(QStringLiteral("old.fdsync"));
    add(QStringLiteral("Later"));
    openAs(QStringLiteral("old.fdsync"), State::Older, true);
}

void SyncTest::failuresChangeNothing()
{
    exportAs(QStringLiteral("a.fdsync"));
    use(m_laptop);
    QVERIFY(m_sync->openFile(file(QStringLiteral("a.fdsync")), QStringLiteral("another one")).contains(QLatin1String("password")));
    QVERIFY(!m_sync->openFile(file(QStringLiteral("missing.fdsync")), kPassword).isEmpty());
    QVERIFY(m_sync->openFile(QUrl::fromLocalFile(m_desktop), kPassword).contains(QLatin1String("not a sync file")));
    QVERIFY(!m_sync->canImport());
    QVERIFY(!m_sync->importOpened());

    // A short password, a folder that does not exist, the database itself.
    QVERIFY(!m_sync->exportTo(file(QStringLiteral("b.fdsync")), QStringLiteral("short")));
    QVERIFY(!m_sync->exportTo(file(QStringLiteral("no/b.fdsync")), kPassword));
    QVERIFY(m_sync->failed());
    QVERIFY(!m_sync->exportTo(QUrl::fromLocalFile(m_laptop), kPassword));
    QVERIFY(!QFileInfo::exists(m_dir->filePath(QStringLiteral("b.fdsync"))));
    QCOMPARE(categories(), QStringList{QStringLiteral("Laptop")});

    // A file that decrypts, but holds no database: the data come back.
    SyncFile::Content junk;
    junk.database = QByteArray(4096, 'x');
    junk.summary.digest = "junk";
    QFile out(m_dir->filePath(QStringLiteral("junk.fdsync")));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(SyncFile::seal(junk, kPassword));
    out.close();
    QCOMPARE(m_sync->openFile(file(QStringLiteral("junk.fdsync")), kPassword), QString());
    QVERIFY(!m_sync->importOpened());
    QVERIFY(m_sync->failed());
    QCOMPARE(categories(), QStringList{QStringLiteral("Laptop")});
}

void SyncTest::newerSchemaIsRefused()
{
    SyncFile::Content newer;
    newer.database = QByteArray(10, 'x');
    newer.summary.schemaVersion = Database::kSchemaVersion + 1;
    QFile out(m_dir->filePath(QStringLiteral("newer.fdsync")));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(SyncFile::seal(newer, kPassword));
    out.close();
    QVERIFY(m_sync->openFile(file(QStringLiteral("newer.fdsync")), kPassword).contains(QLatin1String("Update the app")));
    QVERIFY(!m_sync->canImport());
}

// The laptop has the app of schema version 15, the desktop the current one.
void SyncTest::olderSchemaIsUpgraded()
{
    Database& db = Database::instance();
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("INSERT INTO investment_assets (account_id, name) VALUES (1, 'ETF World');")));
    // The same data in the older schema have the same digest.
    const QByteArray current = db.contentDigest();
    for (const char* column : {"region", "sector", "risk_currency"}) {
        QVERIFY(query.exec(QStringLiteral("ALTER TABLE investment_assets DROP COLUMN %1;").arg(QLatin1String(column))));
    }
    QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 15;")));
    query.finish();
    query = QSqlQuery();
    QCOMPARE(db.contentDigest(), current);
    exportAs(QStringLiteral("old-schema.fdsync"));

    // The desktop updates its app: the data are still the same.
    use(m_desktop);
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QCOMPARE(db.contentDigest(), current);
    openAs(QStringLiteral("old-schema.fdsync"), State::Same, false);

    // A computer with the current schema imports the older file.
    use(m_laptop);
    openAs(QStringLiteral("old-schema.fdsync"), State::FirstSync, true);
    QVERIFY2(m_sync->importOpened(), qPrintable(m_sync->report()));
    QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
    QCOMPARE(categories(), QStringList{QStringLiteral("Desktop")});
    QCOMPARE(db.contentDigest(), current);
}

// The import gives the same rows in every table, with the columns of the last
// schema steps too.
void SyncTest::everyColumnTravels()
{
    const auto rows = []() {
        QStringList all;
        QSqlQuery query(Database::instance().sqlDatabase());
        const bool ok = query.exec(QStringLiteral("SELECT * FROM investment_assets ORDER BY id;"));
        while (ok && query.next()) {
            const QSqlRecord record = query.record();
            for (int i = 0; i < record.count(); ++i) {
                all.append(record.fieldName(i) + QLatin1Char('=') + record.value(i).toString());
            }
        }
        return all;
    };
    {
        QSqlQuery query(Database::instance().sqlDatabase());
        QVERIFY(query.exec(QStringLiteral("INSERT INTO investment_assets (account_id, name, region, sector, risk_currency) "
                                          "VALUES (1, 'ETF World', 'world', 'technology', 'USD');")));
    }
    const QStringList before = rows();
    QVERIFY(before.contains(QStringLiteral("region=world")));
    QVERIFY(before.contains(QStringLiteral("sector=technology")));
    QVERIFY(before.contains(QStringLiteral("risk_currency=USD")));
    const QByteArray digest = Database::instance().contentDigest();
    exportAs(QStringLiteral("a.fdsync"));

    use(m_laptop);
    QCOMPARE(m_sync->openFile(file(QStringLiteral("a.fdsync")), kPassword), QString());
    QVERIFY(m_sync->importOpened());
    QCOMPARE(rows(), before);
    QCOMPARE(Database::instance().contentDigest(), digest);
}

void SyncTest::keepsTheLastReplacedDatabases()
{
    const QDir dir(QFileInfo(m_desktop).dir());
    for (int year = 2001; year <= 2007; ++year) {
        QFile old(dir.filePath(QStringLiteral("finance_dashboard.before-import-%1-01-01_00-00-00.db").arg(year)));
        QVERIFY(old.open(QIODevice::WriteOnly));
    }
    // Another copy of the app: never removed here.
    QFile other(dir.filePath(QStringLiteral("finance_dashboard.backup-2001-01-01_00-00-00.db")));
    QVERIFY(other.open(QIODevice::WriteOnly));
    other.close();

    use(m_laptop);
    exportAs(QStringLiteral("a.fdsync"));
    use(m_desktop);
    QCOMPARE(m_sync->openFile(file(QStringLiteral("a.fdsync")), kPassword), QString());
    QVERIFY(m_sync->importOpened());

    const QStringList kept = filesOf(QStringLiteral("desktop")).filter(QStringLiteral(".before-import-"));
    QCOMPARE(kept.size(), DatabaseSyncController::kKeptDatabases);
    QVERIFY(kept.first().contains(QLatin1String("2004")));
    QVERIFY(m_sync->report().contains(kept.last()));
    QVERIFY(other.exists());
}

void SyncTest::passwordRules()
{
    QVERIFY(!m_sync->passwordProblem(QStringLiteral("1234567"), QStringLiteral("1234567")).isEmpty());
    QVERIFY(!m_sync->passwordProblem(QStringLiteral("12345678"), QStringLiteral("12345679")).isEmpty());
    QVERIFY(m_sync->passwordProblem(QStringLiteral("12345678"), QStringLiteral("12345678")).isEmpty());
    QVERIFY(m_sync->suggestedFile().isLocalFile());
    QVERIFY(m_sync->fileName(m_sync->suggestedFile()).endsWith(QLatin1String(".fdsync")));
}

QTEST_GUILESS_MAIN(SyncTest)
#include "sync_test.moc"
