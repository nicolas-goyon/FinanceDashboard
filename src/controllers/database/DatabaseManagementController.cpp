#include "DatabaseManagementController.h"

#include "db/Database.h"
#include "models/DefaultAccounts.h"
#include "models/Transaction.h"

#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtLogging>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)

namespace {
constexpr int kStatusClearDelayMs = 4000; // how long a status message stays visible
} // namespace

DatabaseManagementController::DatabaseManagementController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{}

void DatabaseManagementController::resetDatabase()
{
    if (!Database::instance().resetAll()) {
        // The status says "see application log": the log has the cause (#49).
        qWarning().noquote() << "[DatabaseManagementController] reset failed:" << Database::instance().lastError();
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not reset the database. See the application log."));
        return;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Reset complete. The database is empty."));
    emit databaseReset();
}

void DatabaseManagementController::resetToMock()
{
    if (!Database::instance().resetAll()) {
        // The status says "see application log": the log has the cause (#49).
        qWarning().noquote() << "[DatabaseManagementController] reset failed:" << Database::instance().lastError();
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not reset the database. See the application log."));
        return;
    }
    if (!seedMockData()) {
        // The reset is done: the pages reload what was written.
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not write all the mock data. See the application log."));
        emit databaseReset();
        return;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Database reset to mock data"));
    emit databaseReset();
}

void DatabaseManagementController::resetAccountTypes()
{
    replaceAccountTypes({}, tr("✓  Account types removed"));
}

void DatabaseManagementController::resetAccountTypesToDefaults()
{
    replaceAccountTypes(Data::defaultAccountTypes(), tr("✓  Account types reset to the defaults"));
}

void DatabaseManagementController::resetAccountCategories()
{
    replaceAccountCategories({}, tr("✓  Account categories removed"));
}

void DatabaseManagementController::resetAccountCategoriesToDefaults()
{
    replaceAccountCategories(Data::defaultAccountCategories(), tr("✓  Account categories reset to the defaults"));
}

void DatabaseManagementController::replaceAccountTypes(const QStringList& types, const QString& doneText)
{
    int cleared = 0;
    if (!Database::instance().replaceAccountTypes(types, cleared)) {
        qWarning().noquote() << "[DatabaseManagementController] account type reset failed:"
                             << Database::instance().lastError();
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not reset the account types. See the application log."));
        return;
    }
    setAccountResetStatus(doneText, cleared);
}

void DatabaseManagementController::replaceAccountCategories(const QVector<Data::DefaultAccountCategory>& categories,
                                                            const QString& doneText)
{
    int cleared = 0;
    if (!Database::instance().replaceAccountCategories(categories, cleared)) {
        qWarning().noquote() << "[DatabaseManagementController] account category reset failed:"
                             << Database::instance().lastError();
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not reset the account categories. See the application log."));
        return;
    }
    setAccountResetStatus(doneText, cleared);
}

void DatabaseManagementController::setAccountResetStatus(const QString& doneText, int clearedAccounts)
{
    QString text = doneText;
    if (clearedAccounts > 0) {
        text = tr("%1 — %2 account(s) changed").arg(doneText, QString::number(clearedAccounts));
    }
    setStatus(StatusMessage::Level::Success, text);
    emit databaseReset();
}

bool DatabaseManagementController::clearTransactionsForAccount(int accountId)
{
    if (accountId < 0) {
        return false;
    }
    if (!Database::instance().clearTransactionsForAccount(accountId)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not clear transactions for this account"));
        return false;
    }
    setStatus(StatusMessage::Level::Success, tr("✓  Cleared transactions for this account"));
    return true;
}

void DatabaseManagementController::setProdDatabasePath(const QString& path)
{
    if (path == m_prodDatabasePath) {
        return;
    }
    m_prodDatabasePath = path;
    emit prodDatabaseChanged();
}

bool DatabaseManagementController::prodDatabaseFound() const
{
    return !m_prodDatabasePath.isEmpty() && QFileInfo(m_prodDatabasePath).isFile();
}

QString DatabaseManagementController::prodDatabaseText() const
{
    if (m_prodDatabasePath.isEmpty()) {
        return {};
    }
    const QString path = QDir::toNativeSeparators(m_prodDatabasePath);
    if (!prodDatabaseFound()) {
        return tr("There is no prod database at %1. Start Finance Dashboard once, then come back "
                              "to this page.")
            .arg(path);
    }
    // While the prod app runs, its last changes can be in the -wal file only.
    QDateTime changed = QFileInfo(m_prodDatabasePath).lastModified();
    const QFileInfo wal(m_prodDatabasePath + QStringLiteral("-wal"));
    if (wal.exists() && wal.size() > 0 && wal.lastModified() > changed) {
        changed = wal.lastModified();
    }
    return tr("Prod database: %1 — last change on %2")
        .arg(path, changed.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
}

void DatabaseManagementController::refreshProdDatabase()
{
    emit prodDatabaseChanged();
}

void DatabaseManagementController::copyProdDatabase()
{
    if (m_prodDatabasePath.isEmpty()) {
        return;
    }
    Database& database = Database::instance();
    QString keptPath;
    m_copyFailed = !database.replaceWithCopyOf(m_prodDatabasePath, keptPath);
    if (m_copyFailed) {
        m_copyReport = database.lastError();
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not copy the database. See the message below."));
    } else {
        m_copyReport = tr("The Test app now uses a copy of the prod database.\n\n"
                                      "The Test data from before the copy is in:\n%1")
                           .arg(QDir::toNativeSeparators(keptPath));
        const QString upgrade = database.upgradeReport();
        if (!upgrade.isEmpty()) {
            m_copyReport += QStringLiteral("\n\n") + upgrade;
        }
        setStatus(StatusMessage::Level::Success, tr("✓  Prod database copied"));
    }
    emit copyReportChanged();
    emit prodDatabaseChanged();
    if (!m_copyFailed) {
        emit databaseReset();
    }
}

bool DatabaseManagementController::seedMockData() // static, see header
{
    Database& database = Database::instance();
    bool written = true;
    // Each write that fails makes the whole seed fail, and is logged.
    const auto check = [&written](bool ok, const char* what) {
        if (!ok) {
            qWarning() << "[DatabaseManagementController] mock data: could not write" << what;
            written = false;
        }
        return ok;
    };

    // The default account categories and account types (models/DefaultAccounts.h).
    for (const Data::DefaultAccountCategory& seedAccCat : Data::defaultAccountCategories()) {
        check(database.addAccountCategory(seedAccCat.name, seedAccCat.color) >= 0, "an account category");
    }
    for (const QString& name : Data::defaultAccountTypes()) {
        check(database.addAccountType(name) >= 0, "an account type");
    }
    for (const QString& name : Data::defaultAssetCategories()) {
        check(database.addAssetCategory(name) >= 0, "an asset category");
    }

    struct SeedAcc { QString name, type, category, currency, notes; Data::AccountKind kind; };
    static const QVector<SeedAcc> kAccountSeed = {
        { "Livret A",          "Livret A",      Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Savings")),     "EUR", "", Data::AccountKind::Savings },
        { "LDDS",              "LDDS",          Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Savings")),     "EUR", "", Data::AccountKind::Savings },
        { "Assurance Vie",     "Assurance Vie", Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Investments")), "EUR", "", Data::AccountKind::Investment },
        { "Trading account",  "CTO",           Data::accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Investments")), "EUR", "", Data::AccountKind::Investment },
    };
    // The sample operations go to the Livret A, the first demo account. Their
    // dates are relative to today, so they do not look stale months from now.
    int savingsId = -1;
    for (qsizetype i = 0; i < kAccountSeed.size(); ++i) {
        const SeedAcc& seedAcc = kAccountSeed.at(i);
        const int accountId = database.addAccount(seedAcc.name, seedAcc.type, seedAcc.category, seedAcc.currency, seedAcc.notes, seedAcc.kind);
        check(accountId >= 0, "an account");
        if (i == 0) {
            savingsId = accountId;
        }
    }
    if (savingsId >= 0) {
        struct SeedRow { int daysAgo; QString name; double debit; double credit; double balanceAfter; };
        const QVector<SeedRow> kRowSeed = {
            {150, tr("Deposit"), 0.0, 300.00, 5300.00},
            {120, tr("Deposit"), 0.0, 300.00, 5600.00},
            {75, tr("Withdrawal"), 450.00, 0.0, 5150.00},
            {30, tr("Deposit"), 0.0, 300.00, 5450.00},
        };
        const QDate today = QDate::currentDate();
        QVector<Data::Transaction> rows;
        rows.reserve(kRowSeed.size());
        for (const SeedRow& seed : kRowSeed) {
            Data::Transaction row;
            row.accountId = savingsId;
            row.operationDate = today.addDays(-seed.daysAgo);
            row.confirmationDate = row.operationDate;
            row.name = seed.name;
            row.debit = seed.debit;
            row.credit = seed.credit;
            row.balanceAfter = seed.balanceAfter;
            rows.append(row);
        }
        check(database.insertTransactions(savingsId, rows), "the sample operations");
    }
    return written;
}

void DatabaseManagementController::setStatus(StatusMessage::Level level, const QString& msg)
{
    m_status.show(level, msg);
}
