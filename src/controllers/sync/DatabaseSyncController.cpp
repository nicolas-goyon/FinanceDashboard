#include "DatabaseSyncController.h"

#include "db/Database.h"
#include "models/Account.h"
#include "models/Investment.h"
#include "models/Transaction.h"
#include "sync/SyncFile.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtLogging>
#include <QtTypes>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)

#include <utility>

namespace {

constexpr qint64 kMaxFileSize = qint64{1024} * 1024 * 1024;
const QString kKeptTag = QStringLiteral("before-import");

// A folder next to the database: the same disk, and the same access rights. Its
// files go with it.
QString workDirTemplate()
{
    return QFileInfo(Database::instance().sqlDatabase().databaseName()).dir().filePath(QStringLiteral("sync-XXXXXX"));
}

QString native(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

QString dateText(const QDate& date)
{
    return date.isValid() ? date.toString(QStringLiteral("dd/MM/yyyy")) : QStringLiteral("—");
}

} // namespace

DatabaseSyncController::DatabaseSyncController(QObject* parent)
    : QObject(parent)
{}

bool DatabaseSyncController::setReport(bool failed, const QString& text)
{
    m_failed = failed;
    m_report = text;
    emit reportChanged();
    return !failed;
}

QString DatabaseSyncController::passwordProblem(const QString& password, const QString& again) const
{
    if (password.size() < SyncFile::kMinPasswordLength) {
        return tr("Use at least %1 characters.").arg(SyncFile::kMinPasswordLength);
    }
    if (password != again) {
        return tr("The two passwords are not the same.");
    }
    return {};
}

QUrl DatabaseSyncController::suggestedFile() const
{
    const QString name = QStringLiteral("%1-%2.fdsync")
                             .arg(QCoreApplication::applicationName(),
                                  QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm")));
    QDir folder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    if (!folder.exists()) { // a Linux system with no documents folder
        folder = QDir::home();
    }
    return QUrl::fromLocalFile(folder.filePath(name));
}

QString DatabaseSyncController::fileName(const QUrl& file) const
{
    return QFileInfo(file.toLocalFile()).fileName();
}

SyncFile::Summary DatabaseSyncController::summaryOfDatabase()
{
    const Database& database = Database::instance();
    SyncFile::Summary summary;
    summary.computer = QSysInfo::machineHostName();
    summary.application = QCoreApplication::applicationName();
    summary.exportedAt = QDateTime::currentDateTimeUtc();
    summary.schemaVersion = Database::kSchemaVersion;
    summary.digest = database.contentDigest();
    summary.history = database.syncHistory();
    const auto seen = [&summary](const QDate& date) {
        if (date.isValid() && (!summary.lastOperation.isValid() || date > summary.lastOperation)) {
            summary.lastOperation = date;
        }
    };
    for (const Data::Account& account : database.loadAccounts()) {
        ++summary.accounts;
        for (const Data::InvestmentAsset& asset : database.loadInvestmentAssets(account.id)) {
            for (const Data::AssetOperation& operation : asset.operations) {
                ++summary.assetOperations;
                seen(operation.date);
            }
        }
    }
    for (const Data::Transaction& transaction : database.allTransactions()) {
        ++summary.transactions;
        seen(transaction.operationDate);
    }
    return summary;
}

DatabaseSyncController::State DatabaseSyncController::compare(const SyncFile::Summary& here,
                                                              const SyncFile::Summary& file)
{
    if (here.digest == file.digest) {
        return State::Same;
    }
    // The data of the file were once exactly the data of this computer.
    if (file.history.contains(here.digest)) {
        return State::Newer;
    }
    if (here.history.contains(file.digest)) {
        return State::Older;
    }
    return here.history.isEmpty() ? State::FirstSync : State::Diverged;
}

// ── Export ────────────────────────────────────────────────────────────────────

bool DatabaseSyncController::exportTo(const QUrl& file, const QString& password)
{
    const QString path = file.toLocalFile();
    if (path.isEmpty() || password.size() < SyncFile::kMinPasswordLength) {
        return setReport(true, tr("Could not export the data: choose a file and a password."));
    }
    Database& database = Database::instance();
    if (QFileInfo(path) == QFileInfo(database.sqlDatabase().databaseName())) {
        return setReport(true, tr("Could not export the data: this file is the database of the app."));
    }

    // In the history before the copy, so that the file has it too.
    if (!database.recordSync()) {
        return setReport(true, tr("Could not export the data: %1").arg(database.lastError()));
    }
    SyncFile::Content content;
    content.summary = summaryOfDatabase();
    {
        const QTemporaryDir work(workDirTemplate());
        const QString copyPath = work.filePath(QStringLiteral("export.db"));
        if (!work.isValid()) {
            return setReport(true, tr("Could not export the data: %1").arg(work.errorString()));
        }
        if (!database.copyTo(copyPath)) {
            return setReport(true, tr("Could not export the data: %1").arg(database.lastError()));
        }
        QFile copy(copyPath);
        if (!copy.open(QIODevice::ReadOnly)) {
            return setReport(true, tr("Could not export the data: %1").arg(copy.errorString()));
        }
        content.database = copy.readAll();
    }
    const QByteArray sealed = SyncFile::seal(content, password);
    if (sealed.isEmpty()) {
        return setReport(true, tr("Could not export the data: there is not enough memory."));
    }

    // QSaveFile: a write that fails leaves the file from before.
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(sealed) != sealed.size() || !out.commit()) {
        return setReport(true, tr("Could not write the file: %1").arg(out.errorString()));
    }
    qInfo() << "[DatabaseSyncController] sync file written:" << sealed.size() << "bytes";
    return setReport(false, tr("Your data are in the encrypted file:\n%1\n\nCopy this file to the other computer. "
                               "Then use \"Import…\" there, with the same password.")
                                .arg(native(path)));
}

// ── Import ────────────────────────────────────────────────────────────────────

QString DatabaseSyncController::openFile(const QUrl& file, const QString& password)
{
    discardOpened();
    QFile in(file.toLocalFile());
    if (!in.open(QIODevice::ReadOnly)) {
        return tr("Could not read the file: %1").arg(in.errorString());
    }
    if (in.size() > kMaxFileSize) {
        return tr("This file is not a sync file of Finance Dashboard.");
    }
    const QByteArray sealed = in.readAll();
    SyncFile::Content content;
    switch (SyncFile::open(sealed, password, content)) {
    case SyncFile::Error::None:
        break;
    case SyncFile::Error::NotASyncFile:
        return tr("This file is not a sync file of Finance Dashboard.");
    case SyncFile::Error::NewerFormat:
        return tr("A newer version of the app wrote this file. Update the app on this computer first.");
    case SyncFile::Error::WrongPasswordOrDamaged:
        return tr("The password is wrong, or the file is damaged.");
    case SyncFile::Error::Damaged:
        return tr("The content of the file cannot be read.");
    case SyncFile::Error::OutOfMemory:
        return tr("There is not enough memory to read the file.");
    }
    if (content.summary.schemaVersion > Database::kSchemaVersion) {
        return tr("A newer version of the app wrote this file. Update the app on this computer first.");
    }

    m_here = summaryOfDatabase();
    m_state = compare(m_here, content.summary);
    m_opened = std::move(content);
    emit openedChanged();
    return {};
}

void DatabaseSyncController::discardOpened()
{
    if (m_opened.has_value()) {
        m_opened.reset();
        emit openedChanged();
    }
}

QVariantList DatabaseSyncController::comparison() const
{
    if (!m_opened.has_value()) {
        return {};
    }
    const SyncFile::Summary& file = m_opened->summary;
    const auto line = [](const QString& label, const QString& here, const QString& inFile) {
        return QVariantMap{{QStringLiteral("label"), label},
                           {QStringLiteral("here"), here},
                           {QStringLiteral("file"), inFile}};
    };
    // The Test app and the prod app can read the files of each other.
    const QString source = file.application == m_here.application
                               ? file.computer
                               : QStringLiteral("%1 (%2)").arg(file.computer, file.application);
    return {
        line(tr("Computer"), m_here.computer, source),
        line(tr("Data of"), tr("now"), file.exportedAt.toLocalTime().toString(QStringLiteral("dd/MM/yyyy HH:mm"))),
        line(tr("Accounts"), QString::number(m_here.accounts), QString::number(file.accounts)),
        line(tr("Transactions"), QString::number(m_here.transactions), QString::number(file.transactions)),
        line(tr("Investment operations"), QString::number(m_here.assetOperations),
             QString::number(file.assetOperations)),
        line(tr("Last operation"), dateText(m_here.lastOperation), dateText(file.lastOperation)),
    };
}

bool DatabaseSyncController::losesData() const
{
    return m_opened.has_value()
           && (m_state == State::Older || m_state == State::FirstSync || m_state == State::Diverged);
}

QString DatabaseSyncController::stateText() const
{
    if (!m_opened.has_value()) {
        return {};
    }
    switch (m_state) {
    case State::Same:
        return tr("This computer already has the data of this file. There is nothing to import.");
    case State::Newer:
        return tr("This file continues the data of this computer. No change is lost.");
    case State::Older:
        return tr("This file is older than the data of this computer. The import goes back to the old data.");
    case State::FirstSync:
        return tr("This is the first sync of this computer. The file replaces all the data of this computer. The two "
                  "are not merged.");
    case State::Diverged:
        return tr("This computer has changes that are not in this file. The import replaces them. The two are not "
                  "merged.");
    }
    return {};
}

bool DatabaseSyncController::importOpened()
{
    if (!canImport()) {
        return false;
    }
    Database& database = Database::instance();
    QString keptPath;
    {
        const QTemporaryDir work(workDirTemplate());
        if (!work.isValid()) {
            return setReport(true, tr("Could not import the data: %1").arg(work.errorString()));
        }
        QFile copy(work.filePath(QStringLiteral("import.db")));
        if (!copy.open(QIODevice::WriteOnly) || copy.write(m_opened->database) != m_opened->database.size()
            || !copy.flush()) {
            return setReport(true, tr("Could not import the data: %1").arg(copy.errorString()));
        }
        copy.close();
        if (!database.replaceWithCopyOf(copy.fileName(), keptPath, kKeptTag)) {
            return setReport(true, tr("Could not import the data: %1").arg(database.lastError()));
        }
    }
    // The digest can be another one when open() upgraded the schema.
    if (!database.recordSync()) {
        qWarning().noquote() << "[DatabaseSyncController] sync history not written:" << database.lastError();
    }
    removeOldKeptDatabases();
    QString text = tr("This computer now has the data of the file.\n\nThe data from before the import are in:\n%1")
                       .arg(native(keptPath));
    if (!database.upgradeReport().isEmpty()) {
        text += QStringLiteral("\n\n") + database.upgradeReport();
    }
    discardOpened();
    setReport(false, text);
    emit databaseReset();
    return true;
}

void DatabaseSyncController::removeOldKeptDatabases()
{
    const QFileInfo database(Database::instance().sqlDatabase().databaseName());
    QDir dir = database.dir();
    const QString pattern =
        QStringLiteral("%1.%2-*.%3").arg(database.completeBaseName(), kKeptTag, database.suffix());
    // The name has the date and time: the name order is the age order.
    const QStringList kept = dir.entryList({pattern}, QDir::Files, QDir::Name);
    for (qsizetype i = 0; i < kept.size() - kKeptDatabases; ++i) {
        if (!dir.remove(kept.at(i))) {
            qWarning() << "[DatabaseSyncController] could not remove an old kept database";
        }
    }
}
