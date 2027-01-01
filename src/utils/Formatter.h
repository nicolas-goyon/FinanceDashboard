#ifndef FINANCEDASHBOARD_UTILS_FORMATTER_H
#define FINANCEDASHBOARD_UTILS_FORMATTER_H

#include <QChar>
#include <QDate>
#include <QLatin1String>
#include <QString>
#include <Qt>
#include <cmath>
#include <cstdint>

// ── Fmt — display formatting utilities ───────────────────────────────────────
//
// Usage:
//   Fmt::currency() = Fmt::Currency::EUR;  // or USD — set once at startup
//   QString s = Fmt::money(12345.6);       // "12 345,60 €"
//   QString s = Fmt::money(-500.0, true);  // "-500,00 €"
//   QString s = Fmt::money(80.5,   true);  // "+80,50 €"
//   QString s = Fmt::money(80.5, Fmt::currencyFromCode(account.currency)); // "80,50 $"
//   QString s = Fmt::dateOrDash(someDate); // "16/07/2026" or "—" if invalid

namespace Fmt {

namespace detail {
constexpr int kCentsPerUnit = 100;              // 100 cents per euro/dollar
constexpr char16_t kNarrowNoBreakSpace = 0x202F; // U+202F thousands separator
// Larger amounts are not formatted: the cents would not fit a long long, and
// no amount of this app comes near it.
constexpr double kMaxAmount = 1e15;
} // namespace detail

enum class Currency : std::uint8_t { EUR, USD };

/// Global currency switch — change this one value to re-label the whole app.
/// Wrapped in a function (function-local static) rather than a raw global
/// variable so there is no mutable global at namespace scope
/// (cppcoreguidelines-avoid-non-const-global-variables); the mutable state
/// itself is unchanged, still "set once at startup" via `Fmt::currency() = ...`.
inline Currency& currency()
{
    static Currency instance = Currency::EUR;
    return instance;
}

/// The currency of an account, from its `currency` column ("EUR" or "USD",
/// see AccountsManagePage.qml's currency selector). Anything else is EUR.
inline Currency currencyFromCode(const QString& code)
{
    return code.compare(QLatin1String("USD"), Qt::CaseInsensitive) == 0 ? Currency::USD : Currency::EUR;
}

/// "€" or "$", for a label that names the unit (a chart axis, say).
inline QString currencySymbol(Currency unit)
{
    return unit == Currency::USD ? QStringLiteral("$") : QStringLiteral("€");
}

/// Format a monetary value using French locale conventions:
///   - Thousands separator : narrow no-break space (U+202F)
///   - Decimal separator   : comma
///   - Currency symbol     : placed after the amount with a space
///       EUR → "1 234,56 €"
///       USD → "1 234,56 $"
///
/// The value is rounded to cents first, and the sign comes from the rounded
/// value: -0.001 is "0,00 €", not "-0,00 €". NaN, an infinity and an amount
/// above 10^15 give "—" (#48).
///
/// @param value    Amount to format (negative → minus sign prepended).
/// @param unit     The currency of the amount (the account's, for an amount
///                 of one account).
/// @param showPlus Prepend '+' to a value above 0 when true (0 has no sign).
inline QString money(double value, Currency unit, bool showPlus = false)
{
    if (!std::isfinite(value) || std::abs(value) > detail::kMaxAmount) {
        return QStringLiteral("—");
    }
    const long long totalCents = std::llround(value * detail::kCentsPerUnit);
    const bool negative = totalCents < 0;
    const long long absCents = negative ? -totalCents : totalCents;
    const long long intPart = absCents / detail::kCentsPerUnit;
    const auto cents = static_cast<int>(absCents % detail::kCentsPerUnit);

    // Group integer part with narrow no-break spaces (U+202F) every 3 digits
    const QString intStr = QString::number(intPart);
    QString grouped;
    const int len = static_cast<int>(intStr.length());
    for (int i = 0; i < len; ++i) {
        if (i > 0 && (len - i) % 3 == 0) {
            grouped += QChar(detail::kNarrowNoBreakSpace);
        }
        grouped += intStr.at(i);
    }

    // Assemble amount:  "1 234,56"
    const QString amount = grouped
                         + QLatin1Char(',')
                         + QString::number(cents).rightJustified(2, QLatin1Char('0'));

    // Sign prefix
    QString sign;
    if (negative)      { sign = QStringLiteral("-"); }
    else if (showPlus && totalCents > 0) { sign = QStringLiteral("+"); }

    // Currency symbol (after the amount, French convention), after a narrow
    // no-break space (U+202F)
    return sign + amount + QChar(detail::kNarrowNoBreakSpace) + currencySymbol(unit);
}

/// money() in the currency of the app (currency()).
inline QString money(double value, bool showPlus = false)
{
    return money(value, currency(), showPlus);
}

/// Display-format a date as "dd/MM/yyyy", or "—" when invalid/unset.
inline QString dateOrDash(const QDate& date)
{
    return date.isValid() ? date.toString(QStringLiteral("dd/MM/yyyy")) : QStringLiteral("—");
}

} // namespace Fmt

#endif // FINANCEDASHBOARD_UTILS_FORMATTER_H
