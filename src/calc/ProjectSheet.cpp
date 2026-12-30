#include "ProjectSheet.h"

#include "calc/ProjectScript.h"
#include "utils/Money.h"

#include <QCoreApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <tuple>
#include <utility>

namespace {

constexpr double kPercent = 100.0;
constexpr double kEqual = 1e-9;
constexpr double kHalfCent = 0.005;
constexpr int kOutlookMonths = 120;
const QString kRunning = QStringLiteral("the outlook"); // a key of ProjectSheet::m_running

// The change of a month, for a change of a year.
double monthly(double yearly) { return std::pow(1.0 + yearly, 1.0 / LoanCalc::kMonthsPerYear); }

QString text(const char* source)
{
    return QCoreApplication::translate("ProjectSheet", source);
}

ProjectSheet::Value failure(const QString& error)
{
    return {0, error};
}

template<typename Key>
struct Name {
    Key key;
    const char* english;
    const char* french;
};

using Figure = ProjectSheet::Figure;
using Function = ProjectSheet::Function;
using LoanField = ProjectSheet::LoanField;
using EventField = ProjectSheet::EventField;

// Saved formulas have these names: do not change one, add another one.
constexpr std::array<Name<Figure>, 10> kFigures = {{
    {Figure::TotalCosts, "Total costs", "Total des coûts"},
    {Figure::TotalCosts2, "Total costs 2", "Total des coûts 2"},
    {Figure::TotalFunding, "Total funding", "Total du financement"},
    {Figure::TotalFunding2, "Total funding 2", "Total du financement 2"},
    {Figure::MonthlyIncome, "Monthly income", "Revenus mensuels"},
    {Figure::MonthlySpending, "Monthly spending", "Dépenses mensuelles"},
    {Figure::NetWorth, "Net worth", "Patrimoine"},
    {Figure::SavingsToday, "Savings today", "Épargne aujourd'hui"},
    {Figure::SavingsAtDate, "Savings at the date", "Épargne à la date"},
    {Figure::AverageReturn, "Average return", "Rendement moyen"},
}};
constexpr std::array<Name<Function>, 12> kFunctions = {{
    {Function::Min, "MIN", "MIN"},
    {Function::Max, "MAX", "MAX"},
    {Function::Sum, "SUM", "SOMME"},
    {Function::If, "IF", "SI"},
    {Function::Round, "ROUND", "ARRONDI"},
    {Function::Growth, "GROWTH", "CROISSANCE"},
    {Function::Growth, "GROWTH", "EVOLUTION"},
    {Function::Payment, "PAYMENT", "MENSUALITE"},
    {Function::Interest, "INTEREST", "INTERETS"},
    {Function::Insurance, "INSURANCE", "ASSURANCE"},
    {Function::Remaining, "REMAINING", "CAPITAL_RESTANT"},
    {Function::At, "AT", "A_LA_DATE"},
}};
constexpr std::array<Name<LoanField>, 9> kLoanFields = {{
    {LoanField::Amount, "amount", "montant"},
    {LoanField::Rate, "rate", "taux"},
    {LoanField::Months, "months", "durée"},
    {LoanField::Payment, "payment", "mensualité"},
    {LoanField::Interest, "interest", "intérêts"},
    {LoanField::Insurance, "insurance", "assurance"},
    {LoanField::Fees, "fees", "frais"},
    {LoanField::Cost, "cost", "coût"},
    {LoanField::LeftToPay, "left to pay", "reste dû"},
}};
constexpr std::array<Name<EventField>, 5> kEventFields = {{
    {EventField::Total, "total", "total"},
    {EventField::MonthsKept, "months kept", "mois gardés"},
    {EventField::Sale, "sale", "vente"},
    {EventField::Left, "left", "reste"},
    {EventField::Month, "month", "mois"},
}};
using OutlookField = ProjectSheet::OutlookField;
constexpr std::array<Name<OutlookField>, 8> kOutlookFields = {{
    {OutlookField::NetWorth, "net worth", "patrimoine"},
    {OutlookField::Savings, "savings", "épargne"},
    {OutlookField::Goods, "goods", "biens"},
    {OutlookField::Debt, "loans", "prêts"},
    {OutlookField::Paid, "paid", "déboursé"},
    {OutlookField::Cost, "cost", "coût"},
    {OutlookField::PutAside, "put aside", "mis de côté"},
    {OutlookField::Gains, "gains", "gains"},
}};
constexpr double kNever = std::numeric_limits<double>::infinity();

template<typename Names, typename Key>
QString shownName(const Names& names, Key key)
{
    const auto found = std::find_if(names.cbegin(), names.cend(), [key](const auto& name) { return name.key == key; });
    return QString::fromUtf8(QLocale().language() == QLocale::French ? found->french : found->english);
}

template<typename Names>
auto keyOf(const Names& names, const QString& normalized) -> std::optional<decltype(names.front().key)>
{
    for (const auto& name : names) {
        if (normalized == ProjectSheet::normalized(QString::fromUtf8(name.english))
            || normalized == ProjectSheet::normalized(QString::fromUtf8(name.french))) {
            return name.key;
        }
    }
    return std::nullopt;
}

QString problemText(LoanCalc::Problem problem)
{
    using LoanCalc::Problem;
    switch (problem) {
    case Problem::None: break;
    case Problem::Rate: return text(QT_TRANSLATE_NOOP("ProjectSheet", "The rate and the insurance must be from 0 to 100 %."));
    case Problem::Months: return text(QT_TRANSLATE_NOOP("ProjectSheet", "The duration must be from 1 to 600 months."));
    case Problem::InterestNotPaid: return text(QT_TRANSLATE_NOOP("ProjectSheet", "This monthly payment does not cover the interest."));
    case Problem::TooLong: return text(QT_TRANSLATE_NOOP("ProjectSheet", "This monthly payment needs more than 50 years."));
    case Problem::AmountNotPaid: return text(QT_TRANSLATE_NOOP("ProjectSheet", "This monthly payment does not pay back the amount in this time."));
    case Problem::RateTooHigh: return text(QT_TRANSLATE_NOOP("ProjectSheet", "The rate would be above 100 %."));
    case Problem::NothingToBorrow: return text(QT_TRANSLATE_NOOP("ProjectSheet", "There is nothing to borrow."));
    }
    return {};
}

QString unknownName(const QString& name)
{
    return text(QT_TRANSLATE_NOOP("ProjectSheet", "\"%1\" does not exist in this project.")).arg(name);
}

} // namespace

QString ProjectSheet::nameOf(Figure figure) { return shownName(kFigures, figure); }
QString ProjectSheet::nameOf(Function function) { return shownName(kFunctions, function); }
QString ProjectSheet::nameOf(LoanField field) { return shownName(kLoanFields, field); }
QString ProjectSheet::nameOf(EventField field) { return shownName(kEventFields, field); }
QString ProjectSheet::nameOf(OutlookField field) { return shownName(kOutlookFields, field); }

QString ProjectSheet::normalized(QStringView name)
{
    QString result;
    for (const QChar letter : name.toString().normalized(QString::NormalizationForm_D)) {
        if (letter.category() != QChar::Mark_NonSpacing) {
            result.append(letter.isSpace() ? QLatin1Char(' ') : letter.toLower());
        }
    }
    return result.trimmed();
}

QString ProjectSheet::cleanName(const QString& name)
{
    static const QRegularExpression forbidden(QStringLiteral("[\\[\\];]"));
    static const QRegularExpression prefix(QStringLiteral("^[#@\\s]+"));
    return QString(name).remove(forbidden).remove(prefix).simplified();
}

bool ProjectSheet::isPlainNumber(const QString& formula)
{
    static const QRegularExpression operators(QStringLiteral("[^\\d\\s.,%\\x{00a0}\\x{202f}\\-\\x{2212}]"));
    return !operators.match(formula).hasMatch() && !formula.trimmed().isEmpty();
}

QString ProjectSheet::renamed(const QString& formula, const QString& from, const QString& to)
{
    static const QRegularExpression references(QStringLiteral("\\[([^\\]]*)\\]"));
    const QString old = normalized(from);
    QString result;
    qsizetype last = 0;
    auto matches = references.globalMatch(formula);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        const QString name = match.captured(1);
        const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
        result += QStringView(formula).sliced(last, match.capturedStart(1) - last);
        if (normalized(name) == old) {
            result += to;
        } else if (dot > 0 && normalized(name.first(dot)) == old) {
            result += to + name.sliced(dot);
        } else {
            result += name;
        }
        last = match.capturedEnd(1);
    }
    return result + formula.sliced(last);
}

// ── The formulas ─────────────────────────────────────────────────────────────

