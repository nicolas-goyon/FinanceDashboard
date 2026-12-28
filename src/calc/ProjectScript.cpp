#include "ProjectScript.h"

#include "calc/ProjectSheet.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <utility>

using Data::LoanUnknown;
using Data::Project;
using Data::ProjectEvent;
using Data::ProjectLine;
using Data::ProjectLoan;
using Data::ProjectSection;
using Data::ProjectUnit;

namespace ProjectScript {

qsizetype commentStart(const QString& line)
{
    bool inReference = false;
    bool inQuotes = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar letter = line.at(i);
        if (letter == QLatin1Char('"')) {
            inQuotes = !inQuotes;
        } else if (letter == QLatin1Char('[')) {
            inReference = true;
        } else if (letter == QLatin1Char(']')) {
            inReference = false;
        } else if (letter == QLatin1Char('#') && !inReference && !inQuotes) {
            return i;
        }
    }
    return line.size();
}

namespace {

QString text(const char* source)
{
    return QCoreApplication::translate("ProjectScript", source);
}

bool isFrench() { return QLocale().language() == QLocale::French; }

enum class Word : std::uint8_t {
    ProjectName, Purchase, Sale, Loan, Situation, Compare, // with a name between quotes
    Assumptions, Results, Funding, Monthly, Yearly, ExtraSavings, Outlook,
};

template<typename Key>
struct Name {
    Key key;
    const char* english;
    const char* french;
};

// Saved scripts have these names: do not change one.
constexpr std::array<Name<Word>, 13> kWords = {{
    {Word::ProjectName, "project", "projet"},
    {Word::Purchase, "purchase", "achat"},
    {Word::Sale, "sale", "vente"},
    {Word::Loan, "loan", "prêt"},
    {Word::Compare, "compare", "comparer"},
    {Word::Assumptions, "assumptions", "hypothèses"},
    {Word::Results, "results", "résultats"},
    {Word::Funding, "funding", "aides"},
    {Word::Monthly, "every month", "chaque mois"},
    {Word::Yearly, "every year", "chaque année"},
    {Word::ExtraSavings, "extra savings", "épargne en plus"},
    {Word::Outlook, "outlook", "bilan"},
    {Word::Situation, "situation", "situation"},
}};
enum class OutlookKey : std::uint8_t { Months, Saving, Rate, Growth };
constexpr std::array<Name<OutlookKey>, 4> kOutlookKeys = {{
    {OutlookKey::Months, "duration", "durée"},
    {OutlookKey::Saving, "savings a month", "épargne par mois"},
    {OutlookKey::Rate, "return", "rendement"},
    {OutlookKey::Growth, "change of the prices", "évolution des prix"},
}};
// Of a situation: "purchases = Flat 1; Flat 2".
enum class ChoiceWord : std::uint8_t { Purchases, All, None };
constexpr std::array<Name<ChoiceWord>, 3> kChoiceWords = {{
    {ChoiceWord::Purchases, "purchases", "achats"},
    {ChoiceWord::All, "all", "tous"},
    {ChoiceWord::None, "none", "aucun"},
}};
constexpr std::array<Name<LoanKey>, 9> kLoanKeys = {{
    {LoanKey::Amount, "amount", "montant"},
    {LoanKey::Own, "own money", "apport"},
    {LoanKey::Rate, "rate", "taux"},
    {LoanKey::Insurance, "insurance", "assurance"},
    {LoanKey::Months, "duration", "durée"},
    {LoanKey::Payment, "payment", "mensualité"},
    {LoanKey::Fees, "fees", "frais"},
    {LoanKey::MaxPayment, "maximum payment", "mensualité max"},
    {LoanKey::LatestEnd, "latest end", "fin au plus tard"},
}};
constexpr std::array<Name<ProjectUnit>, 4> kUnits = {{
    {ProjectUnit::Money, "€", "€"},
    {ProjectUnit::Percent, "%", "%"},
    {ProjectUnit::Months, "months", "mois"},
    {ProjectUnit::Number, "number", "nombre"},
}};

template<typename Names, typename Key>
QString nameOf(const Names& names, Key key)
{
    const auto found = std::find_if(names.cbegin(), names.cend(), [key](const auto& name) { return name.key == key; });
    return QString::fromUtf8(isFrench() ? found->french : found->english);
}

template<typename Names>
auto keyOf(const Names& names, const QString& text) -> std::optional<decltype(names.front().key)>
{
    const QString wanted = ProjectSheet::normalized(text.simplified());
    for (const auto& name : names) {
        if (wanted == ProjectSheet::normalized(QString::fromUtf8(name.english)) || wanted == ProjectSheet::normalized(QString::fromUtf8(name.french))) {
            return name.key;
        }
    }
    return std::nullopt;
}

bool isNamed(Word word) { return word <= Word::Compare; }

struct Header {
    Word word = Word::ProjectName;
    QString name;
    QString rest;
};

std::optional<Header> headerOf(const QString& code)
{
    static const QRegularExpression quoted(QStringLiteral("^([^\"=\\[]+)\"([^\"]*)\"\\s*(.*)$"));
    if (const auto match = quoted.match(code); match.hasMatch()) {
        if (const auto word = keyOf(kWords, match.captured(1)); word && isNamed(*word)) {
            return Header{*word, match.captured(2).simplified(), match.captured(3).trimmed()};
        }
        return std::nullopt;
    }
    if (const auto word = keyOf(kWords, code); word && !isNamed(*word)) {
        return Header{*word, {}, {}};
    }
    return std::nullopt;
}

struct Entry { // name (unit) = formula
    QString name;
    std::optional<ProjectUnit> unit;
    QString formula;
};

std::optional<Entry> entryOf(const QString& code)
{
    const qsizetype equal = code.indexOf(QLatin1Char('='));
    if (equal < 0) {
        return std::nullopt;
    }
    static const QRegularExpression suffix(QStringLiteral("\\(([^()]*)\\)$"));
    Entry entry;
    entry.name = code.first(equal).simplified();
    entry.formula = code.sliced(equal + 1).trimmed();
    if (const auto match = suffix.match(entry.name); match.hasMatch()) {
        entry.unit = keyOf(kUnits, match.captured(1));
        if (entry.unit) {
            entry.name = entry.name.first(match.capturedStart()).trimmed();
        }
    }
    return entry;
}

ProjectUnit guessedUnit(const QString& formula)
{
    static const QRegularExpression percent(QStringLiteral("^[\\d\\s.,\\-\\x{2212}]+%$"));
    static const QRegularExpression months(QStringLiteral("^[\\d\\s.,]+(?:mois|months?|ans?|years?)$"), QRegularExpression::CaseInsensitiveOption);
    if (percent.match(formula).hasMatch()) {
        return ProjectUnit::Percent;
    }
    return months.match(formula).hasMatch() ? ProjectUnit::Months : ProjectUnit::Money;
}

QString* fieldOf(ProjectLoan& loan, LoanKey key)
{
    switch (key) {
    case LoanKey::Amount: return &loan.amount;
    case LoanKey::Own: return &loan.own;
    case LoanKey::Rate: return &loan.rate;
    case LoanKey::Insurance: return &loan.insurance;
    case LoanKey::Months: return &loan.months;
    case LoanKey::Payment: return &loan.payment;
    case LoanKey::Fees: return &loan.fees;
    case LoanKey::MaxPayment: return &loan.maxPayment;
    case LoanKey::LatestEnd: break;
    }
    return nullptr;
}

QString& fieldOf(Data::ProjectOutlook& outlook, OutlookKey key)
{
    switch (key) {
    case OutlookKey::Months: return outlook.months;
    case OutlookKey::Saving: return outlook.saving;
    case OutlookKey::Rate: return outlook.rate;
    case OutlookKey::Growth: break;
    }
    return outlook.growth;
}

QString monthText(const QDate& month)
{
    const QLocale locale(isFrench() ? QLocale::French : QLocale::English);
    return locale.toString(month, QStringLiteral("MMMM yyyy"));
}
QString whenText(const QDate& month)
{
    return (isFrench() ? QStringLiteral("en ") : QStringLiteral("in ")) + monthText(month);
}

class Reader
{
public:
    explicit Reader(Project& project)
        : m_project(project)
    {}

