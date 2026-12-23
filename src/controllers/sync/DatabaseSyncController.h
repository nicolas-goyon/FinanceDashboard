#ifndef FINANCEDASHBOARD_CONTROLLERS_SYNC_DATABASESYNCCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_SYNC_DATABASESYNCCONTROLLER_H

#include "sync/SyncFile.h"

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqml.h>

#include <cstdint>
#include <optional>

// ── DatabaseSyncController ────────────────────────────────────────────────────
//
// "Sync two computers" of the Database Management page (DatabaseSyncCard.qml):
// writes the database to an encrypted file (sync/SyncFile.h), and replaces the
// database with the one of such a file. The user carries the file (USB key,
// cloud folder…): the app sends nothing.
//
// An import replaces, it does not merge. openFile() decrypts the file and
// compares it with the open database, importOpened() replaces. The state tells
// the user before the replacement when this computer has data that the file
// does not have. It comes from the digests of the data at each export and
// import (Database::syncHistory()), not from the clocks of the computers.
//
// The password is never stored or logged. The unencrypted SQLite file exists
// only in a temporary folder next to the database, for the time of the call.

class DatabaseSyncController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // What the last export or import did, or why it failed. Empty at first.
    Q_PROPERTY(QString report READ report NOTIFY reportChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY reportChanged)

    // ── The file opened by openFile(), before its import ─────────────────────
    // {label, here, file} for each line of the comparison.
    Q_PROPERTY(QVariantList comparison READ comparison NOTIFY openedChanged)
    // What the import does to the data of this computer.
    Q_PROPERTY(QString stateText READ stateText NOTIFY openedChanged)
    // True when the import replaces data that the file does not have.
    Q_PROPERTY(bool losesData READ losesData NOTIFY openedChanged)
    // False when the data are the same: there is nothing to import.
    Q_PROPERTY(bool canImport READ canImport NOTIFY openedChanged)

public:
    // The opened file against the open database.
    enum class State : std::uint8_t {
        Same,      // the same data
        Newer,     // the file continues the data of this computer
        Older,     // this computer continues the data of the file
        FirstSync, // this computer never exported or imported
        Diverged,  // this computer has changes that the file does not have
    };

    // The databases replaced by an import that stay next to the database. The
    // older ones are removed after an import.
    static constexpr int kKeptDatabases = 5;

    explicit DatabaseSyncController(QObject* parent = nullptr);

    [[nodiscard]] QString report() const { return m_report; }
    [[nodiscard]] bool failed() const { return m_failed; }
    [[nodiscard]] QVariantList comparison() const;
    [[nodiscard]] QString stateText() const;
    [[nodiscard]] bool losesData() const;
    [[nodiscard]] bool canImport() const { return m_opened.has_value() && m_state != State::Same; }
    [[nodiscard]] State state() const { return m_state; }

    // Why the password of an export is refused, or an empty text.
    [[nodiscard]] Q_INVOKABLE QString passwordProblem(const QString& password, const QString& again) const;
    // A file name with the date, in the documents folder, for the file dialog.
    [[nodiscard]] Q_INVOKABLE QUrl suggestedFile() const;
    // The name of a file, for a dialog.
    [[nodiscard]] Q_INVOKABLE QString fileName(const QUrl& file) const;

    Q_INVOKABLE bool exportTo(const QUrl& file, const QString& password);

    // Reads and compares. Changes nothing. Returns the error, or an empty text.
    Q_INVOKABLE QString openFile(const QUrl& file, const QString& password);
    // Replaces the database with the opened file. The database from before is
    // kept in a file. Emits databaseReset().
    Q_INVOKABLE bool importOpened();
    // Forgets the opened file.
    Q_INVOKABLE void discardOpened();

signals:
    void reportChanged();
    void openedChanged();
    // The pages read the database again (as DatabaseManagementController).
    void databaseReset();

private:
    [[nodiscard]] static SyncFile::Summary summaryOfDatabase();
    [[nodiscard]] static State compare(const SyncFile::Summary& here, const SyncFile::Summary& file);
    static void removeOldKeptDatabases();
    bool setReport(bool failed, const QString& text); // returns !failed

    QString m_report;
    bool m_failed = false;
    std::optional<SyncFile::Content> m_opened;
    SyncFile::Summary m_here; // this computer, when the file was opened
    State m_state = State::Same;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_SYNC_DATABASESYNCCONTROLLER_H
