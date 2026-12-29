#ifndef FINANCEDASHBOARD_CALC_PROJECTSCRIPT_H
#define FINANCEDASHBOARD_CALC_PROJECTSCRIPT_H

#include "models/Project.h"

#include <QDate>
#include <QString>

#include <cstdint>

// ── ProjectScript ────────────────────────────────────────────────────────────
//
// The text that defines a project. parse() reads it, and the other functions
// change one line of it for the fields of the pages. The rest of the text, with
// its comments, stays as the user wrote it. No database.
//
//   project "House and car"
//   assumptions
//     rate = 3,9 %
//   purchase "Car" in 6 months
//     price = 14 000
//   purchase "House" in September 2029
//     price = 235 000
//     notary = 8 % * [price]
//   funding
//     gift = 10 000
//   loan "Home loan"
//     rate = [rate]
//     duration = 25 years
//   sale "House" after 60 months
//     price = 250 000
//   compare "Rent"
//     rent = 950
//   outlook
//     duration = 10 years
//     savings a month = 1 000
//   situation "Stay a tenant"
//     purchases = none
//
// guide() has all of the keywords. Each one has an English and a French name, and
// both always work. The indentation has no meaning. ProjectSheet evaluates the
// formulas.
namespace ProjectScript {

enum class LoanKey : std::uint8_t { Amount, Own, Rate, Insurance, Months, Payment, Fees, MaxPayment, LatestEnd };

// The explanation of the script, in the language of the app.
[[nodiscard]] QString guide();

// Fills the fields of the project that come from its script.
void parse(Data::Project& project);
[[nodiscard]] Data::Project make(const QString& script);

// The project as it is in one of its situations, to calculate it. Its script does not
// change: do not save it.
[[nodiscard]] Data::Project inSituation(const Data::Project& project, const Data::ProjectSituation& situation);

// The script of the events, lines and loans of a project, in the language of the app.
[[nodiscard]] QString write(const Data::Project& project);

// "in 9 months" is a fixed month after this: the project does not move with time.
void fixDates(Data::Project& project, const QDate& today);

// ── The changes ──────────────────────────────────────────────────────────────
// Each one changes the script, then reads it again. False, and no change, for a
// line that is not there or a name that is refused.
bool setProjectName(Data::Project& project, const QString& name);
bool setFormula(Data::Project& project, int lineId, const QString& formula);
bool setUnit(Data::Project& project, int lineId, Data::ProjectUnit unit);
// Also in the formulas that use the line.
bool setLineName(Data::Project& project, int lineId, const QString& name);
bool removeLine(Data::Project& project, int lineId);
// The id of the new line, or -1. `step`: 0, or the event of the section.
int addLine(Data::Project& project, Data::ProjectSection section, int step, const QString& name);
// Under the header of a ProjectPeriod or of a ProjectGraph.
int addLineTo(Data::Project& project, int partId, const QString& name);

bool setLoanName(Data::Project& project, int loanId, const QString& name);
// An empty text removes the field.
bool setLoanField(Data::Project& project, int loanId, LoanKey key, const QString& text);
int addLoan(Data::Project& project, int step, const QString& name);
bool removeLoan(Data::Project& project, int loanId);

bool setEventName(Data::Project& project, int eventId, const QString& name);
bool setEventDate(Data::Project& project, int eventId, const QDate& month);
bool setEventDelay(Data::Project& project, int eventId, const QString& delay);
int addPurchase(Data::Project& project, const QString& name, const QDate& month);
int addSale(Data::Project& project, int purchaseStep);
// With its lines and its loans. The sale of a purchase goes with it.
bool removeEvent(Data::Project& project, int eventId);

// "24 months", in the language of the app.
[[nodiscard]] QString monthsText(int months);
// A name without the characters that have a meaning in the script.
[[nodiscard]] QString cleanName(const QString& name);
// "09/2029" and "September 2029". Not valid for another text.
[[nodiscard]] QDate monthOf(const QString& text);
// Where the comment of a line starts, or its size. "[#Total costs]" has none.
[[nodiscard]] qsizetype commentStart(const QString& line);
// What a line of the script starts with, for the colours of the editor: the
// length of its keyword, or 0.
[[nodiscard]] qsizetype keywordLength(const QString& line);

} // namespace ProjectScript

#endif // FINANCEDASHBOARD_CALC_PROJECTSCRIPT_H