    void read()
    {
        m_project.name.clear();
        m_project.alternative.clear();
        m_project.outlook = {};
        m_project.situations.clear();
        m_project.events.clear();
        m_project.lines.clear();
        m_project.loans.clear();
        m_project.problems.clear();
        const QStringList rows = m_project.script.split(QLatin1Char('\n'));
        for (qsizetype i = 0; i < rows.size(); ++i) {
            m_line = static_cast<int>(i) + 1;
            const QString code = rows.at(i).first(commentStart(rows.at(i))).trimmed();
            if (code.isEmpty()) {
                continue;
            }
            if (const auto header = headerOf(code)) {
                readHeader(*header);
            } else if (const auto entry = entryOf(code)) {
                readEntry(*entry);
            } else {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "This line is not understood. A cost is \"name = amount\".")));
            }
        }
        for (ProjectLoan& loan : m_project.loans) {
            if (!loan.payment.isEmpty()) {
                loan.unknown = loan.months.isEmpty() ? LoanUnknown::Duration : (loan.rate.isEmpty() ? LoanUnknown::Rate : LoanUnknown::Amount);
            }
        }
        checkEvents();
        checkSituations();
    }

private:
    enum class Place : std::uint8_t { Lines, Loan, Outlook, Situation };

    void fail(const QString& message) { m_project.problems.append({m_line, message}); }

    // A section of a purchase.
    void open(ProjectSection section)
    {
        const bool purchase = m_step > 0 && !m_project.events.at(m_step - 1).sale;
        if (!purchase) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "This part goes under a purchase.")));
        }
        m_section = section;
        m_open = purchase;
        m_place = Place::Lines;
    }
    void openAlone(ProjectSection section)
    {
        m_section = section;
        m_step = 0;
        m_open = true;
        m_place = Place::Lines;
    }

    void readHeader(const Header& header)
    {
        if (isNamed(header.word) && (header.name.isEmpty() || header.name != cleanName(header.name))) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "Write another name between the quotes, without [ ] ; = or #.")));
        }
        if (!header.rest.isEmpty() && header.word != Word::Purchase && header.word != Word::Sale) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "Nothing goes after this name.")));
        }
        switch (header.word) {
        case Word::ProjectName: m_project.name = header.name; return;
        case Word::Assumptions: openAlone(ProjectSection::Assumption); return;
        case Word::Results: openAlone(ProjectSection::Result); return;
        case Word::Compare:
            if (!m_project.alternative.isEmpty()) {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There is already a comparison.")));
            }
            m_project.alternative = header.name;
            openAlone(ProjectSection::Alternative);
            return;
        case Word::ExtraSavings: openAlone(ProjectSection::ExtraSavings); return;
        case Word::Outlook:
            openAlone(ProjectSection::Assumption);
            m_place = Place::Outlook;
            if (m_project.outlook.exists()) {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There is already an outlook.")));
            }
            m_project.outlook.id = m_line;
            return;
        case Word::Situation: {
            openAlone(ProjectSection::Assumption);
            m_place = Place::Situation;
            Data::ProjectSituation situation;
            situation.id = m_line;
            situation.name = header.name;
            m_project.situations.append(situation);
            return;
        }
        case Word::Funding: open(ProjectSection::Funding); return;
        case Word::Monthly: open(ProjectSection::Monthly); return;
        case Word::Yearly: open(ProjectSection::Yearly); return;
        case Word::Purchase:
        case Word::Sale: readEvent(header); return;
        case Word::Loan: break;
        }
        open(ProjectSection::Cost);
        if (!m_open) {
            return;
        }
        const QString name = ProjectSheet::normalized(header.name);
        if (std::any_of(m_project.loans.cbegin(), m_project.loans.cend(),
                        [&name](const ProjectLoan& loan) { return ProjectSheet::normalized(loan.name) == name; })) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There is already a loan \"%1\".")).arg(header.name));
        }
        ProjectLoan loan;
        loan.id = m_line;
        loan.step = m_step;
        loan.name = header.name;
        m_project.loans.append(loan);
        m_place = Place::Loan;
    }

    void readEvent(const Header& header)
    {
        static const QRegularExpression after(QStringLiteral("^(?:apr[èe]s|after)\\s+(?:\"([^\"]*)\"\\s*)?(.*)$"), QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression in(QStringLiteral("^(?:dans|en|in)\\s+(.+)$"), QRegularExpression::CaseInsensitiveOption);
        ProjectEvent event;
        event.id = m_line;
        event.sale = header.word == Word::Sale;
        event.name = header.name;
        bool dated = false;
        if (const auto match = after.match(header.rest); match.hasMatch()) {
            event.after = match.captured(1).simplified();
            event.delay = match.captured(2).trimmed();
            // A sale with no other name is after its purchase.
            if (event.after.isEmpty() && event.sale) {
                event.after = event.name;
            }
            dated = !event.after.isEmpty();
        } else if (const auto in_ = in.match(header.rest); in_.hasMatch()) {
            event.date = monthOf(in_.captured(1));
            if (!event.date.isValid()) {
                event.delay = in_.captured(1);
            }
            dated = true;
        } else {
            dated = header.rest.isEmpty() && !event.sale; // today
        }
        if (!dated) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "Write when: \"in 9 months\", \"in September 2029\" or \"after 24 months\".")));
        }
        m_project.events.append(event);
        m_step = static_cast<int>(m_project.events.size());
        m_section = event.sale ? ProjectSection::Sale : ProjectSection::Cost;
        m_open = true;
        m_place = Place::Lines;
    }

    void readEntry(const Entry& entry)
    {
        if (!m_open) {
            return; // the header has the error
        }
        if (entry.name.isEmpty() || entry.formula.isEmpty()) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "The name or the amount is missing.")));
            return;
        }
        switch (m_place) {
        case Place::Loan: readLoanField(entry); return;
        case Place::Outlook: readOutlookField(entry); return;
        case Place::Situation: readSituation(entry); return;
        case Place::Lines: break;
        }
        const QString name = ProjectSheet::normalized(entry.name);
        if (entry.name != cleanName(entry.name)) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "A name cannot have [ ] ; or quotes.")));
            return;
        }
        if (std::any_of(m_project.lines.cbegin(), m_project.lines.cend(), [this, &name](const ProjectLine& line) {
                return line.step == m_step && ProjectSheet::normalized(line.name) == name;
            })) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is already in this part.")).arg(entry.name));
            return;
        }
        m_project.lines.append({m_line, m_section, m_step, entry.name, entry.formula, entry.unit.value_or(guessedUnit(entry.formula))});
    }

    void readLoanField(const Entry& entry)
    {
        const auto key = keyOf(kLoanKeys, entry.name);
        if (!key) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is not a field of a loan.")).arg(entry.name));
            return;
        }
        ProjectLoan& loan = m_project.loans.last();
        if (*key == LoanKey::LatestEnd) {
            loan.latestEnd = monthOf(entry.formula);
            if (!loan.latestEnd.isValid()) {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "Write a month, such as 06/2050.")));
            }
            return;
        }
        QString* field = fieldOf(loan, *key);
        if (!field->isEmpty()) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is already in this part.")).arg(entry.name));
            return;
        }
        *field = entry.formula;
    }

    void readOutlookField(const Entry& entry)
    {
        const auto key = keyOf(kOutlookKeys, entry.name);
        if (!key) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is not a field of the outlook.")).arg(entry.name));
            return;
        }
        QString& field = fieldOf(m_project.outlook, *key);
        if (!field.isEmpty()) {
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is already in this part.")).arg(entry.name));
            return;
        }
        field = entry.formula;
    }

    void readSituation(const Entry& entry)
    {
        Data::ProjectSituation& situation = m_project.situations.last();
        if (keyOf(kChoiceWords, entry.name) != ChoiceWord::Purchases) {
            situation.changes.append({m_line, entry.name, entry.formula});
            return;
        }
        situation.purchasesId = m_line;
        const auto word = keyOf(kChoiceWords, entry.formula);
        situation.all = word == ChoiceWord::All;
        if (!word) {
            for (const QString& name : entry.formula.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
                situation.purchases.append(QString(name).remove(QLatin1Char('"')).simplified());
            }
        }
    }

    // After the last line: a situation can come before what it names.
    void checkSituations()
    {
        if (m_project.outlook.exists() && m_project.outlook.saving.isEmpty()) {
            m_line = m_project.outlook.id;
            fail(text(QT_TRANSLATE_NOOP("ProjectScript", "Write what you put aside each month: \"%1 = 500\"."))
                     .arg(nameOf(kOutlookKeys, OutlookKey::Saving)));
        }
        QStringList names;
        for (const Data::ProjectSituation& situation : std::as_const(m_project.situations)) {
            m_line = situation.id;
            const QString own = ProjectSheet::normalized(situation.name);
            if (names.contains(own)) {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There are two situations \"%1\".")).arg(situation.name));
            }
            names.append(own);
            if (!m_project.outlook.exists()) {
                fail(text(QT_TRANSLATE_NOOP("ProjectScript", "The situations need a part \"%1\".")).arg(nameOf(kWords, Word::Outlook)));
            }
            for (const QString& name : situation.purchases) {
                const QString wanted = ProjectSheet::normalized(name);
                if (std::none_of(m_project.events.cbegin(), m_project.events.cend(), [&wanted](const ProjectEvent& event) {
                        return !event.sale && ProjectSheet::normalized(event.name) == wanted;
                    })) {
                    m_line = situation.purchasesId;
                    fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There is no purchase \"%1\".")).arg(name));
                }
            }
            for (const Data::ProjectSituation::Change& change : situation.changes) {
                const QString wanted = ProjectSheet::normalized(change.name);
                if (std::none_of(m_project.lines.cbegin(), m_project.lines.cend(), [&wanted](const ProjectLine& line) {
                        return line.section == ProjectSection::Assumption && ProjectSheet::normalized(line.name) == wanted;
                    })) {
                    m_line = change.id;
                    fail(text(QT_TRANSLATE_NOOP("ProjectScript", "\"%1\" is not in the assumptions.")).arg(change.name));
                }
            }
        }
    }

    void checkEvents()
    {
        const auto count = [this](const QString& name, bool sale) {
            const QString wanted = ProjectSheet::normalized(name);
            return std::count_if(m_project.events.cbegin(), m_project.events.cend(), [&wanted, sale](const ProjectEvent& event) {
                return event.sale == sale && ProjectSheet::normalized(event.name) == wanted;
            });
        };
        for (const ProjectEvent& event : std::as_const(m_project.events)) {
            m_line = event.id;
            if (count(event.name, event.sale) > 1) {
                fail((event.sale ? text(QT_TRANSLATE_NOOP("ProjectScript", "There are two sales of \"%1\"."))
                                 : text(QT_TRANSLATE_NOOP("ProjectScript", "There are two purchases \"%1\"."))).arg(event.name));
            }
            for (const QString& name : {event.sale ? event.name : QString(), event.after}) {
                if (!name.isEmpty() && count(name, false) == 0) {
                    fail(text(QT_TRANSLATE_NOOP("ProjectScript", "There is no purchase \"%1\".")).arg(name));
                    break;
                }
            }
        }
    }

    Project& m_project;
    int m_line = 0;
    int m_step = 0;
    ProjectSection m_section = ProjectSection::Assumption;
    bool m_open = true;
    Place m_place = Place::Lines;
};

