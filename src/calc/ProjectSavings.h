#ifndef FINANCEDASHBOARD_CALC_PROJECTSAVINGS_H
#define FINANCEDASHBOARD_CALC_PROJECTSAVINGS_H

#include <QVector>

#include <optional>

// ── ProjectSavings ───────────────────────────────────────────────────────────
//
// What one account gives to a project after some months: its money of today (less
// what stays on it), a payment at the end of each month, and a constant return.
// The return of a year is spread over its months, with the interest kept in. No
// tax and no fees.
//
// A savings account can have a ceiling. A payment that does not fit under it still
// counts, without interest: the user keeps it elsewhere. The interest can go
// above the ceiling.
namespace ProjectSavings {

struct Plan {
    double start = 0;
    double percent = 0; // a year
    double monthly = 0;
    // The room for the money of the project: the ceiling less what stays on the
    // account.
    std::optional<double> ceiling;
};

struct Point {
    double value = 0;
    double outside = 0; // the part of `value` that is above the ceiling, without interest
};

// Today, then the end of each of `months` months.
[[nodiscard]] QVector<Point> project(const Plan& plan, int months);

} // namespace ProjectSavings

#endif // FINANCEDASHBOARD_CALC_PROJECTSAVINGS_H
