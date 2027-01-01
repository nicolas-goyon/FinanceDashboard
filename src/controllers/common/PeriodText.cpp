#include "PeriodText.h"

#include "calc/Periods.h"
#include "utils/Formatter.h"

#include <QCoreApplication>
#include <QLocale>
#include <QVariantMap>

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

QString during(int months)
{
    constexpr int kMonthsPerYear = 12;
    switch (months) {
    case Periods::kAll: return {};
    case Periods::kThisYear: return QCoreApplication::translate("PeriodText", "this year");
    case Periods::kThisMonth: return QCoreApplication::translate("PeriodText", "this month");
    default:
        return months > kMonthsPerYear && months % kMonthsPerYear == 0
            ? QCoreApplication::translate("PeriodText", "over %n year(s)", nullptr, months / kMonthsPerYear)
            : QCoreApplication::translate("PeriodText", "over %n month(s)", nullptr, months);
    }
}

QString duringDays(int days)
{
    return QCoreApplication::translate("PeriodText", "over %n day(s)", nullptr, days);
}

QString since(const QDate& day)
{
    return QCoreApplication::translate("PeriodText", "since %1").arg(Fmt::dateOrDash(day));
}

QString sinceWithOpening(const QDate& day, const QString& opening)
{
    return opening.isEmpty() ? since(day)
                             : QCoreApplication::translate("PeriodText", "%1 · %2 already there").arg(since(day), opening);
}

QString withTotal(const QString& period, const QString& total)
{
    return QCoreApplication::translate("PeriodText", "%1 · %2 in all").arg(period, total);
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

QVariantList choices(const QVector<int>& periods)
{
    QVariantList list;
    for (const int period : periods) {
        QString label;
        switch (period) {
        case LookBackPeriod::kWhole: label = QCoreApplication::translate("PeriodText", "Everything"); break;
        case LookBackPeriod::kOwn: label = QCoreApplication::translate("PeriodText", "Custom period"); break;
        case LookBackPeriod::kThisYear: label = QCoreApplication::translate("PeriodText", "This year"); break;
        case LookBackPeriod::kLastYear: label = QCoreApplication::translate("PeriodText", "Last year"); break;
        default: label = QCoreApplication::translate("PeriodText", "%n year(s)", nullptr, period); break;
        }
        list.append(QVariantMap{{"value", period}, {"label", label}});
    }
    return list;
}

QString lookBackBefore(int period, const LookBackPeriod::Range& before)
{
    if (!before.from.isValid()) {
        return {};
    }
    switch (period) {
    case LookBackPeriod::kThisYear:
        return QCoreApplication::translate("PeriodText", "%1, same dates").arg(before.from.year());
    case LookBackPeriod::kLastYear: return QString::number(before.from.year());
    case LookBackPeriod::kOwn:
        return QCoreApplication::translate("PeriodText", "From %1 to %2")
            .arg(Fmt::dateOrDash(before.from), Fmt::dateOrDash(before.to));
    default: return QCoreApplication::translate("PeriodText", "%n year(s) before", nullptr, period);
    }
}

} // namespace PeriodText