struct ProjectSheet::Node {
    enum class Kind : std::uint8_t { Number, Reference, Percent, Minus, Binary, Call, Error };
    Kind kind = Kind::Number;
    double number = 0;
    QString text;       // Reference: the name; Binary: the operator; Call: the name typed; Error
    QString normalized; // Reference
    Function function = Function::Min;
    QVector<NodePtr> parts;
};

// A recursive descent parser. The first error stops it.
class ProjectSheet::Parser
{
public:
    explicit Parser(const QString& formula)
        : m_text(formula)
    {
        for (QChar& letter : m_text) {
            if (letter.isSpace()) { // the no-break spaces too
                letter = QLatin1Char(' ');
            }
        }
        if (m_text.trimmed().startsWith(QLatin1Char('='))) {
            m_at = m_text.indexOf(QLatin1Char('=')) + 1;
        }
    }

    NodePtr parse()
    {
        if (m_text.size() > kMaxFormula) {
            return error(text(QT_TRANSLATE_NOOP("ProjectSheet", "The formula is too long.")));
        }
        NodePtr node = comparison();
        skipSpaces();
        if (m_error.isEmpty() && m_at < m_text.size()) {
            m_error = unexpected();
        }
        return m_error.isEmpty() ? node : error(m_error);
    }

private:
    static NodePtr error(const QString& message)
    {
        auto node = std::make_shared<Node>();
        node->kind = Node::Kind::Error;
        node->text = message;
        return node;
    }
    NodePtr fail(const QString& message)
    {
        if (m_error.isEmpty()) {
            m_error = message;
        }
        m_at = m_text.size(); // nothing more to read
        return error(message);
    }
    [[nodiscard]] QString unexpected() const
    {
        return m_at >= m_text.size()
            ? text(QT_TRANSLATE_NOOP("ProjectSheet", "The formula is not complete."))
            : text(QT_TRANSLATE_NOOP("ProjectSheet", "\"%1\" is not expected here.")).arg(m_text.at(m_at));
    }
    static QString missingParenthesis()
    {
        return text(QT_TRANSLATE_NOOP("ProjectSheet", "A parenthesis is missing."));
    }
    void skipSpaces()
    {
        while (m_at < m_text.size() && m_text.at(m_at) == QLatin1Char(' ')) {
            ++m_at;
        }
    }
    bool take(QStringView token)
    {
        skipSpaces();
        if (QStringView(m_text).sliced(m_at).startsWith(token)) {
            m_at += token.size();
            return true;
        }
        return false;
    }
    static NodePtr make(Node::Kind kind, QVector<NodePtr> parts, const QString& text = {})
    {
        auto node = std::make_shared<Node>();
        node->kind = kind;
        node->text = text;
        node->parts = std::move(parts);
        return node;
    }

    template<typename Next>
    NodePtr binary(std::initializer_list<QStringView> operators, Next next)
    {
        NodePtr left = next();
        while (m_error.isEmpty()) {
            const auto* const found = std::find_if(operators.begin(), operators.end(), [this](QStringView token) { return take(token); });
            if (found == operators.end()) {
                break;
            }
            NodePtr right = next();
            left = make(Node::Kind::Binary, {left, right}, found->toString());
        }
        return left;
    }
    NodePtr comparison()
    {
        return binary({u"<=", u">=", u"<>", u"<", u">", u"="}, [this]() { return sum(); });
    }
    NodePtr sum() { return binary({u"+", u"-", u"\u2212"}, [this]() { return product(); }); }
    NodePtr product() { return binary({u"*", u"\u00d7", u"/", u"\u00f7"}, [this]() { return unary(); }); }
    NodePtr unary()
    {
        bool minus = false;
        while (take(u"-") || take(u"\u2212")) {
            minus = !minus;
        }
        NodePtr node = primary();
        while (take(u"%")) {
            node = make(Node::Kind::Percent, {node});
        }
        return minus ? make(Node::Kind::Minus, {node}) : node;
    }
    NodePtr primary()
    {
        if (take(u"(")) {
            NodePtr node = comparison();
            return take(u")") || !m_error.isEmpty() ? node : fail(missingParenthesis());
        }
        if (take(u"[")) {
            const qsizetype end = m_text.indexOf(QLatin1Char(']'), m_at);
            if (end < 0) {
                return fail(text(QT_TRANSLATE_NOOP("ProjectSheet", "A \"]\" is missing.")));
            }
            auto node = std::make_shared<Node>();
            node->kind = Node::Kind::Reference;
            node->text = m_text.sliced(m_at, end - m_at).trimmed();
            node->normalized = ProjectSheet::normalized(node->text);
            m_at = end + 1;
            return node;
        }
        static const QRegularExpression number(QStringLiteral("\\G(?:\\d{1,3}(?: \\d{3})+(?!\\d)|\\d+)(?:[.,]\\d+)?"));
        if (const auto match = number.match(m_text, m_at); match.hasMatch()) {
            m_at = match.capturedEnd();
            auto node = std::make_shared<Node>();
            node->number = match.captured().remove(QLatin1Char(' ')).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
            static const QRegularExpression unit(QStringLiteral("\\G\\s*(?:(\u20ac)|(mois|months?)|(ans?|years?))(?![\\p{L}_(])"),
                                                 QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
            if (const auto word = unit.match(m_text, m_at); word.hasMatch()) {
                m_at = word.capturedEnd();
                node->number *= word.hasCaptured(3) ? LoanCalc::kMonthsPerYear : 1;
            }
            return node;
        }
        static const QRegularExpression word(QStringLiteral("\\G[\\p{L}_]+"), QRegularExpression::UseUnicodePropertiesOption);
        if (const auto match = word.match(m_text, m_at); match.hasMatch()) {
            m_at = match.capturedEnd();
            return call(match.captured());
        }
        return fail(unexpected());
    }
    NodePtr call(const QString& name)
    {
        if (!take(u"(")) {
            return fail(text(QT_TRANSLATE_NOOP("ProjectSheet", "Write the name between brackets: [%1].")).arg(name));
        }
        const auto function = keyOf(kFunctions, ProjectSheet::normalized(name));
        if (!function) {
            return fail(text(QT_TRANSLATE_NOOP("ProjectSheet", "The function %1 does not exist.")).arg(name));
        }
        auto node = std::make_shared<Node>();
        node->kind = Node::Kind::Call;
        node->text = name;
        node->function = *function;
        if (!take(u")")) {
            do {
                node->parts.append(comparison());
            } while (take(u";"));
            if (!take(u")") && m_error.isEmpty()) {
                return fail(missingParenthesis());
            }
        }
        return node;
    }

    QString m_text;
    qsizetype m_at = 0;
    QString m_error;
};

ProjectSheet::NodePtr ProjectSheet::parsed(const QString& formula) const
{
    auto found = m_nodes.constFind(formula);
    if (found == m_nodes.cend()) {
        found = m_nodes.insert(formula, Parser(formula).parse());
    }
    return *found;
}

// ── The values ───────────────────────────────────────────────────────────────

ProjectSheet::ProjectSheet(const Data::Project& project, const Outside& outside)
    : m_project(project)
    , m_outside(outside)
{
    for (qsizetype i = 0; i < m_project.lines.size(); ++i) {
        m_lineNames.insert(normalized(m_project.lines.at(i).name), static_cast<int>(i));
    }
    for (qsizetype i = 0; i < m_project.loans.size(); ++i) {
        m_loanNames.insert(normalized(m_project.loans.at(i).name), static_cast<int>(i));
    }
}

ProjectSheet::~ProjectSheet() = default;
ProjectSheet::ProjectSheet(ProjectSheet&&) noexcept = default;
ProjectSheet& ProjectSheet::operator=(ProjectSheet&&) noexcept = default;

void ProjectSheet::reset()
{
    m_values.clear();
    m_loans.clear();
    m_outlook.reset();
    m_situations.clear();
}

void ProjectSheet::setOutside(const Outside& outside)
{
    m_outside = outside;
    reset();
}

void ProjectSheet::setOverride(int lineId, double value)
{
    m_overrides.insert(lineId, value);
    reset();
}

void ProjectSheet::setMonth(int step, int month)
{
    m_months.insert(step, month);
    reset();
}

void ProjectSheet::setHolding(int months)
{
    if (const int id = holdingLine(); id >= 0) {
        m_overrides.insert(id, months);
    } else {
        m_delays.insert(comparedSale(), months);
    }
    reset();
}

void ProjectSheet::clearOverrides()
{
    m_end = -1;
    m_start = LoanCalc::kMaxMonths;
    m_overrides.clear();
    m_months.clear();
    m_delays.clear();
    reset();
}

ProjectSheet::Value ProjectSheet::once(const QString& key, const QString& label, const std::function<Value()>& compute) const
{
    if (const auto found = m_values.constFind(key); found != m_values.cend()) {
        return *found;
    }
    if (m_running.contains(key)) {
        return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "The formula uses itself, through \"%1\".")).arg(label));
    }
    m_running.insert(key);
    const Value value = compute();
    m_running.remove(key);
    m_values.insert(key, value);
    return value;
}