// ── The changes ──────────────────────────────────────────────────────────────

const QString kIndent = QStringLiteral("  ");

QStringList rowsOf(const Project& project) { return project.script.split(QLatin1Char('\n')); }

void setRows(Project& project, const QStringList& rows)
{
    project.script = rows.join(QLatin1Char('\n'));
    parse(project);
}

// The code of a line changes, not its indentation or its comment.
void setCode(QString& row, const QString& code)
{
    const qsizetype comment = commentStart(row);
    qsizetype start = 0;
    while (start < comment && row.at(start).isSpace()) {
        ++start;
    }
    const QString tail = comment < row.size() ? QLatin1Char(' ') + row.sliced(comment) : QString();
    row = row.first(start) + code + tail;
}

QString codeOf(const QString& row) { return row.first(commentStart(row)).trimmed(); }

// A formula typed in a field: one line, and no comment.
QString cleanFormula(const QString& formula)
{
    const QString line = formula.simplified();
    return line.first(commentStart(line)).trimmed();
}

QString header(Word word, const QString& name = {}, const QString& rest = {})
{
    return nameOf(kWords, word) + (name.isEmpty() ? QString() : QStringLiteral(" \"%1\"").arg(name))
        + (rest.isEmpty() ? QString() : QLatin1Char(' ') + rest);
}
QString entry(const QString& name, const QString& formula) { return kIndent + name + QStringLiteral(" = ") + formula; }

