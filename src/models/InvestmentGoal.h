#ifndef FINANCEDASHBOARD_MODELS_INVESTMENTGOAL_H
#define FINANCEDASHBOARD_MODELS_INVESTMENTGOAL_H

#include <QString>

#include <cstdint>

// ── Data::InvestmentGoal ────────────────────────────────────────────────────
//
// A goal of the Forecast page, for all the investment accounts together. A row
// of the `investment_goals` table (db/tables/InvestmentGoalsTable.h). `id` is
// the SQLite row id (-1 for a row that is not saved yet).

namespace Data {

enum class GoalKind : std::uint8_t {
    Payment, // put amountCents in, each calendar year
    Value,   // have amountCents at the end of `year`
    Index,   // do better than the MSCI World: no amount and no year
};

// The text of a kind in the database: "payment", "value", "index".
[[nodiscard]] inline QString goalKindToDb(GoalKind kind)
{
    switch (kind) {
    case GoalKind::Payment: return QStringLiteral("payment");
    case GoalKind::Value: return QStringLiteral("value");
    case GoalKind::Index: return QStringLiteral("index");
    }
    return QStringLiteral("value");
}

[[nodiscard]] inline bool goalKindFromDb(const QString& text, GoalKind& kind)
{
    for (const GoalKind known : {GoalKind::Payment, GoalKind::Value, GoalKind::Index}) {
        if (text == goalKindToDb(known)) {
            kind = known;
            return true;
        }
    }
    return false;
}

struct InvestmentGoal {
    int id = -1;
    GoalKind kind = GoalKind::Value;
    qint64 amountCents = 0; // 0 for Index
    int year = 0;           // 0 for Payment and Index
};

inline constexpr int kFirstGoalYear = 2000;
inline constexpr int kLastGoalYear = 2200;

[[nodiscard]] inline bool isValidGoal(const InvestmentGoal& goal)
{
    if (goal.kind == GoalKind::Index) {
        return goal.amountCents == 0 && goal.year == 0;
    }
    const bool yearIsRight = goal.kind == GoalKind::Payment
        ? goal.year == 0 : goal.year >= kFirstGoalYear && goal.year <= kLastGoalYear;
    return goal.amountCents > 0 && yearIsRight;
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_INVESTMENTGOAL_H