ProjectSheet::Value ProjectSheet::evaluate(const QString& formula, int step) const
{
    const int before = std::exchange(m_step, step);
    const Value value = run(*parsed(formula));
    m_step = before;
    if (value.ok() && !std::isfinite(value.number)) {
        return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "The result is not a number (a division by zero?).")));
    }
    return value;
}

ProjectSheet::Value ProjectSheet::line(int id) const
{
    const auto found = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(),
                                    [id](const Data::ProjectLine& line) { return line.id == id; });
    if (found == m_project.lines.cend()) {
        return failure(unknownName(QString::number(id)));
    }
    return once(QStringLiteral("line%1").arg(id) + atKey(), found->name, [this, id, found]() {
        Value value = m_overrides.contains(id) ? Value{m_overrides.value(id), {}} : evaluate(found->formula, found->step);
        if (value.ok() && found->unit == Data::ProjectUnit::Money) {
            value.number = Money::roundToCents(value.number);
        }
        return value;
    });
}

ProjectSheet::Value ProjectSheet::total(Data::ProjectSection section, int step) const
{
    const QString key = QStringLiteral("total%1/%2").arg(static_cast<int>(section)).arg(step);
    const QString label = nameOf(section == Data::ProjectSection::Funding ? Figure::TotalFunding : Figure::TotalCosts);
    return once(key, label, [this, section, step]() {
        double sum = 0;
        for (const Data::ProjectLine& entry : m_project.lines) {
            if (entry.section == section && entry.step == step) {
                const Value value = line(entry.id);
                if (!value.ok()) {
                    return value;
                }
                sum += value.number;
            }
        }
        return Value{sum, {}};
    });
}

ProjectSheet::Value ProjectSheet::cell(int loanId, const QString& formula) const
{
    if (formula.trimmed().isEmpty()) {
        return {};
    }
    const auto found = std::find_if(m_project.loans.cbegin(), m_project.loans.cend(),
                                    [loanId](const Data::ProjectLoan& loan) { return loan.id == loanId; });
    const QString label = found == m_project.loans.cend() ? QString() : found->name;
    return once(QStringLiteral("cell%1/%2").arg(loanId).arg(formula), label, [this, &formula, step = found == m_project.loans.cend() ? 0 : found->step]() {
        return evaluate(formula, step);
    });
}

ProjectSheet::LoanValue ProjectSheet::solved(int id) const
{
    if (const auto found = m_loans.constFind(id); found != m_loans.cend()) {
        return *found;
    }
    LoanValue result;
    const auto found = std::find_if(m_project.loans.cbegin(), m_project.loans.cend(),
                                    [id](const Data::ProjectLoan& loan) { return loan.id == id; });
    if (found == m_project.loans.cend()) {
        result.error = unknownName(QString::number(id));
        return result;
    }
    // once() finds a loan whose own formulas need it.
    const Value outcome = once(QStringLiteral("loan%1").arg(id), found->name, [this, id, found, &result]() {
        using Data::LoanUnknown;
        LoanCalc::Terms terms;
        terms.unknown = found->unknown;
        struct Field {
            LoanUnknown unknown;
            const QString& formula;
            double& target;
        };
        for (const Field& field : {Field{LoanUnknown::Amount, found->amount, terms.amount},
                                   Field{LoanUnknown::Rate, found->rate, terms.rate},
                                   Field{LoanUnknown::Duration, found->months, terms.months},
                                   Field{LoanUnknown::Payment, found->payment, terms.payment}}) {
            if (field.unknown == found->unknown) {
                continue;
            }
            const Value value = field.unknown == LoanUnknown::Amount && found->automatic() ? automaticAmount(*found) : cell(id, field.formula);
            if (!value.ok()) {
                return value;
            }
            field.target = value.number;
        }
        const Value insurance = cell(id, found->insurance);
        if (!insurance.ok()) {
            return insurance;
        }
        terms.insurance = insurance.number;
        // Nothing to borrow is not an error: the savings pay for all of it.
        if (terms.unknown != LoanUnknown::Amount && terms.amount < kHalfCent) {
            result.loan.rate = terms.rate;
            result.loan.insuranceRate = terms.insurance;
            return Value{};
        }
        result.loan = LoanCalc::solve(terms);
        return result.loan.problem == LoanCalc::Problem::None ? Value{} : failure(problemText(result.loan.problem));
    });
    result.error = outcome.error;
    if (!m_running.contains(QStringLiteral("loan%1").arg(id))) {
        m_loans.insert(id, result);
    }
    return result;
}

ProjectSheet::LoanValue ProjectSheet::loan(int id) const
{
    LoanValue result = solved(id);
    if (!result.ok()) {
        return result;
    }
    const auto found = std::find_if(m_project.loans.cbegin(), m_project.loans.cend(),
                                    [id](const Data::ProjectLoan& loan) { return loan.id == id; });
    const Value fees = loanFees(*found, result.loan.amount);
    result.error = fees.error;
    result.fees = fees.number;
    result.cost = result.loan.totalInterest + result.loan.totalInsurance + result.fees;
    return result;
}

// ── The purchases and the sales ──────────────────────────────────────────────

ProjectSheet::Value ProjectSheet::savingsAt(int month) const
{
    const Value extra = extraAt(month);
    return extra.ok() ? Value{accountsAt(month) + extra.number, {}} : extra;
}

double ProjectSheet::accountsAt(int month) const
{
    return m_outside.savings.isEmpty()
        ? 0 : Money::roundToCents(m_outside.savings.at(std::clamp<qsizetype>(month, 0, m_outside.savings.size() - 1)));
}