// "24" for a duration is "24 months", and the unit is written when nothing shows it.
QString lineText(const ProjectLine& line)
{
    QString formula = line.formula.simplified();
    if (formula.isEmpty()) {
        formula = QStringLiteral("0");
    }
    if (line.unit == ProjectUnit::Months && guessedUnit(formula) == ProjectUnit::Money && ProjectSheet::isPlainNumber(formula)) {
        formula += QLatin1Char(' ') + nameOf(kUnits, ProjectUnit::Months);
    }
    const QString suffix = guessedUnit(formula) == line.unit ? QString() : QStringLiteral(" (%1)").arg(nameOf(kUnits, line.unit));
    return entry(line.name + suffix, formula);
}

QString eventText(const ProjectEvent& event)
{
    QString when;
    if (event.date.isValid()) {
        when = whenText(event.date);
    } else if (!event.after.isEmpty()) {
        const bool own = event.sale && ProjectSheet::normalized(event.after) == ProjectSheet::normalized(event.name);
        when = (isFrench() ? QStringLiteral("après ") : QStringLiteral("after "))
            + (own ? QString() : QStringLiteral("\"%1\" ").arg(event.after)) + event.delay;
    } else if (!event.delay.isEmpty()) {
        when = (isFrench() ? QStringLiteral("dans ") : QStringLiteral("in ")) + event.delay;
    }
    return header(event.sale ? Word::Sale : Word::Purchase, event.name, when);
}

const ProjectLine* lineOf(const Project& project, int id)
{
    const auto found = std::find_if(project.lines.cbegin(), project.lines.cend(), [id](const ProjectLine& line) { return line.id == id; });
    return found == project.lines.cend() ? nullptr : &*found;
}
const ProjectLoan* loanOf(const Project& project, int id)
{
    const auto found = std::find_if(project.loans.cbegin(), project.loans.cend(), [id](const ProjectLoan& loan) { return loan.id == id; });
    return found == project.loans.cend() ? nullptr : &*found;
}
const ProjectEvent* eventOf(const Project& project, int id)
{
    const auto found = std::find_if(project.events.cbegin(), project.events.cend(), [id](const ProjectEvent& event) { return event.id == id; });
    return found == project.events.cend() ? nullptr : &*found;
}

// The names of the purchases of a situation change: a new name, or an empty one to
// take the purchase away.
void changePurchase(const Project& project, QStringList& rows, const QString& old, const QString& name)
{
    const QString wanted = ProjectSheet::normalized(old);
    for (const Data::ProjectSituation& situation : project.situations) {
        QStringList names;
        for (const QString& other : situation.purchases) {
            const QString kept = ProjectSheet::normalized(other) == wanted ? name : other;
            if (!kept.isEmpty()) {
                names.append(kept);
            }
        }
        if (names != situation.purchases) {
            QString& row = rows[situation.purchasesId - 1];
            const QString code = codeOf(row);
            setCode(row, code.first(code.indexOf(QLatin1Char('=')) + 1) + QLatin1Char(' ')
                             + (names.isEmpty() ? nameOf(kChoiceWords, ChoiceWord::None) : names.join(QStringLiteral("; "))));
        }
    }
}

// The index after the last line with code of the part that starts at `first`: up
// to the first line where `ends` is true.
qsizetype endOf(const QStringList& rows, qsizetype first, const std::function<bool(const Header&)>& ends)
{
    qsizetype end = first + 1;
    for (qsizetype i = first + 1; i < rows.size(); ++i) {
        const QString code = codeOf(rows.at(i));
        if (const auto found = headerOf(code); found && ends(*found)) {
            break;
        }
        if (!code.isEmpty()) {
            end = i + 1;
        }
    }
    return end;
}
bool any(const Header& /*header*/) { return true; }
bool isTop(const Header& header)
{
    return header.word != Word::Loan && header.word != Word::Funding && header.word != Word::Monthly && header.word != Word::Yearly;
}

qsizetype lastCode(const QStringList& rows)
{
    qsizetype end = rows.size();
    while (end > 0 && rows.at(end - 1).trimmed().isEmpty()) {
        --end;
    }
    return end;
}

// Adds a part at the end, after an empty line. The index of its first line.
qsizetype appendPart(QStringList& rows, const QStringList& part)
{
    rows = rows.first(lastCode(rows));
    if (!rows.isEmpty()) {
        rows.append(QString());
    }
    const qsizetype at = rows.size();
    rows += part;
    rows.append(QString());
    return at;
}

// Changes the formulas: change(step of the formula, the formula).
void eachFormula(const Project& project, QStringList& rows, const std::function<QString(int, const QString&)>& change)
{
    int step = 0;
    for (qsizetype i = 0; i < rows.size(); ++i) {
        const QString code = codeOf(rows.at(i));
        if (const auto found = headerOf(code)) {
            const auto id = static_cast<int>(i) + 1;
            const auto event = std::find_if(project.events.cbegin(), project.events.cend(), [id](const ProjectEvent& entry) { return entry.id == id; });
            if (event != project.events.cend()) {
                step = static_cast<int>(event - project.events.cbegin()) + 1;
            } else if (isTop(*found)) {
                step = 0;
            }
            if (!found->rest.isEmpty()) { // a delay can be a formula
                setCode(rows[i], change(step, code));
            }
            continue;
        }
        const qsizetype equal = code.indexOf(QLatin1Char('='));
        if (equal >= 0) {
            setCode(rows[i], code.first(equal + 1) + change(step, code.sliced(equal + 1)));
        }
    }
}

} // namespace

