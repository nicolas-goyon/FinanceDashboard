#ifndef FINANCEDASHBOARD_MODELS_SAVINGSRATE_H
#define FINANCEDASHBOARD_MODELS_SAVINGSRATE_H

#include <QDate>

#include <cmath>

// ── Data::SavingsRate ────────────────────────────────────────────────────────
//
// The rate that a savings account pays from a day on, until the next rate of
// the account. A row of the `savings_rates` table
// (db/tables/SavingsRatesTable.h). `id` is the SQLite row id (-1 for a row that
// is not saved yet).
namespace Data {

inline constexpr double kMaxSavingsPercent = 25.0;

struct SavingsRate {
    int id = -1;
    int accountId = -1;
    QDate since;
    double percent = 0.0; // a year
};

[[nodiscard]] inline bool isValidSavingsRate(const SavingsRate& rate)
{
    return rate.accountId >= 0 && rate.since.isValid() && std::isfinite(rate.percent) && rate.percent >= 0.0
           && rate.percent <= kMaxSavingsPercent;
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_SAVINGSRATE_H