int ProjectSheet::stepOf(const QString& normalizedName, bool sale) const
{
    for (qsizetype i = 0; i < m_project.events.size(); ++i) {
        const Data::ProjectEvent& event = m_project.events.at(i);
        if (event.sale == sale && normalized(event.name) == normalizedName) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

int ProjectSheet::purchase(int number) const
{
    for (qsizetype i = 0; i < m_project.events.size(); ++i) {
        if (!m_project.events.at(i).sale && --number == 0) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

bool ProjectSheet::isSkipped(int step) const
{
    return step >= 1 && step <= m_project.events.size() && m_project.events.at(step - 1).skipped;
}

int ProjectSheet::otherSide(int step) const
{
    if (step < 1 || step > m_project.events.size()) {
        return 0;
    }
    const Data::ProjectEvent& event = m_project.events.at(step - 1);
    return stepOf(normalized(event.name), !event.sale);
}

int ProjectSheet::monthsTo(const QDate& date) const
{
    const int months = m_outside.today.isValid()
        ? ((date.year() - m_outside.today.year()) * LoanCalc::kMonthsPerYear) + date.month() - m_outside.today.month() : 0;
    return std::clamp(months, 0, LoanCalc::kMaxMonths);
}

ProjectSheet::Value ProjectSheet::month(int step) const
{
    if (step < 1 || step > m_project.events.size()) {
        return {};
    }
    const Data::ProjectEvent& event = m_project.events.at(step - 1);
    return once(QStringLiteral("month%1").arg(step), event.name, [this, step, &event]() -> Value {
        if (m_months.contains(step)) {
            return {static_cast<double>(m_months.value(step)), {}};
        }
        if (event.date.isValid()) {
            return {static_cast<double>(monthsTo(event.date)), {}};
        }
        Value start;
        if (!event.after.isEmpty()) {
            const int before = stepOf(normalized(event.after), false);
            if (before == 0) {
                return failure(unknownName(event.after));
            }
            start = month(before);
        }
        const Value delay = m_delays.contains(step) ? Value{static_cast<double>(m_delays.value(step)), {}}
            : (event.delay.isEmpty() ? Value{} : evaluate(event.delay, step));
        if (!start.ok() || !delay.ok()) {
            return start.ok() ? delay : start;
        }
        return {std::clamp(start.number + std::round(std::max(0.0, delay.number)), 0.0, static_cast<double>(LoanCalc::kMaxMonths)), {}};
    });
}

QVector<int> ProjectSheet::order() const
{
    struct Entry {
        double month;
        bool purchase;
        int step;
    };
    QVector<Entry> entries;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        const Value value = month(step);
        if (!value.ok()) {
            return {};
        }
        if (!m_project.events.at(step - 1).skipped) {
            entries.append({value.number, !m_project.events.at(step - 1).sale, step});
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return std::tie(a.month, a.purchase, a.step) < std::tie(b.month, b.purchase, b.step);
    });
    QVector<int> steps;
    for (const Entry& entry : std::as_const(entries)) {
        steps.append(entry.step);
    }
    return steps;
}

ProjectSheet::Value ProjectSheet::available(int step) const
{
    return once(QStringLiteral("available%1").arg(step), nameOf(Figure::SavingsAtDate), [this, step]() -> Value {
        const Value when = month(step);
        if (!when.ok()) {
            return when;
        }
        // The purchase of another situation: as in the first one that has it.
        if (isSkipped(step)) {
            for (int index = 0; index < m_project.situations.size(); ++index) {
                if (const ProjectSheet& other = situation(index); !other.isSkipped(step)) {
                    return other.available(step);
                }
            }
        }
        const QVector<int> steps = order();
        if (!steps.contains(step)) {
            // Another date has an error.
            for (int other = 1; other <= m_project.events.size(); ++other) {
                if (const Value value = month(other); !value.ok()) {
                    return value;
                }
            }
        }
        if (m_project.outlook.exists()) {
            return follow(static_cast<int>(when.number), step, nullptr);
        }
        const Value savings = savingsAt(static_cast<int>(when.number));
        if (!savings.ok()) {
            return savings;
        }
        double sum = savings.number;
        for (const int other : steps) {
            if (other == step) {
                break;
            }
            const bool sale = m_project.events.at(other - 1).sale;
            const Value value = sale ? saleMoney(other) : ownMoney(other);
            if (!value.ok()) {
                return value;
            }
            sum += sale ? value.number : -value.number;
        }
        return {sum, {}};
    });
}

ProjectSheet::Value ProjectSheet::ownMoney(int step) const
{
    const Value costs = total(Data::ProjectSection::Cost, step);
    const Value funding = total(Data::ProjectSection::Funding, step);
    if (!costs.ok() || !funding.ok()) {
        return costs.ok() ? funding : costs;
    }
    double needed = costs.number - funding.number;
    for (const Data::ProjectLoan& entry : m_project.loans) {
        if (entry.step == step) {
            const LoanValue value = loan(entry.id);
            if (!value.ok()) {
                return failure(value.error);
            }
            needed += value.fees - value.loan.amount;
        }
    }
    return {needed, {}};
}

ProjectSheet::Value ProjectSheet::left(int step) const
{
    const Value before = available(step);
    if (step < 1 || step > m_project.events.size() || !before.ok()) {
        return before;
    }
    const bool sale = m_project.events.at(step - 1).sale;
    const Value change = sale ? saleMoney(step) : ownMoney(step);
    return change.ok() ? Value{before.number + (sale ? change.number : -change.number), {}} : change;
}

ProjectSheet::Value ProjectSheet::saleDebt(int step) const
{
    const int bought = otherSide(step);
    double sum = 0;
    for (const Data::ProjectLoan& entry : m_project.loans) {
        if (bought > 0 && entry.step == bought) {
            const Value value = field(solved(entry.id), LoanField::LeftToPay, entry);
            if (!value.ok()) {
                return value;
            }
            sum += value.number;
        }
    }
    return {sum, {}};
}

ProjectSheet::Value ProjectSheet::saleMoney(int step) const
{
    return once(QStringLiteral("sale%1").arg(step), m_project.events.at(step - 1).name, [this, step]() -> Value {
        const Value debt = saleDebt(step);
        if (!debt.ok()) {
            return debt;
        }
        double sum = -debt.number;
        bool price = true;
        for (const Data::ProjectLine& entry : m_project.lines) {
            if (entry.step == step) {
                const Value value = line(entry.id);
                if (!value.ok()) {
                    return value;
                }
                sum += price ? value.number : -value.number;
                price = false;
            }
        }
        return {sum, {}};
    });
}

ProjectSheet::Value ProjectSheet::running(int step) const
{
    const Value monthly = total(Data::ProjectSection::Monthly, step);
    const Value yearly = total(Data::ProjectSection::Yearly, step);
    if (!monthly.ok() || !yearly.ok()) {
        return monthly.ok() ? yearly : monthly;
    }
    return {monthly.number + (yearly.number / LoanCalc::kMonthsPerYear), {}};
}

ProjectSheet::Value ProjectSheet::eventField(int step, EventField field) const
{
    const int sale = otherSide(step);
    switch (field) {
    case EventField::Total: return total(Data::ProjectSection::Cost, step);
    case EventField::Left: return left(step);
    case EventField::Month: return month(step);
    case EventField::Sale: return sale > 0 && !m_project.events.at(step - 1).skipped ? saleMoney(sale) : Value{};
    case EventField::MonthsKept: break;
    }
    const Value from = month(step);
    const Value to = sale > 0 ? month(sale) : from;
    if (!from.ok() || !to.ok()) {
        return from.ok() ? to : from;
    }
    return {std::max(0.0, to.number - from.number), {}};
}

// "flat 1.price", "sale flat 1.price" or "flat 1.total". The error is null when the
// name before the dot is not an event.
ProjectSheet::Value ProjectSheet::eventReference(const QString& typed) const
{
    const QString name = normalized(typed);
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    QString base = name.first(dot).trimmed();
    const QString wanted = name.sliced(dot + 1).trimmed();
    int step = stepOf(base, false);
    for (const QString& prefix : {QStringLiteral("sale "), QStringLiteral("vente ")}) {
        if (step == 0 && base.startsWith(prefix)) {
            step = stepOf(base.sliced(prefix.size()).trimmed(), true);
        }
    }
    if (step == 0) {
        return {};
    }
    const auto known = [](Value value) { // not null: found
        value.error = value.ok() ? QLatin1String("") : value.error;
        return value;
    };
    for (const int index : m_lineNames.values(wanted)) {
        if (m_project.lines.at(index).step == step) {
            return known(line(m_project.lines.at(index).id));
        }
    }
    if (const auto field = keyOf(kEventFields, wanted); field && !m_project.events.at(step - 1).sale) {
        return known(eventField(step, *field));
    }
    return failure(unknownName(typed));
}

// ── The loans ────────────────────────────────────────────────────────────────

ProjectSheet::Value ProjectSheet::loanFees(const Data::ProjectLoan& loan, double amount) const
{
    Value fees = cell(loan.id, loan.fees);
    if (fees.ok() && fees.number <= 1) {
        fees.number *= amount;
    }
    return fees;
}

// What is missing for the purchase, after the own money and the other loans. The
// loan pays its own fees.
ProjectSheet::Value ProjectSheet::automaticAmount(const Data::ProjectLoan& loan) const
{
    const Value costs = total(Data::ProjectSection::Cost, loan.step);
    const Value funding = total(Data::ProjectSection::Funding, loan.step);
    const Value own = loan.own.isEmpty() ? available(loan.step) : cell(loan.id, loan.own);
    const Value fees = cell(loan.id, loan.fees);
    for (const Value& value : {costs, funding, own, fees}) {
        if (!value.ok()) {
            return value;
        }
    }
    double needed = costs.number - funding.number - (loan.own.isEmpty() ? std::max(0.0, own.number) : own.number);
    for (const Data::ProjectLoan& other : m_project.loans) {
        if (other.step != loan.step || other.id == loan.id) {
            continue;
        }
        if (other.automatic()) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "Two loans of this purchase have no amount. Write the amount of one of them.")));
        }
        const LoanValue value = this->loan(other.id);
        if (!value.ok()) {
            return failure(value.error);
        }
        needed += value.fees - value.loan.amount;
    }
    if (needed <= 0) {
        return {};
    }
    return {fees.number < 1 ? needed / (1 - fees.number) : needed + fees.number, {}};
}

// ── Buying against another solution ──────────────────────────────────────────

int ProjectSheet::comparedSale() const
{
    for (int step = 1; step <= m_project.events.size(); ++step) {
        if (m_project.events.at(step - 1).sale && !isSkipped(step) && otherSide(step) > 0) {
            return step;
        }
    }
    return 0;
}

int ProjectSheet::holdingLine() const
{
    static const QRegularExpression single(QStringLiteral("^\\[([^\\]]+)\\]$"));
    const int sale = comparedSale();
    if (sale == 0) {
        return -1;
    }
    const auto match = single.match(m_project.events.at(sale - 1).delay);
    const QList<int> lines = match.hasMatch() ? m_lineNames.values(normalized(match.captured(1))) : QList<int>{};
    for (const int index : lines) {
        if (m_project.lines.at(index).step == 0) {
            return m_project.lines.at(index).id;
        }
    }
    return -1;
}

