#include "ProjectSheet.h"

#include "utils/Money.h"

#include <QCoreApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace {

constexpr double kPercent = 100.0;
constexpr double kEqual = 1e-9;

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
constexpr std::array<Name<Function>, 10> kFunctions = {{
    {Function::Min, "MIN", "MIN"},
    {Function::Max, "MAX", "MAX"},
    {Function::Sum, "SUM", "SOMME"},
    {Function::If, "IF", "SI"},
    {Function::Round, "ROUND", "ARRONDI"},
    {Function::Growth, "GROWTH", "EVOLUTION"},
    {Function::Payment, "PAYMENT", "MENSUALITE"},
    {Function::Interest, "INTEREST", "INTERETS"},
    {Function::Insurance, "INSURANCE", "ASSURANCE"},
    {Function::Remaining, "REMAINING", "CAPITAL_RESTANT"},
}};
constexpr std::array<Name<LoanField>, 8> kLoanFields = {{
    {LoanField::Amount, "amount", "montant"},
    {LoanField::Rate, "rate", "taux"},
    {LoanField::Months, "months", "durée"},
    {LoanField::Payment, "payment", "mensualité"},
    {LoanField::Interest, "interest", "intérêts"},
    {LoanField::Insurance, "insurance", "assurance"},
    {LoanField::Fees, "fees", "frais"},
    {LoanField::Cost, "cost", "coût"},
}};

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

void ProjectSheet::clearOverrides()
{
    m_overrides.clear();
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

ProjectSheet::Value ProjectSheet::evaluate(const QString& formula) const
{
    const Value value = run(*parsed(formula));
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
    return once(QStringLiteral("line%1").arg(id), found->name, [this, id, found]() {
        Value value = m_overrides.contains(id) ? Value{m_overrides.value(id), {}} : evaluate(found->formula);
        if (value.ok() && found->unit == Data::ProjectUnit::Money) {
            value.number = Money::roundToCents(value.number);
        }
        return value;
    });
}

ProjectSheet::Value ProjectSheet::total(Data::ProjectSection section, int step) const
{
    const QString key = QStringLiteral("total%1/%2").arg(static_cast<int>(section)).arg(step);
    const QString label = section == Data::ProjectSection::Funding
        ? nameOf(step == 1 ? Figure::TotalFunding : Figure::TotalFunding2)
        : nameOf(step == 1 ? Figure::TotalCosts : Figure::TotalCosts2);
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
    return once(QStringLiteral("cell%1/%2").arg(loanId).arg(formula), label, [this, &formula]() { return evaluate(formula); });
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
            const Value value = cell(id, field.formula);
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
    const Value fees = cell(id, found->fees);
    result.error = fees.error;
    result.fees = fees.number;
    result.cost = result.loan.totalInterest + result.loan.totalInsurance + result.fees;
    return result;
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

ProjectSheet::Value ProjectSheet::field(const LoanValue& loan, LoanField field)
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
        switch (*figure) {
        case Figure::TotalCosts: return total(ProjectSection::Cost, 1);
        case Figure::TotalCosts2: return total(ProjectSection::Cost, 2);
        case Figure::TotalFunding: return total(ProjectSection::Funding, 1);
        case Figure::TotalFunding2: return total(ProjectSection::Funding, 2);
        case Figure::MonthlyIncome: return {m_outside.monthlyIncome, {}};
        case Figure::MonthlySpending: return {m_outside.monthlySpending, {}};
        case Figure::NetWorth: return {m_outside.netWorth, {}};
        case Figure::SavingsToday: return {m_outside.savingsToday, {}};
        case Figure::SavingsAtDate: return {m_outside.savingsAtDate, {}};
        case Figure::AverageReturn: return {m_outside.averageReturn, {}};
        }
    }
    if (name.startsWith(QLatin1Char('@'))) {
        const auto found = m_outside.accounts.constFind(name.sliced(1).trimmed());
        return found == m_outside.accounts.cend() ? failure(unknownName(node.text)) : Value{*found, {}};
    }
    if (const auto found = m_lineNames.constFind(name); found != m_lineNames.cend()) {
        return line(m_project.lines.at(*found).id);
    }
    if (const auto found = m_loanNames.constFind(name); found != m_loanNames.cend()) {
        return field(solved(m_project.loans.at(*found).id), LoanField::Amount);
    }
    if (const qsizetype dot = name.lastIndexOf(QLatin1Char('.')); dot > 0) {
        const auto found = m_loanNames.constFind(name.first(dot).trimmed());
        const auto wanted = keyOf(kLoanFields, name.sliced(dot + 1).trimmed());
        if (found != m_loanNames.cend() && wanted) {
            const Data::ProjectLoan& entry = m_project.loans.at(*found);
            if (*wanted == LoanField::Fees) {
                return cell(entry.id, entry.fees);
            }
            return field(*wanted == LoanField::Cost ? loan(entry.id) : solved(entry.id), *wanted);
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
