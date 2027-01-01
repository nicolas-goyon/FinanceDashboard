#ifndef FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H
#define FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H

#include "calc/LookBackPeriod.h"

#include <QDate>
#include <QString>
#include <QVariantList>
#include <QVector>

// The texts of a period, and of its comparison with the period before
// (calc/Periods.h).
namespace PeriodText {

// The name of the period before: "2025, same dates", "November 2026, same
// dates" or "12 months before". Empty for the whole history.
[[nodiscard]] QString before(int months, const QDate& today);
// The same for a period in days: "7 days before".
[[nodiscard]] QString daysBefore(int days);

// The name of the period, after a figure: "this year", "this month", "over 12
// months", "over 5 years". Empty for the whole history.
[[nodiscard]] QString during(int months);
[[nodiscard]] QString duringDays(int days);
// "since 07/01/2026"
[[nodiscard]] QString since(const QDate& day);

// "since 07/01/2026 · 8 000,00 € already there": the money paid in since the
// first data, with the part that was there when the data begins (empty: none).
[[nodiscard]] QString sinceWithOpening(const QDate& day, const QString& opening);

// The small text of a figure of the period: its period, then the same figure
// since the first data. "this year · 1 200,00 € in all".
[[nodiscard]] QString withTotal(const QString& period, const QString& total);

// "2025, same dates: +4,2 %": a figure of the period before. Empty when one of
// the two is empty.
[[nodiscard]] QString figure(const QString& name, const QString& value);

// `sub`, then the figure on its own line, for the small text of a card.
[[nodiscard]] QString withFigure(const QString& sub, const QString& name, const QString& value);

// The periods of a Look back page (calc/LookBackPeriod.h), for a ChipGroup:
// [{ value, label }].
[[nodiscard]] QVariantList choices(const QVector<int>& periods);
// The name of LookBackPeriod::before(): "2025, same dates", "2025", "3 years
// before" or "From 01/01/2026 to 30/06/2026". Empty for the whole history.
[[nodiscard]] QString lookBackBefore(int period, const LookBackPeriod::Range& before);

} // namespace PeriodText

#endif // FINANCEDASHBOARD_CONTROLLERS_COMMON_PERIODTEXT_H