QString monthsText(int months)
{
    return QStringLiteral("%1 %2").arg(months).arg(nameOf(kUnits, ProjectUnit::Months));
}

QString cleanName(const QString& name)
{
    static const QRegularExpression forbidden(QStringLiteral("[=\"#]"));
    return ProjectSheet::cleanName(QString(name).remove(forbidden));
}

QDate monthOf(const QString& text)
{
    static const QRegularExpression digits(QStringLiteral("^(\\d{1,2})/(\\d{4})$"));
    static const QRegularExpression words(QStringLiteral("^(\\p{L}+)\\.?\\s+(\\d{4})$"), QRegularExpression::UseUnicodePropertiesOption);
    const QString typed = text.trimmed();
    if (const auto match = digits.match(typed); match.hasMatch()) {
        return QDate(match.captured(2).toInt(), match.captured(1).toInt(), 1);
    }
    if (const auto match = words.match(typed); match.hasMatch()) {
        const QString wanted = ProjectSheet::normalized(match.captured(1));
        for (const QLocale::Language language : {QLocale::English, QLocale::French}) {
            const QLocale locale(language);
            for (int month = 1; month <= 12; ++month) { // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
                if (ProjectSheet::normalized(locale.monthName(month)) == wanted) {
                    return QDate(match.captured(2).toInt(), month, 1);
                }
            }
        }
    }
    return {};
}

qsizetype keywordLength(const QString& line)
{
    const QString code = line.first(commentStart(line));
    const auto found = headerOf(code.trimmed());
    if (!found) {
        return 0;
    }
    const qsizetype quote = code.indexOf(QLatin1Char('"'));
    return quote < 0 ? code.size() : quote;
}

void parse(Project& project)
{
    Reader(project).read();
}

Project make(const QString& script)
{
    Project project;
    project.script = script;
    project.script.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QChar(QChar::ParagraphSeparator), QLatin1Char('\n'));
    parse(project);
    return project;
}

Project inSituation(const Project& project, const Data::ProjectSituation& situation)
{
    Project result = project;
    for (ProjectEvent& event : result.events) {
        const QString name = ProjectSheet::normalized(event.name);
        event.skipped = !situation.all && std::none_of(situation.purchases.cbegin(), situation.purchases.cend(), [&name](const QString& purchase) {
            return ProjectSheet::normalized(purchase) == name;
        });
    }
    for (const Data::ProjectSituation::Change& change : situation.changes) {
        const QString name = ProjectSheet::normalized(change.name);
        for (ProjectLine& line : result.lines) {
            if (line.section == ProjectSection::Assumption && ProjectSheet::normalized(line.name) == name) {
                line.formula = change.formula;
            }
        }
    }
    return result;
}

QString write(const Project& project)
{
    QStringList rows{header(Word::ProjectName, project.name)};
    const auto add = [&](int step, ProjectSection section, const QString& title) {
        bool first = true;
        for (const ProjectLine& line : project.lines) {
            if (line.step == step && line.section == section) {
                if (std::exchange(first, false) && !title.isEmpty()) {
                    if (step == 0) {
                        rows.append(QString());
                    }
                    rows.append(title);
                }
                rows.append(lineText(line));
            }
        }
    };
    add(0, ProjectSection::Assumption, header(Word::Assumptions));
    add(0, ProjectSection::ExtraSavings, header(Word::ExtraSavings));
    for (int step = 1; step <= project.events.size(); ++step) {
        rows += {QString(), eventText(project.events.at(step - 1))};
        add(step, ProjectSection::Cost, {});
        add(step, ProjectSection::Sale, {});
        add(step, ProjectSection::Funding, header(Word::Funding));
        add(step, ProjectSection::Monthly, header(Word::Monthly));
        add(step, ProjectSection::Yearly, header(Word::Yearly));
        for (ProjectLoan loan : project.loans) {
            if (loan.step != step) {
                continue;
            }
            rows.append(header(Word::Loan, loan.name));
            for (const auto& key : kLoanKeys) {
                const QString* field = fieldOf(loan, key.key);
                const QString value = field != nullptr ? field->simplified()
                    : (loan.latestEnd.isValid() ? loan.latestEnd.toString(QStringLiteral("MM/yyyy")) : QString());
                if (!value.isEmpty()) {
                    rows.append(entry(nameOf(kLoanKeys, key.key), value));
                }
            }
        }
    }
    add(0, ProjectSection::Result, header(Word::Results));
    add(0, ProjectSection::Alternative, header(Word::Compare, project.alternative));
    if (Data::ProjectOutlook outlook = project.outlook; outlook.exists()) {
        rows += {QString(), header(Word::Outlook)};
        for (const auto& key : kOutlookKeys) {
            if (const QString value = fieldOf(outlook, key.key).simplified(); !value.isEmpty()) {
                rows.append(entry(nameOf(kOutlookKeys, key.key), value));
            }
        }
    }
    for (const Data::ProjectSituation& situation : project.situations) {
        rows += {QString(), header(Word::Situation, situation.name)};
        rows.append(entry(nameOf(kChoiceWords, ChoiceWord::Purchases),
                          situation.all ? nameOf(kChoiceWords, ChoiceWord::All)
                              : situation.purchases.isEmpty() ? nameOf(kChoiceWords, ChoiceWord::None)
                                                              : situation.purchases.join(QStringLiteral("; "))));
        for (const Data::ProjectSituation::Change& change : situation.changes) {
            rows.append(entry(change.name, change.formula));
        }
    }
    rows.append(QString());
    return rows.join(QLatin1Char('\n'));
}

void fixDates(Project& project, const QDate& today)
{
    QStringList rows = rowsOf(project);
    const ProjectSheet sheet(project, {});
    for (qsizetype i = 0; i < project.events.size(); ++i) {
        const ProjectEvent& event = project.events.at(i);
        const ProjectSheet::Value month = sheet.month(static_cast<int>(i) + 1);
        if (!event.sale && !event.date.isValid() && event.after.isEmpty() && month.ok()) {
            const QDate date = QDate(today.year(), today.month(), 1).addMonths(static_cast<int>(month.number));
            setCode(rows[event.id - 1], header(Word::Purchase, event.name, whenText(date)));
        }
    }
    setRows(project, rows);
}