ProjectSheet::Comparison ProjectSheet::comparison() const
{
    using Data::ProjectSection;
    Comparison result;
    const int sale = comparedSale();
    const int bought = otherSide(sale);
    if (sale == 0 || m_project.alternative.isEmpty()) {
        return result;
    }
    result.sale = sale;
    const auto take = [&result](const Value& value) {
        if (!value.ok() && result.error.isEmpty()) {
            result.error = value.error;
        }
        return value.number;
    };
    const auto add = [&result](const QString& name, double value) { result.parts.append({name, value}); };
    const double months = take(eventField(bought, EventField::MonthsKept));
    result.months = static_cast<int>(months);

    double price = 0;
    double sold = 0;
    bool first = true;
    bool firstSale = true;
    for (const Data::ProjectLine& entry : m_project.lines) {
        if (entry.step != bought && entry.step != sale && entry.section != ProjectSection::Alternative) {
            continue;
        }
        const double value = take(line(entry.id));
        switch (entry.section) {
        case ProjectSection::Cost:
            if (std::exchange(first, false)) {
                price = value;
            } else {
                add(entry.name, value);
            }
            break;
        case ProjectSection::Sale:
            if (std::exchange(firstSale, false)) {
                sold = value;
            } else {
                add(entry.name, value);
            }
            break;
        case ProjectSection::Funding: add(entry.name, -value); break;
        case ProjectSection::Monthly: add(entry.name, value * months); break;
        case ProjectSection::Yearly: add(entry.name, value * months / LoanCalc::kMonthsPerYear); break;
        case ProjectSection::Alternative: result.other += value * months; break;
        case ProjectSection::Assumption:
        case ProjectSection::ExtraSavings:
        case ProjectSection::Value:
        case ProjectSection::Graph:
        case ProjectSection::Timeline: // under it
        case ProjectSection::Result: break;
        }
    }
    const int from = static_cast<int>(take(month(bought)));
    for (const Data::ProjectPeriod& period : m_project.periods) {
        if (period.step != bought || !counts(period) || period.flow == Data::ProjectPeriod::Flow::Budget) {
            continue;
        }
        const Window window = windowOf(period);
        take(Value{0, window.error});
        double times = 0;
        for (int at = from + 1; at <= from + result.months; ++at) {
            times += shareOf(period, window, at);
        }
        for (const Data::ProjectLine& entry : m_project.lines) {
            if (entry.part == period.id && times > 0) {
                add(entry.name, take(line(entry.id)) * (period.flow == Data::ProjectPeriod::Flow::Income ? -times : times));
            }
        }
    }
    double interest = 0;
    double insurance = 0;
    double fees = 0;
    for (const Data::ProjectLoan& entry : m_project.loans) {
        if (entry.step == bought) {
            const LoanValue value = loan(entry.id);
            take(Value{0, value.error});
            interest += value.loan.interestAfter(result.months);
            insurance += value.loan.insuranceAfter(result.months);
            fees += value.fees;
        }
    }
    add(text(QT_TRANSLATE_NOOP("ProjectSheet", "Interest of the loan")), interest);
    add(text(QT_TRANSLATE_NOOP("ProjectSheet", "Insurance of the loan")), insurance);
    add(text(QT_TRANSLATE_NOOP("ProjectSheet", "Fees of the loan")), fees);
    add(text(QT_TRANSLATE_NOOP("ProjectSheet", "Loss on the price")), price - sold);
    const double own = std::max(0.0, take(ownMoney(bought)));
    add(text(QT_TRANSLATE_NOOP("ProjectSheet", "Return lost on my own money")),
        own * (std::pow(1.0 + take(outlookRate()), months / LoanCalc::kMonthsPerYear) - 1.0));
    for (const Part& part : std::as_const(result.parts)) {
        result.buy += part.value;
    }
    return result;
}

// ── The outlook ──────────────────────────────────────────────────────────────

ProjectSheet::Value ProjectSheet::outlookRate() const
{
    return m_project.outlook.rate.isEmpty() ? Value{m_outside.averageReturn, {}} : evaluate(m_project.outlook.rate, 0);
}

bool ProjectSheet::fromToday() const
{
    return m_project.outlook.exists()
        && (!m_project.outlook.budget.isEmpty() || std::any_of(m_project.periods.cbegin(), m_project.periods.cend(), [](const Data::ProjectPeriod& period) {
               return period.step == 0 && period.flow != Data::ProjectPeriod::Flow::Savings;
           }));
}

ProjectSheet::Value ProjectSheet::firstEvent() const
{
    double first = m_start;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        const Value value = month(step);
        if (!value.ok()) {
            return value;
        }
        first = std::min(first, value.number);
    }
    return {m_project.events.isEmpty() && m_start == LoanCalc::kMaxMonths ? 0 : first, {}};
}

ProjectSheet::Value ProjectSheet::firstMonth() const { return fromToday() ? Value{} : firstEvent(); }

ProjectSheet::Value ProjectSheet::outlookEnd() const
{
    const Value first = firstMonth();
    if (!first.ok()) {
        return first;
    }
    const auto from = [&first](double month) {
        return Value{std::clamp(month, first.number, static_cast<double>(LoanCalc::kMaxMonths)), {}};
    };
    if (m_end >= 0) {
        return from(m_end);
    }
    if (m_project.outlook.until.isValid()) {
        return from(monthsTo(m_project.outlook.until));
    }
    const Value event = firstEvent();
    const Value months = m_project.outlook.months.isEmpty() ? Value{kOutlookMonths, {}} : evaluate(m_project.outlook.months, 0);
    if (!event.ok() || !months.ok()) {
        return event.ok() ? months : event;
    }
    return from(event.number + std::round(months.number));
}

// ── The timeline ─────────────────────────────────────────────────────────────

ProjectSheet::Value ProjectSheet::monthOf(const Data::ProjectPoint& point, int step) const
{
    using From = Data::ProjectPoint::From;
    double base = 0;
    switch (point.from) {
    case From::None: return {};
    case From::Month: return {static_cast<double>(monthsTo(point.date)), {}};
    case From::Here:
    case From::Event: {
        const int event = point.from == From::Here ? step : stepOf(normalized(point.event), point.sale);
        if (point.from == From::Event && event == 0) {
            return failure(unknownName(point.event));
        }
        if (isSkipped(event)) {
            return {kNever, {}};
        }
        const Value value = month(event);
        if (!value.ok()) {
            return value;
        }
        base = value.number;
        break;
    }
    case From::FirstPurchase:
        base = kNever;
        for (int event = 1; event <= m_project.events.size(); ++event) {
            if (!m_project.events.at(event - 1).sale && !isSkipped(event)) {
                const Value value = month(event);
                if (!value.ok()) {
                    return value;
                }
                base = std::min(base, value.number);
            }
        }
        break;
    }
    const Value delay = point.delay.isEmpty() ? Value{} : evaluate(point.delay, step);
    return delay.ok() ? Value{base + std::round(delay.number), {}} : delay;
}

ProjectSheet::Window ProjectSheet::windowOf(const Data::ProjectPeriod& period) const
{
    using From = Data::ProjectPoint::From;
    using Repeat = Data::ProjectPeriod::Repeat;
    Window window;
    const auto take = [&window](const Value& value) {
        if (!value.ok() && window.error.isEmpty()) {
            window.error = value.error;
        }
        return value.number;
    };
    // Under a purchase: while the user has it.
    const Data::ProjectPoint here{From::Here, {}, {}, false, {}};
    const double bought = period.step > 0 ? take(monthOf(here, period.step)) : 0;
    window.start = period.start.from == From::None ? bought : std::max(bought, take(monthOf(period.start, period.step)));
    window.end = period.end.from == From::None ? kNever : take(monthOf(period.end, period.step));
    if (period.repeat == Repeat::Once) {
        if (period.start.from == From::None && period.end.from != From::None) {
            window.start = window.end - 1;
        }
        window.end = std::min(window.end, window.start + 1);
    }
    if (!period.duration.isEmpty()) {
        window.end = std::min(window.end, window.start + std::round(take(evaluate(period.duration, period.step))));
    }
    if (const int sale = period.step > 0 ? otherSide(period.step) : 0; sale > 0) {
        window.end = std::min(window.end, take(month(sale)));
    }
    if (period.repeat == Repeat::Every) {
        window.every = static_cast<int>(std::lround(take(evaluate(period.every, period.step))));
        if (window.every < 1 && window.error.isEmpty()) {
            window.error = text(QT_TRANSLATE_NOOP("ProjectSheet", "The time between two costs must be 1 month or more."));
        }
    }
    return window;
}

QString ProjectSheet::periodError(const Data::ProjectPeriod& period) const { return windowOf(period).error; }

bool ProjectSheet::counts(const Data::ProjectPeriod& period) const
{
    return period.situation == 0 || period.situation == m_project.situation;
}

double ProjectSheet::shareOf(const Data::ProjectPeriod& period, const Window& window, int month)
{
    using Repeat = Data::ProjectPeriod::Repeat;
    if (month <= window.start || month > window.end) {
        return 0;
    }
    if (period.repeat == Repeat::Yearly) {
        return 1.0 / LoanCalc::kMonthsPerYear;
    }
    if (period.repeat == Repeat::Every) {
        const int passed = month - static_cast<int>(window.start);
        return window.every > 0 && passed % window.every == 0 ? 1 : 0;
    }
    return 1;
}

