#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEXT_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEXT_H

#include "models/Project.h"
#include "utils/Formatter.h"

#include <QChar>
#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>

// The amounts, rates, durations and months of the Projects pages.
namespace ProjectText {

// Whole units: an estimate has no cents.
[[nodiscard]] inline QString money(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("—");
    }
    const double units = std::round(value);
    // A space that does not break: the currency stays with the amount.
    return (units < 0 ? QStringLiteral("-") : QString()) + QLocale(QLocale::French).toString(std::abs(units), 'f', 0)
        + QChar(QChar::Nbsp) + Fmt::currencySymbol(Fmt::currency());
}

// "3,9 %" from 0.039: at most 2 decimals.
[[nodiscard]] inline QString percent(double fraction)
{
    constexpr double kPercent = 100.0;
    const double value = std::round(fraction * kPercent * kPercent) / kPercent;
    return QLocale(QLocale::French).toString(value == 0 ? 0.0 : value, 'g', QLocale::FloatingPointShortest) + QChar(QChar::Nbsp)
        + QLatin1Char('%');
}

[[nodiscard]] inline QString duration(int months)
{
    constexpr int kYear = 12;
    const int years = months / kYear;
    const int rest = months % kYear;
    const auto text = [](const char* source) { return QCoreApplication::translate("ProjectText", source); };
    QStringList parts;
    if (years > 0) {
        parts.append(years == 1 ? text(QT_TRANSLATE_NOOP("ProjectText", "1 year"))
                                : text(QT_TRANSLATE_NOOP("ProjectText", "%1 years")).arg(years));
    }
    if (rest > 0 || years == 0) {
        parts.append(rest == 1 ? text(QT_TRANSLATE_NOOP("ProjectText", "1 month"))
                               : text(QT_TRANSLATE_NOOP("ProjectText", "%1 months")).arg(rest));
    }
    return parts.join(QLatin1Char(' '));
}

// The result of a line, with its unit.
[[nodiscard]] inline QString value(double number, Data::ProjectUnit unit)
{
    constexpr double kSmall = 1000.0; // under it, the cents count
    constexpr double kHalfCent = 0.005;
    constexpr double kCents = 100.0;
    constexpr int kDigits = 4;
    const QLocale french(QLocale::French);
    switch (unit) {
    case Data::ProjectUnit::Money:
        return std::abs(number) < kSmall && std::abs(number - std::round(number)) > kHalfCent ? Fmt::money(number) : money(number);
    case Data::ProjectUnit::Percent: return percent(number);
    case Data::ProjectUnit::Months:
        return QCoreApplication::translate("ProjectText", "%1 months").arg(french.toString(number, 'g', kDigits));
    case Data::ProjectUnit::Number: break;
    }
    return french.toString(std::round(number * kCents) / kCents, 'g', QLocale::FloatingPointShortest);
}

// "2 purchases, 1 sale"
[[nodiscard]] inline QString summary(const Data::Project& project)
{
    const auto text = [](const char* source) { return QCoreApplication::translate("ProjectText", source); };
    const auto sales = std::count_if(project.events.cbegin(), project.events.cend(), [](const Data::ProjectEvent& event) { return event.sale; });
    const auto purchases = project.events.size() - sales;
    if (purchases == 0) {
        return text(QT_TRANSLATE_NOOP("ProjectText", "No purchase"));
    }
    const QString bought = purchases == 1 ? text(QT_TRANSLATE_NOOP("ProjectText", "1 purchase"))
                                          : text(QT_TRANSLATE_NOOP("ProjectText", "%1 purchases")).arg(purchases);
    if (sales == 0) {
        return bought;
    }
    return bought + QStringLiteral(", ") + (sales == 1 ? text(QT_TRANSLATE_NOOP("ProjectText", "1 sale"))
                                                       : text(QT_TRANSLATE_NOOP("ProjectText", "%1 sales")).arg(sales));
}

// "December 2029"
[[nodiscard]] inline QString month(const QDate& date)
{
    return QLocale().toString(date, QStringLiteral("MMMM yyyy"));
}

} // namespace ProjectText

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEXT_H