bool setProjectName(Project& project, const QString& name)
{
    const QString clean = cleanName(name);
    if (clean.isEmpty()) {
        return false;
    }
    QStringList rows = rowsOf(project);
    const auto row = std::find_if(rows.begin(), rows.end(), [](const QString& candidate) {
        const auto found = headerOf(codeOf(candidate));
        return found && found->word == Word::ProjectName;
    });
    if (row == rows.end()) {
        rows.prepend(header(Word::ProjectName, clean));
    } else {
        setCode(*row, header(Word::ProjectName, clean));
    }
    setRows(project, rows);
    return true;
}

bool setFormula(Project& project, int lineId, const QString& formula)
{
    const ProjectLine* line = lineOf(project, lineId);
    if (line == nullptr) {
        return false;
    }
    const QString typed = cleanFormula(formula);
    QStringList rows = rowsOf(project);
    const QString code = codeOf(rows.at(lineId - 1));
    const ProjectUnit unit = line->unit;
    setCode(rows[lineId - 1], code.first(code.indexOf(QLatin1Char('=')) + 1) + QLatin1Char(' ') + (typed.isEmpty() ? QStringLiteral("0") : typed));
    setRows(project, rows);
    // "24" in place of "24 months" is still a duration.
    if (const ProjectLine* changed = lineOf(project, lineId); changed != nullptr && changed->unit != unit && changed->unit == ProjectUnit::Money) {
        setUnit(project, lineId, unit);
    }
    return true;
}

bool setUnit(Project& project, int lineId, ProjectUnit unit)
{
    const ProjectLine* line = lineOf(project, lineId);
    if (line == nullptr) {
        return false;
    }
    QStringList rows = rowsOf(project);
    const QString suffix = unit == guessedUnit(line->formula) ? QString() : QStringLiteral(" (%1)").arg(nameOf(kUnits, unit));
    setCode(rows[lineId - 1], line->name + suffix + QStringLiteral(" = ") + line->formula);
    setRows(project, rows);
    return true;
}

bool setLineName(Project& project, int lineId, const QString& name)
{
    const ProjectLine* line = lineOf(project, lineId);
    const QString clean = cleanName(name);
    if (line == nullptr || clean.isEmpty()) {
        return false;
    }
    const QString old = line->name;
    const int step = line->step;
    const QString wanted = ProjectSheet::normalized(clean);
    int same = 0;
    for (const ProjectLine& other : project.lines) {
        if (other.id != lineId && other.step == step && ProjectSheet::normalized(other.name) == wanted) {
            return false;
        }
        same += ProjectSheet::normalized(other.name) == ProjectSheet::normalized(old) ? 1 : 0;
    }
    QStringList rows = rowsOf(project);
    const ProjectUnit unit = line->unit;
    setCode(rows[lineId - 1], clean + (unit == guessedUnit(line->formula) ? QString() : QStringLiteral(" (%1)").arg(nameOf(kUnits, unit)))
                                  + QStringLiteral(" = ") + line->formula);
    const ProjectEvent* event = step > 0 ? &project.events.at(step - 1) : nullptr;
    eachFormula(project, rows, [&](int at, const QString& formula) {
        QString result = at == step || same == 1 ? ProjectSheet::renamed(formula, old, clean) : formula;
        if (event != nullptr) {
            for (const QString& prefix : {QString(), QStringLiteral("sale "), QStringLiteral("vente ")}) {
                const QString full = prefix + event->name + QLatin1Char('.');
                if (event->sale || prefix.isEmpty()) {
                    result = ProjectSheet::renamed(result, full + old, full + clean);
                }
            }
        }
        return result;
    });
    if (line->section == ProjectSection::Assumption) {
        for (const Data::ProjectSituation& situation : std::as_const(project.situations)) {
            for (const Data::ProjectSituation::Change& change : situation.changes) {
                if (ProjectSheet::normalized(change.name) == ProjectSheet::normalized(old)) {
                    const QString code = codeOf(rows.at(change.id - 1));
                    setCode(rows[change.id - 1], clean + QLatin1Char(' ') + code.sliced(code.indexOf(QLatin1Char('='))));
                }
            }
        }
    }
    setRows(project, rows);
    return true;
}

bool removeLine(Project& project, int lineId)
{
    if (lineOf(project, lineId) == nullptr) {
        return false;
    }
    QStringList rows = rowsOf(project);
    rows.removeAt(lineId - 1);
    setRows(project, rows);
    return true;
}

int addLine(Project& project, ProjectSection section, int step, const QString& name)
{
    static const QHash<int, Word> words = {
        {static_cast<int>(ProjectSection::Assumption), Word::Assumptions}, {static_cast<int>(ProjectSection::Result), Word::Results},
        {static_cast<int>(ProjectSection::Funding), Word::Funding}, {static_cast<int>(ProjectSection::Monthly), Word::Monthly},
        {static_cast<int>(ProjectSection::Yearly), Word::Yearly}, {static_cast<int>(ProjectSection::Alternative), Word::Compare},
        {static_cast<int>(ProjectSection::ExtraSavings), Word::ExtraSavings},
    };
    const bool alone = section == ProjectSection::Assumption || section == ProjectSection::Result || section == ProjectSection::Alternative
        || section == ProjectSection::ExtraSavings;
    if (alone != (step == 0) || step < 0 || step > project.events.size()
        || (step > 0 && (section == ProjectSection::Sale) != project.events.at(step - 1).sale)) {
        return -1;
    }
    QStringList rows = rowsOf(project);
    const QString row = entry(name, QStringLiteral("0"));
    qsizetype at = -1;
    if (section == ProjectSection::Cost || section == ProjectSection::Sale) {
        at = endOf(rows, project.events.at(step - 1).id - 1, any);
        rows.insert(at, row);
    } else {
        const Word word = words.value(static_cast<int>(section));
        // The part of this event, or of the whole script.
        const qsizetype first = step > 0 ? project.events.at(step - 1).id - 1 : 0;
        const qsizetype last = step > 0 ? endOf(rows, first, isTop) : rows.size();
        qsizetype part = -1;
        for (qsizetype i = first; i < last && part < 0; ++i) {
            if (const auto found = headerOf(codeOf(rows.at(i))); found && found->word == word) {
                part = i;
            }
        }
        if (part >= 0) {
            at = endOf(rows, part, any);
            rows.insert(at, row);
        } else if (step > 0) {
            rows.insert(last, header(word));
            at = last + 1;
            rows.insert(at, row);
        } else if (section == ProjectSection::Assumption) {
            const auto title = headerOf(codeOf(rows.first()));
            const qsizetype start = title && title->word == Word::ProjectName ? 1 : 0;
            rows.insert(start, QString());
            rows.insert(start + 1, header(word));
            at = start + 2;
            rows.insert(at, row);
        } else {
            at = appendPart(rows, {header(word, section == ProjectSection::Alternative ? text(QT_TRANSLATE_NOOP("ProjectScript", "Renting")) : QString()), row}) + 1;
        }
    }
    setRows(project, rows);
    return static_cast<int>(at) + 1;
}