ProjectSheet::Value ProjectSheet::amountOf(const Data::ProjectPeriod& period) const
{
    double sum = 0;
    for (const Data::ProjectLine& entry : m_project.lines) {
        if (entry.part == period.id) {
            const Value value = line(entry.id);
            if (!value.ok()) {
                return value;
            }
            sum += value.number;
        }
    }
    return {sum, {}};
}

ProjectSheet::Value ProjectSheet::extraAt(int month) const
{
    double sum = 0;
    for (const Data::ProjectLine& entry : m_project.lines) {
        if (entry.section != Data::ProjectSection::ExtraSavings) {
            continue;
        }
        if (entry.part > 0) {
            const auto period = std::find_if(m_project.periods.cbegin(), m_project.periods.cend(),
                                             [&entry](const Data::ProjectPeriod& other) { return other.id == entry.part; });
            if (!counts(*period)) {
                continue;
            }
            const Window window = windowOf(*period);
            if (!window.error.isEmpty()) {
                return failure(window.error);
            }
            if (window.start > month) {
                continue;
            }
        }
        const Value value = line(entry.id);
        if (!value.ok()) {
            return value;
        }
        sum += value.number;
    }
    return {sum, {}};
}

ProjectSheet::Value ProjectSheet::valueOf(int step, double& growth) const
{
    double sum = 0;
    bool written = false;
    for (const Data::ProjectLine& entry : m_project.lines) {
        if (entry.step == step && entry.section == Data::ProjectSection::Value) {
            const Value value = line(entry.id);
            if (!value.ok()) {
                return value;
            }
            if (entry.unit == Data::ProjectUnit::Percent) {
                growth = value.number;
            } else {
                sum += value.number;
                written = true;
            }
        }
    }
    if (written) {
        return {sum, {}};
    }
    QString error;
    const double price = firstCost(step, error);
    return {price, error};
}

double ProjectSheet::firstCost(int step, QString& error) const
{
    const auto price = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(), [step](const Data::ProjectLine& entry) {
        return entry.step == step && entry.section == Data::ProjectSection::Cost;
    });
    if (price == m_project.lines.cend()) {
        return 0;
    }
    const Value value = line(price->id);
    error = value.error;
    return value.number;
}

ProjectSheet::Value ProjectSheet::follow(int end, int stop, Outlook* result, bool purchases) const
{
    using Flow = Data::ProjectPeriod::Flow;
    using Repeat = Data::ProjectPeriod::Repeat;
    // A purchase that is not sold yet.
    struct Held {
        int step = 0;
        int since = 0;
        double value = 0;
        double growth = 1; // a month
        double running = 0;
        QVector<LoanCalc::Loan> loans;
    };
    struct Planned {
        const Data::ProjectPeriod* period = nullptr;
        Window window;
        std::optional<double> amount; // when it is necessary: it can use a purchase before it
    };
    const Value first = firstMonth();
    if (!first.ok()) {
        return first;
    }
    int now = static_cast<int>(first.number);
    const Value start = savingsAt(now);
    if (!start.ok()) {
        return start;
    }
    double cash = start.number;

    // Not before they are necessary: they can use the savings of the first purchase.
    const Data::ProjectOutlook& plan = m_project.outlook;
    const bool today = !plan.budget.isEmpty();
    double growth = 1;
    double priceGrowth = 0;
    double costGrowth = 0;
    double budgetGrowth = 0;
    double budget = 0;
    double other = 0; // each month with no purchase
    QVector<Planned> planned;
    if (end > now || result != nullptr) {
        const auto cell = [this](const QString& formula) { return formula.isEmpty() ? Value{} : evaluate(formula, 0); };
        const Value rate = outlookRate();
        const Value prices = cell(plan.growth);
        const Value costs = cell(plan.costGrowth);
        const Value budgets = cell(plan.budgetGrowth);
        const Value saving = cell(today ? plan.budget : plan.saving);
        const Value alternative = today ? Value{} : total(Data::ProjectSection::Alternative, 0);
        for (const Value& value : {rate, prices, costs, budgets, saving, alternative}) {
            if (!value.ok()) {
                return value;
            }
        }
        if (std::min({rate.number, prices.number, costs.number, budgets.number}) <= -1) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "A change of a year must be above -100 %.")));
        }
        growth = monthly(rate.number);
        priceGrowth = prices.number;
        costGrowth = costs.number;
        budgetGrowth = budgets.number;
        other = alternative.number;
        budget = saving.number + other;
        for (const Data::ProjectPeriod& period : m_project.periods) {
            if (!counts(period) || period.flow == Flow::Savings) {
                continue;
            }
            const Window window = windowOf(period);
            if (!window.error.isEmpty()) {
                return failure(window.error);
            }
            planned.append({&period, window, {}});
        }
        if (result != nullptr) {
            result->rate = rate.number;
        }
    }

    QVector<Held> held;
    Wealth sum;             // what is summed since the start
    double given = cash;    // the savings of the start, the gifts, the funding and the budgets
    double extra = cash - accountsAt(now);
    double lowest = cash;
    int lowestMonth = now;
    double firstBudget = 0;
    const auto look = [&]() {
        if (cash < lowest) {
            lowest = cash;
            lowestMonth = now;
        }
    };
    const auto record = [&]() {
        if (result == nullptr) {
            return;
        }
        Wealth wealth = sum;
        wealth.savings = cash;
        for (const Held& entry : std::as_const(held)) {
            wealth.goods += entry.value * std::pow(entry.growth, now - entry.since);
            for (const LoanCalc::Loan& loan : entry.loans) {
                wealth.debt += loan.balanceAfter(now - entry.since);
            }
        }
        wealth.cost = given + sum.gains - wealth.net();
        result->months.append(wealth);
    };
    // One month: the return, the budget, then the costs.
    const auto step = [&]() -> QString {
        record();
        ++now;
        const int years = (now - 1 - static_cast<int>(first.number)) / LoanCalc::kMonthsPerYear;
        const double dearer = std::pow(1.0 + costGrowth, years);
        double income = budget * std::pow(1.0 + budgetGrowth, years);
        double paid = held.isEmpty() ? other * dearer : 0;
        double once = 0;
        for (const Held& entry : std::as_const(held)) {
            paid += entry.running * dearer;
            for (const LoanCalc::Loan& loan : entry.loans) {
                paid += now - entry.since <= loan.months ? loan.payment : 0;
            }
        }
        for (Planned& entry : planned) {
            const double share = shareOf(*entry.period, entry.window, now);
            if (share <= 0) {
                continue;
            }
            if (!entry.amount) {
                const Value amount = amountOf(*entry.period);
                if (!amount.ok()) {
                    return amount.error;
                }
                entry.amount = amount.number;
            }
            const double value = *entry.amount * share;
            if (entry.period->flow == Flow::Budget) {
                income += value * std::pow(1.0 + budgetGrowth, years);
                continue;
            }
            // The user writes the amount of a cost that comes once for its date.
            const double cost = (entry.period->flow == Flow::Income ? -value : value) * (entry.period->repeat == Repeat::Once ? 1 : dearer);
            paid += cost;
            if (entry.period->repeat == Repeat::Once || entry.period->repeat == Repeat::Every) {
                once += cost;
            }
        }
        const double gain = std::max(0.0, cash) * (growth - 1);
        sum.gains += gain;
        sum.saved += income - paid;
        sum.once += once;
        sum.monthly += paid - once;
        sum.paid += paid;
        given += income;
        cash += gain + income - paid;
        if (firstBudget == 0) {
            firstBudget = income;
        }
        // The gifts of this month come before its purchases.
        const Value gifts = extraAt(now);
        if (!gifts.ok()) {
            return gifts.error;
        }
        cash += gifts.number - extra;
        given += gifts.number - extra;
        extra = gifts.number;
        look();
        return {};
    };
    const auto runTo = [&](int month) -> QString {
        while (now < month) {
            if (const QString error = step(); !error.isEmpty()) {
                return error;
            }
        }
        return {};
    };

    const QVector<int> events = purchases ? order() : QVector<int>{};
    for (const int event : events) {
        const Value when = month(event);
        if (static_cast<int>(when.number) > end) {
            break;
        }
        if (const QString error = runTo(static_cast<int>(when.number)); !error.isEmpty()) {
            return failure(error);
        }
        if (event == stop) {
            return {cash, {}};
        }
        const bool sale = m_project.events.at(event - 1).sale;
        const Value change = sale ? saleMoney(event) : ownMoney(event);
        if (!change.ok()) {
            return change;
        }
        const double money = sale ? change.number : -change.number;
        cash += money;
        sum.paid -= money;
        look();
        if (sale) {
            const int bought = otherSide(event);
            held.removeIf([bought](const Held& entry) { return entry.step == bought; });
            continue;
        }
        const Value funding = total(Data::ProjectSection::Funding, event);
        given += funding.number; // ownMoney() has its error
        const Value cost = running(event);
        double yearly = priceGrowth;
        const Value value = valueOf(event, yearly);
        if (!cost.ok() || !value.ok()) {
            return cost.ok() ? value : cost;
        }
        if (yearly <= -1) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "A change of a year must be above -100 %.")));
        }
        Held entry{event, now, value.number, monthly(yearly), cost.number, {}};
        for (const Data::ProjectLoan& loan : m_project.loans) {
            if (loan.step == event) {
                entry.loans.append(solved(loan.id).loan);
            }
        }
        held.append(entry);
    }
    if (const QString error = runTo(end); !error.isEmpty()) {
        return failure(error);
    }
    record();
    if (result != nullptr) {
        result->start = static_cast<int>(first.number);
        result->budget = firstBudget;
        result->lowest = lowest;
        result->lowestMonth = lowestMonth;
        const auto mark = [result, end](double month) {
            if (month > result->start && month < end && !result->marks.contains(static_cast<int>(month))) {
                result->marks.append(static_cast<int>(month));
            }
        };
        for (const int event : events) {
            mark(month(event).number);
        }
        for (const Planned& entry : std::as_const(planned)) {
            if (entry.period->repeat == Repeat::Monthly || entry.period->repeat == Repeat::Yearly) {
                mark(entry.window.start);
                mark(entry.window.end);
            }
        }
        std::sort(result->marks.begin(), result->marks.end());
    }
    return {cash, {}};
}

