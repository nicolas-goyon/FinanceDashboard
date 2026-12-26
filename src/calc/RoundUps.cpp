#include "calc/RoundUps.h"

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>

namespace RoundUps {

namespace {

constexpr qint64 kUnit = 100; // cents

struct Candidate {
    int days = 0;
    int distance = 0; // rows between the two
    int payment = -1;
    int roundUp = -1;
};

} // namespace

QSet<int> find(const QVector<Row>& rows)
{
    // By date: only the rows of the days around a payment are compared.
    QVector<int> byDate;
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).date.isValid() && rows.at(i).debitCents > 0) {
            byDate.append(i);
        }
    }
    std::stable_sort(byDate.begin(), byDate.end(), [&rows](int a, int b) { return rows.at(a).date < rows.at(b).date; });

    QVector<Candidate> clear;     // the payment is 1 or more
    QVector<Candidate> ambiguous; // both are below 1
    for (qsizetype i = 0; i < byDate.size(); ++i) {
        for (qsizetype j = i + 1; j < byDate.size(); ++j) {
            const int a = byDate.at(i);
            const int b = byDate.at(j);
            const auto days = static_cast<int>(rows.at(a).date.daysTo(rows.at(b).date));
            if (days > kMaxDays) {
                break;
            }
            const qint64 centsA = rows.at(a).debitCents;
            const qint64 centsB = rows.at(b).debitCents;
            // Two whole amounts are not a payment and its round-up.
            if ((centsA + centsB) % kUnit != 0 || centsA % kUnit == 0 || (centsA > kUnit && centsB > kUnit)) {
                continue;
            }
            const int distance = std::abs(a - b);
            if (centsA < kUnit && centsB < kUnit) {
                ambiguous.append(Candidate{days, distance, a, b});
                ambiguous.append(Candidate{days, distance, b, a});
            } else {
                clear.append(centsA < kUnit ? Candidate{days, distance, b, a} : Candidate{days, distance, a, b});
            }
        }
    }
    const auto closest = [](const Candidate& a, const Candidate& b) {
        return std::tie(a.days, a.distance, a.payment, a.roundUp) < std::tie(b.days, b.distance, b.payment, b.roundUp);
    };
    std::sort(clear.begin(), clear.end(), closest);
    std::sort(ambiguous.begin(), ambiguous.end(), closest);

    QSet<int> used;
    QSet<int> found;
    QSet<QString> names;
    for (const Candidate& candidate : std::as_const(clear)) {
        if (!used.contains(candidate.payment) && !used.contains(candidate.roundUp)) {
            used.insert(candidate.payment);
            used.insert(candidate.roundUp);
            found.insert(candidate.roundUp);
            names.insert(rows.at(candidate.roundUp).name);
        }
    }
    for (const Candidate& candidate : std::as_const(ambiguous)) {
        if (!used.contains(candidate.payment) && !used.contains(candidate.roundUp)
            && names.contains(rows.at(candidate.roundUp).name) && !names.contains(rows.at(candidate.payment).name)) {
            used.insert(candidate.payment);
            used.insert(candidate.roundUp);
            found.insert(candidate.roundUp);
        }
    }
    return found;
}

} // namespace RoundUps
