#ifndef FINANCEDASHBOARD_DB_PROJECTUPGRADE_H
#define FINANCEDASHBOARD_DB_PROJECTUPGRADE_H

#include <QDate>
#include <QString>
#include <QVector>

// ── ProjectUpgrade ───────────────────────────────────────────────────────────
//
// Schema step 24: a project of the steps 22 and 23 (lines and loans in tables, at
// most two purchases) becomes a script. No database.
//
// The figures stay the same, and no line is lost. The formulas that the app wrote
// for a new project become the words of the script: a loan with an automatic amount,
// and the sale of the first purchase. The cost of buying was a list of lines. The
// sheet now calculates the known ones (ProjectSheet::comparison()).
namespace ProjectUpgrade {

struct OldLine {
    QString section; // assumption, cost, funding, result, buy, rent
    int step = 1;
    QString name;
    QString formula;
    QString unit; // money, percent, months, number
    bool holding = false; // the months before the resale
};
struct OldLoan {
    int step = 1;
    QString name;
    QString unknown; // payment, duration, rate, amount
    QString amount;
    QString rate;
    QString insurance;
    QString months;
    QString payment;
    QString fees;
    QString maxPayment;
    QDate latestEnd;
};
struct OldProject {
    QString name;
    QDate date;
    QVector<OldLine> lines;
    QVector<OldLoan> loans;
};

[[nodiscard]] QString scriptOf(const OldProject& old);

} // namespace ProjectUpgrade

#endif // FINANCEDASHBOARD_DB_PROJECTUPGRADE_H
