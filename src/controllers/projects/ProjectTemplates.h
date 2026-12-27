#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H

#include "models/Project.h"

#include <QDate>
#include <QString>
#include <QStringList>

// ── ProjectTemplates ─────────────────────────────────────────────────────────
//
// The first lines, formulas and loans of a new project, for each style. The names
// are in the language of the app when the project is made. After that, they are
// data of the user.
//
// The starting values are examples that the user changes. In December 2026, a loan
// over 20 years costs about 3.9 % a year, and the notary takes about 8 % of the
// price of an old property (2 to 3 % for a new one). A bank asks at most 6 months of
// interest, and 3 % of what is left, for an early repayment.
namespace ProjectTemplates {

// `today` + some months, for the date of the purchase. The id is -1.
[[nodiscard]] Data::Project make(Data::ProjectStyle style, const QDate& today);

[[nodiscard]] QString title(Data::ProjectStyle style);
[[nodiscard]] QString question(Data::ProjectStyle style);
[[nodiscard]] QStringList contents(Data::ProjectStyle style);

} // namespace ProjectTemplates

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H
