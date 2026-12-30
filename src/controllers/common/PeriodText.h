#ifndef FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H
#define FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H

#include <QDate>
#include <QString>

// The texts of a comparison with the period before (calc/Periods.h).
namespace PeriodText {

// The name of the period before: "2025, same dates", "November 2026, same
// dates" or "12 months before". Empty for the whole history.
[[nodiscard]] QString before(int months, const QDate& today);
// The same for a period in days: "7 days before".
[[nodiscard]] QString daysBefore(int days);

// "2025, same dates: +4,2 %": a figure of the period before. Empty when one of
// the two is empty.
[[nodiscard]] QString figure(const QString& name, const QString& value);

// `sub`, then the figure on its own line, for the small text of a card.
[[nodiscard]] QString withFigure(const QString& sub, const QString& name, const QString& value);

} // namespace PeriodText

#endif // FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H
