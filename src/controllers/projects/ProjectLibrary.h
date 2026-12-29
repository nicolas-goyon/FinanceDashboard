#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTLIBRARY_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTLIBRARY_H

#include "ProjectCase.h"

#include <QString>
#include <QVariantList>

// ── ProjectLibrary ───────────────────────────────────────────────────────────
//
// What a script can use, for the panel of the script editor. Both functions give
//   [{ id, title, entries: [{ label, type, text, insert, alone, line, value }] }]
// `insert` goes in the script. Its part between { and } is what the user changes first.
// `alone`: on its own line. `line`: where it is in the script, or 0.
//
// As in ProjectScript::guide(), each entry is there in English and in French.
namespace ProjectLibrary {

// The words of the language, the functions and the figures.
[[nodiscard]] QVariantList words();

// The names of this script, with their results, and the accounts of the user.
[[nodiscard]] QVariantList names(const ProjectCase& project, const ProjectContext& context);

} // namespace ProjectLibrary

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTLIBRARY_H
