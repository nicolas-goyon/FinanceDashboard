#include "PeriodText.h"

#include "calc/Periods.h"

#include <QCoreApplication>
#include <QLocale>

namespace PeriodText {

QString before(int months, const QDate& today)
{
    switch (months) {
    case Periods::kAll: return {};
    case Periods::kThisYear:
        return QCoreApplication::translate("PeriodText", "%1, same dates").arg(Periods::before(months, today).year());
    case Periods::kThisMonth:
        return QCoreApplication::translate("PeriodText", "%1, same dates")
            .arg(QLocale().toString(Periods::before(months, today), QStringLiteral("MMMM yyyy")));
    default: return QCoreApplication::translate("PeriodText", "%n month(s) before", nullptr, months);
    }
}

QString daysBefore(int days)
{
    return QCoreApplication::translate("PeriodText", "%n day(s) before", nullptr, days);
}

QString figure(const QString& name, const QString& value)
{
    return name.isEmpty() || value.isEmpty() ? QString()
                                             : QCoreApplication::translate("PeriodText", "%1: %2").arg(name, value);
}

QString withFigure(const QString& sub, const QString& name, const QString& value)
{
    const QString text = figure(name, value);
    return sub.isEmpty() || text.isEmpty() ? sub + text : sub + QLatin1Char('\n') + text;
}

} // namespace PeriodText