ProjectSheet::Outlook ProjectSheet::savingsOnly(int months) const
{
    Outlook result;
    result.error = follow(months, 0, &result, false).error;
    if (!result.error.isEmpty()) {
        result.months.clear();
    }
    return result;
}

const ProjectSheet& ProjectSheet::situation(int index) const
{
    if (m_situations.empty()) {
        for (const Data::ProjectSituation& entry : m_project.situations) {
            m_situations.emplace_back(ProjectScript::inSituation(m_project, entry), m_outside);
            m_situations.back().m_nested = true;
        }
        // The months are the ones of the script, with no change of a situation.
        Data::Project script = m_project;
        ProjectScript::parse(script);
        const ProjectSheet whole(script, m_outside);
        const int end = static_cast<int>(whole.outlookEnd().number);
        double start = whole.firstEvent().number;
        for (const ProjectSheet& sheet : m_situations) {
            if (const Value first = sheet.firstEvent(); first.ok()) {
                start = std::min(start, first.number);
            }
        }
        for (ProjectSheet& sheet : m_situations) {
            sheet.m_start = static_cast<int>(start);
            sheet.m_end = end;
        }
    }
    return m_situations.at(static_cast<std::size_t>(index));
}

QString ProjectSheet::atKey() const { return m_at < 0 ? QString() : QStringLiteral("@%1").arg(m_at); }

ProjectSheet::Value ProjectSheet::lineAt(int id, int month) const
{
    const int before = std::exchange(m_at, month);
    const Value value = line(id);
    m_at = before;
    return value;
}

// "outlook.savings" or "Rent.savings". The error is null when it is something else.
ProjectSheet::Value ProjectSheet::outlookReference(const QString& typed) const
{
    const qsizetype dot = typed.lastIndexOf(QLatin1Char('.'));
    const QString owner = normalized(QStringView(typed).first(dot));
    const auto wanted = keyOf(kOutlookFields, normalized(QStringView(typed).sliced(dot + 1)));
    const Value nothing{0, QString()};
    if (!wanted) {
        return nothing;
    }
    const auto found = std::find_if(m_project.situations.cbegin(), m_project.situations.cend(),
                                    [&owner](const Data::ProjectSituation& entry) { return normalized(entry.name) == owner; });
    const bool own = owner == u"outlook" || owner == u"bilan";
    if (!own && found == m_project.situations.cend()) {
        return nothing;
    }
    const auto known = [](Value value) {
        value.error = value.error.isNull() ? QStringLiteral("") : value.error;
        return value;
    };
    if (!m_project.outlook.exists()) {
        return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "\"%1\" needs an outlook in the script.")).arg(typed));
    }
    if (!own && m_nested) {
        return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "A cost cannot use the result of a situation.")));
    }
    // once() finds a cost that uses its own outlook.
    return known(once(QStringLiteral("outlook/%1").arg(typed) + atKey(), typed, [&]() -> Value {
        if (own && m_running.contains(kRunning)) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "The formula uses itself, through \"%1\".")).arg(typed));
        }
        const Outlook outlook = own ? this->outlook() : situation(static_cast<int>(found - m_project.situations.cbegin())).outlook();
        if (!outlook.error.isEmpty() || outlook.months.isEmpty()) {
            return failure(outlook.error.isEmpty() ? unknownName(typed) : outlook.error);
        }
        const qsizetype last = outlook.months.size() - 1;
        const Wealth& at = outlook.months.at(m_at < 0 ? last : std::clamp<qsizetype>(m_at - outlook.start, 0, last));
        switch (*wanted) {
        case OutlookField::Savings: return {at.savings, {}};
        case OutlookField::Goods: return {at.goods, {}};
        case OutlookField::Debt: return {at.debt, {}};
        case OutlookField::NetWorth: return {at.net(), {}};
        case OutlookField::Paid: return {at.paid, {}};
        case OutlookField::Cost: return {at.cost, {}};
        case OutlookField::PutAside: return {at.saved, {}};
        case OutlookField::Gains: break;
        }
        return {at.gains, {}};
    }));
}

ProjectSheet::Outlook ProjectSheet::outlook() const
{
    Outlook result;
    if (!m_project.outlook.exists()) {
        return result;
    }
    if (m_outlook) {
        return *m_outlook;
    }
    // With the months of the other situations.
    if (!m_nested && m_project.situation != 0) {
        for (int index = 0; index < m_project.situations.size(); ++index) {
            if (m_project.situations.at(index).id == m_project.situation) {
                return situation(index).outlook();
            }
        }
    }
    const int at = std::exchange(m_at, -1);
    m_running.insert(kRunning);
    m_outlook = computeOutlook();
    m_running.remove(kRunning);
    m_at = at;
    return *m_outlook;
}

ProjectSheet::Outlook ProjectSheet::computeOutlook() const
{
    Outlook result;
    // order() is empty when a date has an error.
    for (int step = 1; step <= m_project.events.size(); ++step) {
        if (const Value value = month(step); !value.ok()) {
            result.error = value.error;
            return result;
        }
    }
    const Value end = outlookEnd();
    result.error = end.ok() ? follow(static_cast<int>(end.number), 0, &result).error : end.error;
    if (!result.error.isEmpty()) {
        result.months.clear();
    }
    return result;
}

ProjectSheet::Value ProjectSheet::field(const LoanValue& loan, LoanField field, const Data::ProjectLoan& entry) const
{
    if (!loan.ok()) {
        return failure(loan.error);
    }
    switch (field) {
    case LoanField::Amount: return {loan.loan.amount, {}};
    case LoanField::Rate: return {loan.loan.rate, {}};
    case LoanField::Months: return {static_cast<double>(loan.loan.months), {}};
    case LoanField::Payment: return {loan.loan.payment, {}};
    case LoanField::Interest: return {loan.loan.totalInterest, {}};
    case LoanField::Insurance: return {loan.loan.totalInsurance, {}};
    case LoanField::Fees: return {loan.fees, {}};
    case LoanField::Cost: return {loan.cost, {}};
    case LoanField::LeftToPay: {
        const int sale = otherSide(entry.step);
        if (sale == 0) {
            return {loan.loan.amount, {}};
        }
        const Value kept = eventField(entry.step, EventField::MonthsKept);
        return kept.ok() ? Value{loan.loan.balanceAfter(static_cast<int>(kept.number)), {}} : kept;
    }
    }
    return {};
}

