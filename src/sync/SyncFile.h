#ifndef FINANCEDASHBOARD_SYNC_SYNCFILE_H
#define FINANCEDASHBOARD_SYNC_SYNCFILE_H

#include <QByteArray>
#include <QByteArrayList>
#include <QDate>
#include <QDateTime>
#include <QString>

#include <cstdint>

// ── SyncFile — the encrypted file that carries the database to another PC ─────
//
// The file (all numbers little-endian):
//
//   magic       8 bytes   "FDSYNC" 0x00 0x01 (the last byte: format version)
//   blocks      4 bytes   Argon2id memory, in KiB
//   passes      4 bytes   Argon2id passes
//   salt       16 bytes   random, new for each file
//   nonce      24 bytes   random, new for each file
//   tag        16 bytes   Poly1305
//   content               XChaCha20
//
// The key is Argon2id(password as NFC UTF-8, salt). The fields before the tag
// are authenticated too. The content is a JSON summary (length on 4 bytes, then
// the text) and the SQLite file, compressed. So a reader without the password
// sees only the size of the file.
//
// No database and no UI here: DatabaseSyncController reads and writes the
// files, Database makes and replaces the SQLite file.

namespace SyncFile {

inline constexpr int kMinPasswordLength = 8;

// What the content says about itself, for the comparison before an import.
struct Summary {
    QString    computer;
    QString    application;
    QDateTime  exportedAt; // UTC
    int        schemaVersion = 0;
    int        accounts = 0;
    int        transactions = 0;
    int        assetOperations = 0;
    QDate      lastOperation;
    // Database::contentDigest() of the database in the file, and the digests
    // that its data had at the syncs before (Database::syncHistory()).
    QByteArray     digest;
    QByteArrayList history;
};

struct Content {
    Summary    summary;
    QByteArray database; // the SQLite file
};

enum class Error : std::uint8_t {
    None,
    NotASyncFile,
    NewerFormat,             // a newer version of the app wrote it
    WrongPasswordOrDamaged,  // the encryption cannot tell which one
    Damaged,                 // decrypted, but the content cannot be read
    OutOfMemory,
};

// The bytes of the file. Empty only when the memory for the key is not there.
[[nodiscard]] QByteArray seal(const Content& content, const QString& password);

// Reads `file` into `content`; `content` does not change on an error.
[[nodiscard]] Error open(const QByteArray& file, const QString& password, Content& content);

} // namespace SyncFile

#endif // FINANCEDASHBOARD_SYNC_SYNCFILE_H
