#include "sync/SyncFile.h"

#include "third_party/monocypher/monocypher.h"

#include <QByteArray>
#include <QByteArrayList>
#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1String>
#include <QRandomGenerator>
#include <QString>
#include <QtEndian>
#include <QtTypes>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>

namespace SyncFile {

namespace {

constexpr qsizetype kMagicSize = 8;
constexpr qsizetype kNumberSize = 4;
constexpr qsizetype kSaltSize = 16;
constexpr qsizetype kNonceSize = 24;
constexpr qsizetype kTagSize = 16;
constexpr qsizetype kKeySize = 32;
constexpr qsizetype kBlocksAt = kMagicSize;
constexpr qsizetype kPassesAt = kBlocksAt + kNumberSize;
constexpr qsizetype kSaltAt = kPassesAt + kNumberSize;
constexpr qsizetype kNonceAt = kSaltAt + kSaltSize;
constexpr qsizetype kTagAt = kNonceAt + kNonceSize;
constexpr qsizetype kContentAt = kTagAt + kTagSize;

constexpr char kFormatVersion = 1;

// Argon2id: 64 MiB and 3 passes (the memory and passes of the second
// recommendation of RFC 9106, on one lane). About 0.2 s for the user, and the
// same for each password that an attacker tries.
constexpr quint32 kBlocks = 64 * 1024;
constexpr quint32 kPasses = 3;
constexpr size_t kBlockSize = 1024;
// The limits for a file that is read: its numbers are not trusted yet.
constexpr quint32 kMinBlocks = 8;
constexpr quint32 kMaxBlocks = 1024 * 1024;
constexpr quint32 kMaxPasses = 16;

using Key = std::array<uint8_t, kKeySize>;

QByteArray magic()
{
    return QByteArray("FDSYNC\0", kMagicSize - 1);
}

const uint8_t* bytes(const QByteArray& data)
{
    return reinterpret_cast<const uint8_t*>(data.constData()); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
}

uint8_t* bytes(QByteArray& data)
{
    return reinterpret_cast<uint8_t*>(data.data()); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
}

QByteArray number(quint32 value)
{
    QByteArray out(kNumberSize, '\0');
    qToLittleEndian(value, out.data());
    return out;
}

quint32 numberAt(const QByteArray& data, qsizetype at)
{
    return qFromLittleEndian<quint32>(data.constData() + at);
}

QByteArray randomBytes(qsizetype size)
{
    QByteArray out(size, '\0');
    // system(): the random source of the operating system.
    for (char& byte : out) {
        byte = static_cast<char>(QRandomGenerator::system()->bounded(256));
    }
    return out;
}

// False when there is no memory for Argon2.
bool deriveKey(const QString& password, const QByteArray& salt, quint32 blocks, quint32 passes, Key& key)
{
    struct Free {
        void operator()(void* memory) const { std::free(memory); } // NOLINT(cppcoreguidelines-no-malloc)
    };
    const std::unique_ptr<void, Free> workArea(std::malloc(size_t{blocks} * kBlockSize)); // NOLINT(cppcoreguidelines-no-malloc)
    if (!workArea) {
        return false;
    }
    // NFC: "é" is one or two characters, depending on the keyboard and the system.
    QByteArray pass = password.normalized(QString::NormalizationForm_C).toUtf8();
    crypto_argon2_config config{};
    config.algorithm = CRYPTO_ARGON2_ID;
    config.nb_blocks = blocks;
    config.nb_passes = passes;
    config.nb_lanes = 1;
    crypto_argon2_inputs inputs{};
    inputs.pass = bytes(static_cast<const QByteArray&>(pass));
    inputs.pass_size = static_cast<uint32_t>(pass.size());
    inputs.salt = bytes(salt);
    inputs.salt_size = static_cast<uint32_t>(salt.size());
    crypto_argon2(key.data(), static_cast<uint32_t>(key.size()), workArea.get(), config, inputs,
                  crypto_argon2_no_extras);
    crypto_wipe(pass.data(), static_cast<size_t>(pass.size()));
    return true;
}

QByteArray toJson(const Summary& summary)
{
    QJsonArray history;
    for (const QByteArray& digest : summary.history) {
        history.append(QString::fromLatin1(digest));
    }
    const QJsonObject json{
        {QStringLiteral("computer"), summary.computer},
        {QStringLiteral("application"), summary.application},
        {QStringLiteral("exportedAt"), summary.exportedAt.toUTC().toString(Qt::ISODate)},
        {QStringLiteral("schemaVersion"), summary.schemaVersion},
        {QStringLiteral("accounts"), summary.accounts},
        {QStringLiteral("transactions"), summary.transactions},
        {QStringLiteral("assetOperations"), summary.assetOperations},
        {QStringLiteral("lastOperation"), summary.lastOperation.toString(Qt::ISODate)},
        {QStringLiteral("digest"), QString::fromLatin1(summary.digest)},
        {QStringLiteral("history"), history},
    };
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

Summary fromJson(const QJsonObject& json)
{
    Summary summary;
    summary.computer = json.value(QLatin1String("computer")).toString();
    summary.application = json.value(QLatin1String("application")).toString();
    summary.exportedAt = QDateTime::fromString(json.value(QLatin1String("exportedAt")).toString(), Qt::ISODate);
    summary.schemaVersion = json.value(QLatin1String("schemaVersion")).toInt();
    summary.accounts = json.value(QLatin1String("accounts")).toInt();
    summary.transactions = json.value(QLatin1String("transactions")).toInt();
    summary.assetOperations = json.value(QLatin1String("assetOperations")).toInt();
    summary.lastOperation = QDate::fromString(json.value(QLatin1String("lastOperation")).toString(), Qt::ISODate);
    summary.digest = json.value(QLatin1String("digest")).toString().toLatin1();
    const QJsonArray history = json.value(QLatin1String("history")).toArray();
    for (const QJsonValue& digest : history) {
        summary.history.append(digest.toString().toLatin1());
    }
    return summary;
}

} // namespace

QByteArray seal(const Content& content, const QString& password)
{
    const QByteArray salt = randomBytes(kSaltSize);
    const QByteArray nonce = randomBytes(kNonceSize);
    Key key{};
    if (!deriveKey(password, salt, kBlocks, kPasses, key)) {
        return {};
    }

    const QByteArray json = toJson(content.summary);
    const QByteArray plain = number(static_cast<quint32>(json.size())) + json + qCompress(content.database);

    const QByteArray header = magic() + kFormatVersion + number(kBlocks) + number(kPasses) + salt + nonce;
    QByteArray tag(kTagSize, '\0');
    QByteArray cipher(plain.size(), '\0');
    crypto_aead_lock(bytes(cipher), bytes(tag), key.data(), bytes(nonce), bytes(header),
                     static_cast<size_t>(header.size()), bytes(plain), static_cast<size_t>(plain.size()));
    crypto_wipe(key.data(), key.size());
    return header + tag + cipher;
}

Error open(const QByteArray& file, const QString& password, Content& content)
{
    if (file.size() < kContentAt || !file.startsWith(magic())) {
        return Error::NotASyncFile;
    }
    if (file.at(kMagicSize - 1) != kFormatVersion) {
        return Error::NewerFormat;
    }
    const quint32 blocks = numberAt(file, kBlocksAt);
    const quint32 passes = numberAt(file, kPassesAt);
    if (blocks < kMinBlocks || blocks > kMaxBlocks || passes < 1 || passes > kMaxPasses) {
        return Error::WrongPasswordOrDamaged;
    }

    Key key{};
    if (!deriveKey(password, file.mid(kSaltAt, kSaltSize), blocks, passes, key)) {
        return Error::OutOfMemory;
    }
    const QByteArray header = file.first(kTagAt);
    const QByteArray nonce = file.mid(kNonceAt, kNonceSize);
    const QByteArray tag = file.mid(kTagAt, kTagSize);
    const QByteArray cipher = file.sliced(kContentAt);
    QByteArray plain(cipher.size(), '\0');
    const int refused = crypto_aead_unlock(bytes(plain), bytes(tag), key.data(), bytes(nonce), bytes(header),
                                           static_cast<size_t>(header.size()), bytes(cipher),
                                           static_cast<size_t>(cipher.size()));
    crypto_wipe(key.data(), key.size());
    if (refused != 0) {
        return Error::WrongPasswordOrDamaged;
    }

    if (plain.size() < kNumberSize) {
        return Error::Damaged;
    }
    const qsizetype jsonSize = numberAt(plain, 0);
    if (jsonSize > plain.size() - kNumberSize) {
        return Error::Damaged;
    }
    const QJsonDocument json = QJsonDocument::fromJson(plain.mid(kNumberSize, jsonSize));
    const QByteArray database = qUncompress(plain.sliced(kNumberSize + jsonSize));
    if (!json.isObject() || database.isEmpty()) {
        return Error::Damaged;
    }
    content.summary = fromJson(json.object());
    content.database = database;
    return Error::None;
}

} // namespace SyncFile
