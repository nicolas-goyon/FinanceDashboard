#ifndef FINANCEDASHBOARD_UTILS_ACCOUNTHASHING_H
#define FINANCEDASHBOARD_UTILS_ACCOUNTHASHING_H

#include <QChar>
#include <QLatin1Char>
#include <QString>

#include <algorithm>

// ── AccountHashing ───────────────────────────────────────────────────────────
//
// Until v0.3.0 the app stored an HMAC-SHA256 of the IBAN of an account (64
// characters). Schema step 5 puts these values in one form, and schema step 7
// removes them (Database::migrateTo7()): a person with the database could find
// the IBAN by brute force. Only the upgrades use this file.

namespace AccountHashing {

// The form in which the app stored a fingerprint (#47): no spaces around it, in
// lower case.
inline QString storedForm(const QString& hash)
{
    return hash.trimmed().toLower();
}

// True when `hash` (in its stored form) is a fingerprint of before v0.3.0:
// 64 hexadecimal characters. For schema step 5 only.
inline bool isFingerprint(const QString& hash)
{
    constexpr qsizetype kHexLength = 64; // SHA-256: 32 bytes
    return hash.size() == kHexLength && std::all_of(hash.cbegin(), hash.cend(), [](QChar character) {
               return (character >= QLatin1Char('0') && character <= QLatin1Char('9'))
                      || (character >= QLatin1Char('a') && character <= QLatin1Char('f'));
           });
}

} // namespace AccountHashing

#endif // FINANCEDASHBOARD_UTILS_ACCOUNTHASHING_H
