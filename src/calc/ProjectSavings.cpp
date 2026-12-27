#include "ProjectSavings.h"

#include <algorithm>
#include <cmath>

namespace ProjectSavings {

QVector<Point> project(const Plan& plan, int months)
{
    constexpr double kPercent = 100.0;
    constexpr double kMonthsPerYear = 12.0;
    const double growth = std::pow(1.0 + (plan.percent / kPercent), 1.0 / kMonthsPerYear);
    double inside = std::max(0.0, plan.start);
    double outside = 0;
    QVector<Point> points{{inside, 0.0}};
    points.reserve(months + 1);
    for (int month = 1; month <= months; ++month) {
        inside *= growth;
        const double fits = plan.ceiling ? std::clamp(*plan.ceiling - inside, 0.0, plan.monthly) : plan.monthly;
        inside += fits;
        outside += plan.monthly - fits;
        points.append({inside + outside, outside});
    }
    return points;
}

} // namespace ProjectSavings