bool setLoanName(Project& project, int loanId, const QString& name)
{
    const ProjectLoan* loan = loanOf(project, loanId);
    const QString clean = cleanName(name);
    const QString wanted = ProjectSheet::normalized(clean);
    if (loan == nullptr || clean.isEmpty() || std::any_of(project.loans.cbegin(), project.loans.cend(), [&wanted, loanId](const ProjectLoan& other) {
            return other.id != loanId && ProjectSheet::normalized(other.name) == wanted;
        })) {
        return false;
    }
    const QString old = loan->name;
    QStringList rows = rowsOf(project);
    setCode(rows[loanId - 1], header(Word::Loan, clean));
    eachFormula(project, rows, [&](int /*step*/, const QString& formula) { return ProjectSheet::renamed(formula, old, clean); });
    setRows(project, rows);
    return true;
}

bool setLoanField(Project& project, int loanId, LoanKey key, const QString& typed)
{
    if (loanOf(project, loanId) == nullptr) {
        return false;
    }
    QStringList rows = rowsOf(project);
    const qsizetype end = endOf(rows, loanId - 1, any);
    const QString formula = cleanFormula(typed);
    for (qsizetype i = loanId; i < end; ++i) {
        const auto found = entryOf(codeOf(rows.at(i)));
        if (found && keyOf(kLoanKeys, found->name) == key) {
            if (formula.isEmpty()) {
                rows.removeAt(i);
            } else {
                setCode(rows[i], found->name + QStringLiteral(" = ") + formula);
            }
            setRows(project, rows);
            return true;
        }
    }
    if (!formula.isEmpty()) {
        rows.insert(end, entry(nameOf(kLoanKeys, key), formula));
        setRows(project, rows);
    }
    return true;
}

int addLoan(Project& project, int step, const QString& name)
{
    if (step < 1 || step > project.events.size() || project.events.at(step - 1).sale) {
        return -1;
    }
    QStringList rows = rowsOf(project);
    const qsizetype at = endOf(rows, project.events.at(step - 1).id - 1, isTop);
    const QStringList part{header(Word::Loan, name),
                           entry(nameOf(kLoanKeys, LoanKey::Rate), QStringLiteral("3,9 %")),
                           entry(nameOf(kLoanKeys, LoanKey::Insurance), QStringLiteral("0,30 %")),
                           entry(nameOf(kLoanKeys, LoanKey::Months), QStringLiteral("60 ") + nameOf(kUnits, ProjectUnit::Months))};
    for (qsizetype i = 0; i < part.size(); ++i) {
        rows.insert(at + i, part.at(i));
    }
    setRows(project, rows);
    return static_cast<int>(at) + 1;
}

bool removeLoan(Project& project, int loanId)
{
    if (loanOf(project, loanId) == nullptr) {
        return false;
    }
    QStringList rows = rowsOf(project);
    const qsizetype end = endOf(rows, loanId - 1, any);
    rows.remove(loanId - 1, end - loanId + 1);
    setRows(project, rows);
    return true;
}

bool setEventName(Project& project, int eventId, const QString& name)
{
    const ProjectEvent* event = eventOf(project, eventId);
    const QString clean = cleanName(name);
    const QString wanted = ProjectSheet::normalized(clean);
    if (event == nullptr || clean.isEmpty()) {
        return false;
    }
    const QString old = event->name;
    const QString oldWanted = ProjectSheet::normalized(old);
    if (wanted != oldWanted && std::any_of(project.events.cbegin(), project.events.cend(),
                                           [&wanted](const ProjectEvent& other) { return ProjectSheet::normalized(other.name) == wanted; })) {
        return false;
    }
    QStringList rows = rowsOf(project);
    eachFormula(project, rows, [&](int /*step*/, const QString& formula) {
        QString result = ProjectSheet::renamed(formula, old, clean);
        for (const QString& prefix : {QStringLiteral("sale "), QStringLiteral("vente ")}) {
            result = ProjectSheet::renamed(result, prefix + old, prefix + clean);
        }
        return result;
    });
    // The names between quotes: the purchase, its sale, and what comes after it.
    for (const ProjectEvent& other : std::as_const(project.events)) {
        QStringList parts = rows.at(other.id - 1).split(QLatin1Char('"'));
        for (qsizetype i = 1; i < parts.size(); i += 2) {
            if (ProjectSheet::normalized(parts.at(i).simplified()) == oldWanted) {
                parts[i] = clean;
            }
        }
        rows[other.id - 1] = parts.join(QLatin1Char('"'));
    }
    changePurchase(project, rows, old, clean);
    setRows(project, rows);
    return true;
}

bool setEventDate(Project& project, int eventId, const QDate& month)
{
    const ProjectEvent* event = eventOf(project, eventId);
    if (event == nullptr || !month.isValid()) {
        return false;
    }
    QStringList rows = rowsOf(project);
    setCode(rows[eventId - 1], header(event->sale ? Word::Sale : Word::Purchase, event->name, whenText(month)));
    setRows(project, rows);
    return true;
}

bool setEventDelay(Project& project, int eventId, const QString& delay)
{
    const ProjectEvent* event = eventOf(project, eventId);
    const QString formula = cleanFormula(delay);
    if (event == nullptr || event->after.isEmpty() || formula.isEmpty()) {
        return false;
    }
    const QString after = isFrench() ? QStringLiteral("après") : QStringLiteral("after");
    const QString name = event->sale && ProjectSheet::normalized(event->after) == ProjectSheet::normalized(event->name)
        ? QString() : QStringLiteral(" \"%1\"").arg(event->after);
    QStringList rows = rowsOf(project);
    setCode(rows[eventId - 1], header(event->sale ? Word::Sale : Word::Purchase, event->name,
                                      after + name + QLatin1Char(' ') + formula));
    setRows(project, rows);
    return true;
}

int addPurchase(Project& project, const QString& name, const QDate& month)
{
    QStringList rows = rowsOf(project);
    const qsizetype at = appendPart(rows, {header(Word::Purchase, name, whenText(month)),
                                           entry(text(QT_TRANSLATE_NOOP("ProjectScript", "price")), QStringLiteral("0"))});
    setRows(project, rows);
    return static_cast<int>(at) + 1;
}

