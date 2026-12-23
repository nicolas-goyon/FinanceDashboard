#ifndef FINANCEDASHBOARD_CONTROLLERS_COMMON_KPIHELP_H
#define FINANCEDASHBOARD_CONTROLLERS_COMMON_KPIHELP_H

#include <QString>
#include <QVariantMap>

// The explanation of a figure, for the "i" of its card (InfoTip.qml): what the
// figure means, and how it is computed. Keep the texts next to the code that
// computes the figure, and change them with it.
namespace KpiHelp {

[[nodiscard]] inline QVariantMap explained(QVariantMap kpi, const QString& info, const QString& method = {})
{
    kpi.insert(QStringLiteral("info"), info);
    kpi.insert(QStringLiteral("method"), method);
    return kpi;
}

} // namespace KpiHelp

#endif // FINANCEDASHBOARD_CONTROLLERS_COMMON_KPIHELP_H
