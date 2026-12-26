#ifndef FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSTEXT_H
#define FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSTEXT_H

#include <QLocale>
#include <QString>

#include <cmath>

namespace SavingsText {

// "+2,40 %", or a dash for NaN (nothing to compare with). Two decimals: the
// rates of the savings accounts have them.
[[nodiscard]] inline QString percent(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("—");
    }
    // A value that the text rounds to 0 has no sign.
    constexpr double kShown = 0.005;
    if (std::abs(value) < kShown) {
        value = 0.0;
    }
    return QStringLiteral("%1%2 %").arg(value > 0 ? QStringLiteral("+") : QString(), QLocale().toString(value, 'f', 2));
}

// "1,70 %": the rate of an account, with no sign.
[[nodiscard]] inline QString rate(double value)
{
    return QStringLiteral("%1 %").arg(QLocale().toString(value, 'f', 2));
}

} // namespace SavingsText

#endif // FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSTEXT_H