int addSale(Project& project, int purchaseStep)
{
    if (purchaseStep < 1 || purchaseStep > project.events.size() || project.events.at(purchaseStep - 1).sale) {
        return -1;
    }
    const QString name = project.events.at(purchaseStep - 1).name;
    const QString wanted = ProjectSheet::normalized(name);
    if (std::any_of(project.events.cbegin(), project.events.cend(),
                    [&wanted](const ProjectEvent& event) { return event.sale && ProjectSheet::normalized(event.name) == wanted; })) {
        return -1;
    }
    const auto price = std::find_if(project.lines.cbegin(), project.lines.cend(),
                                    [purchaseStep](const ProjectLine& line) { return line.step == purchaseStep && line.section == ProjectSection::Cost; });
    const QString formula = price == project.lines.cend() ? QStringLiteral("0") : QStringLiteral("[%1.%2]").arg(name, price->name);
    QStringList rows = rowsOf(project);
    const qsizetype at = appendPart(rows, {header(Word::Sale, name, isFrench() ? QStringLiteral("après 24 mois") : QStringLiteral("after 24 months")),
                                           entry(text(QT_TRANSLATE_NOOP("ProjectScript", "sale price")), formula)});
    setRows(project, rows);
    return static_cast<int>(at) + 1;
}

bool removeEvent(Project& project, int eventId)
{
    const ProjectEvent* event = eventOf(project, eventId);
    if (event == nullptr) {
        return false;
    }
    const QString name = ProjectSheet::normalized(event->name);
    const bool sale = event->sale;
    QStringList rows = rowsOf(project);
    if (!sale) {
        changePurchase(project, rows, event->name, {});
    }
    for (auto other = project.events.crbegin(); other != project.events.crend(); ++other) {
        if (other->id == eventId || (!sale && other->sale && ProjectSheet::normalized(other->name) == name)) {
            const qsizetype first = other->id - 1;
            rows.remove(first, endOf(rows, first, isTop) - first);
        }
    }
    setRows(project, rows);
    return true;
}

QString guide()
{
    return isFrench() ? QString::fromUtf8(R"(projet "Nom"                       le nom du projet
hypothèses                         des valeurs à réutiliser
résultats                          d'autres calculs, hors des totaux

achat "Nom" en septembre 2029      une chose à acheter, et quand
achat "Nom" dans 9 mois            le mois est fixé à l'enregistrement
achat "Nom" après "Autre" 24 mois  24 mois après un autre achat
vente "Nom" après 24 mois          revendre un achat : la première ligne est
                                   le prix, les autres sont des frais
  Le reste du prêt est remboursé. L'argent sert aux achats suivants.

Sous un achat, dans cet ordre :
  nom du coût = formule            autant de lignes que voulu, le prix d'abord
aides                              ce qui paie sans prêt
prêt "Nom"                         le montant est calculé : ce qui manque
                                   après l'épargne. Sinon : montant = ...
  apport = 20 000                  l'épargne à utiliser, sinon toute
  taux = 3,9 %
  assurance = 0,30 %               par an, sur le montant du prêt
  durée = 25 ans                   ou mensualité = 900 : la durée est calculée
  frais = 1,2 %                    du prêt, ou un montant
  mensualité max = 35 % * [#Revenus mensuels]
  fin au plus tard = 06/2050
chaque mois                        ce que l'achat coûte ensuite
chaque année

comparer "Louer"                   une autre solution, par mois
  loyer = 950

épargne en plus                    de l'argent qui n'est sur aucun compte
  apport familial = 20 000

bilan                              ce qu'il vous reste après des années
  durée = 10 ans                   après le premier achat
  épargne par mois = 1 000         avec l'autre solution (le loyer)
  rendement = 3 %                  par an, de toute l'épargne
  évolution des prix = 1 %         par an, de ce que vous gardez
situation "Attendre"               une ligne du bilan, autant que voulu
  achats = Appartement 2           ou plusieurs : A; B, ou tous, ou aucun
  hypothèse = autre valeur         change une ligne des hypothèses

Formules :
  8 % * [prix]                     une ligne du même achat
  [Appartement 1.prix]             une ligne d'un autre achat
  [vente Appartement 1.prix]       une ligne d'une vente
  [Appartement 1.total]  .mois gardés  .vente  .reste
  [Prêt 1.mensualité]  .montant  .reste dû  .coût
  [#Revenus mensuels]  [#Épargne à la date]  [#Patrimoine]
  MIN(a; b)  MAX(a; b)  SI(test; a; b)
  CROISSANCE(montant; taux par an; mois)

nom (%) = ...                      l'unité du résultat : € % mois nombre
# un commentaire)")
                      : QString::fromUtf8(R"(project "Name"                     the name of the project
assumptions                        values to use again
results                            other calculations, in no total

purchase "Name" in September 2029  something to buy, and when
purchase "Name" in 9 months        the month is fixed when you save
purchase "Name" after "Other" 24 months
sale "Name" after 24 months        sell a purchase: the first line is the
                                   price, the others are costs
  The rest of the loan is paid back. The money goes to the next purchases.

Under a purchase, in this order:
  name of the cost = formula       as many lines as you want, the price first
funding                            what pays with no loan
loan "Name"                        the amount is calculated: what is missing
                                   after the savings. If not: amount = ...
  own money = 20 000               the savings to use, if not all of them
  rate = 3,9 %
  insurance = 0,30 %               a year, on the amount of the loan
  duration = 25 years              or payment = 900: the duration is calculated
  fees = 1,2 %                     of the loan, or an amount
  maximum payment = 35 % * [#Monthly income]
  latest end = 06/2050
every month                        what the purchase costs after
every year

compare "Rent"                     another solution, each month
  rent = 950

extra savings                      money that is on none of your accounts
  family gift = 20 000

outlook                            what you have after some years
  duration = 10 years              after the first purchase
  savings a month = 1 000          with the other solution (the rent)
  return = 3 %                     a year, of all the savings
  change of the prices = 1 %       a year, of what you keep
situation "Wait"                   a line of the outlook, as many as you want
  purchases = Flat 2               or several: A; B, or all, or none
  assumption = other value         changes a line of the assumptions

Formulas:
  8 % * [price]                    a line of the same purchase
  [Flat 1.price]                   a line of another purchase
  [sale Flat 1.price]              a line of a sale
  [Flat 1.total]  .months kept  .sale  .left
  [Loan 1.payment]  .amount  .left to pay  .cost
  [#Monthly income]  [#Savings at the date]  [#Net worth]
  MIN(a; b)  MAX(a; b)  IF(test; a; b)
  GROWTH(amount; rate a year; months)

name (%) = ...                     the unit of the result: € % months number
# a comment)");
}

} // namespace ProjectScript
