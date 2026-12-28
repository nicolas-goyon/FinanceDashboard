#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H

#include "models/Project.h"

#include <QDate>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>

// ── ProjectTemplates ─────────────────────────────────────────────────────────
//
// The first script of a new project, in the language of the app. After that, the
// script is the user's. The app has no other rule for a template: each one is only
// a text of calc/ProjectScript.h.
//
// The starting values are examples that the user changes. In December 2026, a loan
// over 20 years costs about 3.9 % a year, and the notary takes about 8 % of the
// price of an old property (2 to 3 % for a new one). A bank asks at most 6 months of
// interest, and 3 % of what is left, for an early repayment.
namespace ProjectTemplates {

enum class Kind : std::uint8_t { Generic, Car, House, TwoFlats, HouseAndCar };

// In the order of the page.
inline constexpr std::array<Kind, 5> kKinds = {Kind::Car, Kind::House, Kind::HouseAndCar, Kind::TwoFlats, Kind::Generic};

[[nodiscard]] QString script(Kind kind);
// With fixed dates, from `today`. The id is -1.
[[nodiscard]] Data::Project make(Kind kind, const QDate& today);

[[nodiscard]] QString title(Kind kind);
[[nodiscard]] QString question(Kind kind);
[[nodiscard]] QStringList contents(Kind kind);

} // namespace ProjectTemplates

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTTEMPLATES_H