ProjectSheet::Value ProjectSheet::reference(const Node& node) const
{
    const QString& name = node.normalized;
    if (name.startsWith(QLatin1Char('#'))) {
        const auto figure = keyOf(kFigures, name.sliced(1).trimmed());
        if (!figure) {
            return failure(unknownName(node.text));
        }
        using Data::ProjectSection;
        // The purchase of the formula, or the first one.
        const int here = m_step > 0 && !m_project.events.at(m_step - 1).sale ? m_step : purchase(1);
        switch (*figure) {
        case Figure::TotalCosts: return total(ProjectSection::Cost, here);
        case Figure::TotalCosts2: return total(ProjectSection::Cost, purchase(2));
        case Figure::TotalFunding: return total(ProjectSection::Funding, here);
        case Figure::TotalFunding2: return total(ProjectSection::Funding, purchase(2));
        case Figure::MonthlyIncome: return {m_outside.monthlyIncome, {}};
        case Figure::MonthlySpending:
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "The app does not follow your spending: write the amount in place of “%1”.")).arg(node.text));
        case Figure::NetWorth: return {m_outside.netWorth, {}};
        case Figure::SavingsToday: return savingsAt(0);
        case Figure::SavingsAtDate: return here > 0 ? available(here) : savingsAt(0);
        case Figure::AverageReturn: return {m_outside.averageReturn, {}};
        }
    }
    if (name.startsWith(QLatin1Char('@'))) {
        const auto found = m_outside.accounts.constFind(name.sliced(1).trimmed());
        return found == m_outside.accounts.cend() ? failure(unknownName(node.text)) : Value{*found, {}};
    }
    // A line of the same event, then of no event, then the only one with this name.
    // A name can be there again in each period: the lines with no period first.
    const QList<int> lines = m_lineNames.values(name);
    for (const int step : {m_step, 0}) {
        QVector<int> same;
        for (const int index : lines) {
            const Data::ProjectLine& entry = m_project.lines.at(index);
            if (entry.step == step && entry.part == 0) {
                return line(entry.id);
            }
            if (entry.step == step) {
                same.append(entry.id);
            }
        }
        if (same.size() == 1) {
            return line(same.first());
        }
        if (!same.isEmpty()) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "Several lines have the name \"%1\". Give them other names to use them.")).arg(node.text));
        }
    }
    if (lines.size() == 1) {
        return line(m_project.lines.at(lines.first()).id);
    }
    if (lines.size() > 1) {
        const Data::ProjectLine& entry = m_project.lines.at(lines.last());
        return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "Several lines have the name \"%1\". Write which one: [%2.%1]."))
                           .arg(node.text, m_project.events.at(entry.step - 1).name));
    }
    if (const auto found = m_loanNames.constFind(name); found != m_loanNames.cend()) {
        const Data::ProjectLoan& entry = m_project.loans.at(*found);
        return field(solved(entry.id), LoanField::Amount, entry);
    }
    if (const qsizetype dot = name.lastIndexOf(QLatin1Char('.')); dot > 0) {
        const auto found = m_loanNames.constFind(name.first(dot).trimmed());
        const auto wanted = keyOf(kLoanFields, name.sliced(dot + 1).trimmed());
        if (found != m_loanNames.cend() && wanted) {
            const Data::ProjectLoan& entry = m_project.loans.at(*found);
            return field(*wanted == LoanField::Cost || *wanted == LoanField::Fees ? loan(entry.id) : solved(entry.id), *wanted, entry);
        }
        if (const Value value = outlookReference(node.text); !value.error.isNull()) {
            return value;
        }
        if (const Value value = eventReference(node.text); !value.error.isNull()) {
            return value;
        }
    }
    return failure(unknownName(node.text));
}

const Data::ProjectLoan* ProjectSheet::loanNamed(const Node& node) const
{
    if (node.kind != Node::Kind::Reference) {
        return nullptr;
    }
    const auto found = m_loanNames.constFind(node.normalized);
    return found == m_loanNames.cend() ? nullptr : &m_project.loans.at(*found);
}

ProjectSheet::Value ProjectSheet::runBinary(const Node& node) const
{
    const Value left = run(*node.parts.at(0));
    if (!left.ok()) {
        return left;
    }
    const Value right = run(*node.parts.at(1));
    if (!right.ok()) {
        return right;
    }
    const double a = left.number;
    const double b = right.number;
    const QString& sign = node.text;
    const auto truth = [](bool value) { return Value{value ? 1.0 : 0.0, {}}; };
    if (sign == u"+") { return {a + b, {}}; }
    if (sign == u"-" || sign == u"\u2212") { return {a - b, {}}; }
    if (sign == u"*" || sign == u"\u00d7") { return {a * b, {}}; }
    if (sign == u"/" || sign == u"\u00f7") {
        // Also inside a larger formula: 1 / (1 / 0) is not 0.
        return b == 0 ? Value{std::nan(""), {}} : Value{a / b, {}};
    }
    if (sign == u"<") { return truth(a < b); }
    if (sign == u">") { return truth(a > b); }
    if (sign == u"<=") { return truth(a <= b); }
    if (sign == u">=") { return truth(a >= b); }
    const bool same = std::abs(a - b) < kEqual;
    return truth(sign == u"=" ? same : !same);
}

ProjectSheet::Value ProjectSheet::runFunction(const Node& node) const
{
    const auto needs = [&node](qsizetype count) {
        return node.parts.size() == count
            ? QString()
            : text(QT_TRANSLATE_NOOP("ProjectSheet", "%1 needs %2 values, with \";\" between them.")).arg(node.text).arg(count);
    };
    if (node.function == Function::If) {
        if (const QString error = needs(3); !error.isEmpty()) {
            return failure(error);
        }
        const Value test = run(*node.parts.at(0));
        return test.ok() ? run(*node.parts.at(test.number != 0 ? 1 : 2)) : test;
    }

    if (node.function == Function::Interest || node.function == Function::Insurance || node.function == Function::Remaining) {
        if (const QString error = needs(2); !error.isEmpty()) {
            return failure(error);
        }
        const Data::ProjectLoan* entry = loanNamed(*node.parts.at(0));
        if (entry == nullptr) {
            return failure(text(QT_TRANSLATE_NOOP("ProjectSheet", "The first value of %1 is a loan, for example [Loan 1].")).arg(node.text));
        }
        const LoanValue value = solved(entry->id);
        if (!value.ok()) {
            return failure(value.error);
        }
        const Value months = run(*node.parts.at(1));
        if (!months.ok() || !std::isfinite(months.number)) {
            return months;
        }
        const auto month = static_cast<int>(std::lround(std::clamp(months.number, 0.0, static_cast<double>(value.loan.months))));
        switch (node.function) {
        case Function::Interest: return {value.loan.interestAfter(month), {}};
        case Function::Insurance: return {value.loan.insuranceAfter(month), {}};
        default: return {value.loan.balanceAfter(month), {}};
        }
    }

    if (node.function == Function::At) {
        if (const QString error = needs(2); !error.isEmpty()) {
            return failure(error);
        }
        const Value month = run(*node.parts.at(1));
        if (!month.ok() || !std::isfinite(month.number)) {
            return month;
        }
        const int before = std::exchange(m_at, static_cast<int>(std::lround(std::clamp(month.number, 0.0, static_cast<double>(LoanCalc::kMaxMonths)))));
        const Value value = run(*node.parts.at(0));
        m_at = before;
        return value;
    }

    QVector<double> values;
    for (const NodePtr& part : node.parts) {
        const Value value = run(*part);
        if (!value.ok()) {
            return value;
        }
        // std::min() and std::max() can lose a NaN.
        if (!std::isfinite(value.number)) {
            return value;
        }
        values.append(value.number);
    }
    switch (node.function) {
    case Function::Min:
    case Function::Max:
        if (values.isEmpty()) {
            return failure(needs(1));
        }
        return {node.function == Function::Min ? *std::min_element(values.cbegin(), values.cend())
                                               : *std::max_element(values.cbegin(), values.cend()), {}};
    case Function::Sum: {
        double sum = 0;
        for (const double value : std::as_const(values)) {
            sum += value;
        }
        return {sum, {}};
    }
    case Function::Round:
        if (const QString error = needs(1); !error.isEmpty()) {
            return failure(error);
        }
        return {std::round(values.at(0)), {}};
    case Function::Growth:
        if (const QString error = needs(3); !error.isEmpty()) {
            return failure(error);
        }
        return {values.at(0) * std::pow(1.0 + values.at(1), values.at(2) / LoanCalc::kMonthsPerYear), {}};
    case Function::Payment: {
        if (const QString error = needs(3); !error.isEmpty()) {
            return failure(error);
        }
        LoanCalc::Terms terms;
        terms.amount = values.at(0);
        terms.rate = values.at(1);
        terms.months = values.at(2);
        const LoanCalc::Loan solved = LoanCalc::solve(terms);
        return solved.problem == LoanCalc::Problem::None ? Value{solved.payment, {}} : failure(problemText(solved.problem));
    }
    default: break;
    }
    return {};
}

ProjectSheet::Value ProjectSheet::run(const Node& node) const
{
    switch (node.kind) {
    case Node::Kind::Error: return failure(node.text);
    case Node::Kind::Number: return {node.number, {}};
    case Node::Kind::Reference: return reference(node);
    case Node::Kind::Binary: return runBinary(node);
    case Node::Kind::Call: return runFunction(node);
    case Node::Kind::Percent:
    case Node::Kind::Minus: {
        Value value = run(*node.parts.at(0));
        value.number = node.kind == Node::Kind::Minus ? -value.number : value.number / kPercent;
        return value;
    }
    }
    return {};
}
