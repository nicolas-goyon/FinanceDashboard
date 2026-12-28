#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTRESOURCES_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTRESOURCES_H

#include "models/Project.h"

#include <QString>
#include <QUrl>
#include <QVariantList>

// ── ProjectResources ─────────────────────────────────────────────────────────
//
// The links of the Resources tab of a project: pages of other sites that explain
// the costs of a purchase in France. The app writes no advice and copies no figure:
// a rate changes, and the source keeps it up to date.
//
// To add a link: a public body first (the State, the Banque de France, the ANIL).
// Say it in the text when the source is private. Open the page before you add it,
// prefer an address with no year or month in it. After a check of all the links,
// change kCheckedYear and kCheckedMonth.
namespace ProjectResources {

// [{ id, title, topics: [{ title, links: [{ title, source, host, text, url }] }] }]
[[nodiscard]] QVariantList subjects();
// The id of the subject to show first, from the words of the names of a project.
[[nodiscard]] QString subjectOf(const Data::Project& project);
// "December 2026": the month of the last check of the links.
[[nodiscard]] QString checkedOn();
// True for an address of the list.
[[nodiscard]] bool contains(const QUrl& url);

} // namespace ProjectResources

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTRESOURCES_H
