#ifndef FINANCEDASHBOARD_MODELS_REGULAROPERATION_H
#define FINANCEDASHBOARD_MODELS_REGULAROPERATION_H

#include <QDate>
#include <QString>

#include <array>
#include <cstdint>

// ── Data::RegularOperation ──────────────────────────────────────────────────
//
// A payment that comes back: a subscription, a rent, a salary, an automatic
// transfer. A row of the `regular_operations` table
// (db/tables/RegularOperationsTable.h). `id` is the SQLite row id (-1 for a row
// that is not saved yet).
//
// The table does not link the transactions. calc/RegularCalc finds them again
// from the account, the side, the merchant key, the amount and the rhythm, so
// the next import adds its payments with no other write.

namespace Data {

enum class RegularKind : std::uint8_t {
    Subscription, // streaming, phone, gym…
    Bill,         // rent, energy, insurance, taxes, loan
    Income,       // salary, benefits
    Transfer,     // to the savings or to a person: not in the expenses
};

inline constexpr std::array<RegularKind, 4> kRegularKinds = {
    RegularKind::Subscription, RegularKind::Bill, RegularKind::Income, RegularKind::Transfer};

// The text of a kind in the database and in the QML.
[[nodiscard]] inline QString regularKindToDb(RegularKind kind)
{
    switch (kind) {
    case RegularKind::Subscription: return QStringLiteral("subscription");
    case RegularKind::Bill: return QStringLiteral("bill");
    case RegularKind::Income: return QStringLiteral("income");
    case RegularKind::Transfer: return QStringLiteral("transfer");
    }
    return QStringLiteral("bill");
}

[[nodiscard]] inline bool regularKindFromDb(const QString& text, RegularKind& kind)
{
    for (const RegularKind known : kRegularKinds) {
        if (text == regularKindToDb(known)) {
            kind = known;
            return true;
        }
    }
    return false;
}

// The rhythms that the app knows, in months.
inline constexpr std::array<int, 5> kRegularPeriods = {1, 2, 3, 6, 12};

struct RegularOperation {
    int id = -1;
    int accountId = -1;
    QString name;            // shown to the user, who can change it
    QString pattern;         // the merchant key (Predict::LabelNormalizer)
    bool credit = false;     // money received
    qint64 amountCents = 0;  // the amount and the date of one of its payments:
    QDate date;              // the search of the others starts there
    int periodMonths = 1;
    RegularKind kind = RegularKind::Bill;
    bool refused = false;    // the user said no: the app does not suggest it again
};

[[nodiscard]] inline bool isValidRegularOperation(const RegularOperation& operation)
{
    bool knownPeriod = false;
    for (const int months : kRegularPeriods) {
        knownPeriod = knownPeriod || months == operation.periodMonths;
    }
    return knownPeriod && operation.accountId >= 0 && !operation.name.trimmed().isEmpty()
           && !operation.pattern.isEmpty() && operation.amountCents > 0 && operation.date.isValid()
           // Money received is never a cost, and the reverse.
           && (operation.kind == RegularKind::Transfer || operation.credit == (operation.kind == RegularKind::Income));
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_REGULAROPERATION_H
