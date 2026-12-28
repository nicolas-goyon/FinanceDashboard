#include "ProjectUpgrade.h"

#include "calc/ProjectScript.h"
#include "calc/ProjectSheet.h"
#include "models/Project.h"

#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <optional>
#include <utility>

using Data::ProjectSection;
using Data::ProjectUnit;

namespace ProjectUpgrade {

namespace {

constexpr int kFirst = 1; // the steps of before

QRegularExpressionMatch match(const QString& pattern, const QString& formula)
{
    const QRegularExpression expression(QRegularExpression::anchoredPattern(pattern),
                                        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return expression.match(formula.simplified());
}

bool same(const QString& a, const QString& b) { return ProjectSheet::normalized(a) == ProjectSheet::normalized(b); }

ProjectUnit unitOf(const QString& text)
{
    if (text == QLatin1String("percent")) { return ProjectUnit::Percent; }
    if (text == QLatin1String("months")) { return ProjectUnit::Months; }
    return text == QLatin1String("number") ? ProjectUnit::Number : ProjectUnit::Money;
}

// "Price of the house" is the price of "House".
QString boughtThing(const QString& line, const QString& otherwise)
{
    const auto found = match(QStringLiteral("(?:price of (?:the )?|prix (?:du |de la |de l['\u2019]|des |de |d['\u2019]))(.+)"), line);
    QString name = found.hasMatch() ? found.captured(1) : otherwise;
    name[0] = name.at(0).toUpper();
    return name;
}

class Converter
{
public:
    explicit Converter(const OldProject& old)
        : m_old(old)
    {}

    QString run()
    {
        cleanNames();
        m_new.name = m_old.name;
        const QString price = firstCost(kFirst);
        const QString price2 = firstCost(kFirst + 1);
        const bool two = !price2.isEmpty()
            || std::any_of(m_old.loans.cbegin(), m_old.loans.cend(), [](const OldLoan& loan) { return loan.step > kFirst; })
            || std::any_of(m_old.lines.cbegin(), m_old.lines.cend(),
                           [](const OldLine& line) { return line.step > kFirst && line.section == QLatin1String("funding"); });

        Data::ProjectEvent first;
        first.name = boughtThing(price, m_old.name);
        first.date = m_old.date;
        m_new.events.append(first);

        const auto holding = std::find_if(m_old.lines.cbegin(), m_old.lines.cend(), [](const OldLine& line) { return line.holding; });
        m_holding = holding == m_old.lines.cend() ? QString() : holding->name;
        if (two && !m_holding.isEmpty() && findSale()) {
            Data::ProjectEvent sale;
            sale.sale = true;
            sale.name = first.name;
            sale.after = first.name;
            sale.delay = QStringLiteral("[%1]").arg(m_holding);
            m_new.events.append(sale);
            m_sale = static_cast<int>(m_new.events.size());
        }
        if (two) {
            Data::ProjectEvent second;
            second.name = boughtThing(price2, m_old.name + QStringLiteral(" 2"));
            if (same(second.name, first.name)) {
                second.name += QStringLiteral(" 2");
            }
            second.after = first.name;
            second.delay = m_holding.isEmpty() ? QStringLiteral("0") : QStringLiteral("[%1]").arg(m_holding);
            m_new.events.append(second);
            m_second = static_cast<int>(m_new.events.size());
        }
        if (m_sale > 0) { // the price first
            for (const QString& name : {m_resale, m_agency, m_penalty}) {
                add(*lineNamed(name), ProjectSection::Sale, m_sale);
            }
        }
        for (const OldLine& line : std::as_const(m_old.lines)) {
            convert(line);
        }
        for (const OldLoan& loan : std::as_const(m_old.loans)) {
            convert(loan);
        }
        return ProjectScript::write(m_new);
    }

private:
    // The script gives a meaning to some characters of the old names.
    void cleanNames()
    {
        const auto clean = [this](QString& name) {
            const QString from = name;
            name = ProjectScript::cleanName(name);
            if (name.isEmpty()) {
                name = QStringLiteral("?");
            }
            if (name == from) {
                return;
            }
            for (OldLine& line : m_old.lines) {
                line.formula = ProjectSheet::renamed(line.formula, from, name);
            }
            for (OldLoan& loan : m_old.loans) {
                for (QString* field : {&loan.amount, &loan.rate, &loan.insurance, &loan.months, &loan.payment, &loan.fees, &loan.maxPayment}) {
                    *field = ProjectSheet::renamed(*field, from, name);
                }
            }
        };
        for (OldLine& line : m_old.lines) {
            clean(line.name);
        }
        for (OldLoan& loan : m_old.loans) {
            clean(loan.name);
        }
        m_old.name = ProjectScript::cleanName(m_old.name);
        if (m_old.name.isEmpty()) {
            m_old.name = QStringLiteral("?");
        }
    }

    [[nodiscard]] QString firstCost(int step) const
    {
        const auto found = std::find_if(m_old.lines.cbegin(), m_old.lines.cend(), [step](const OldLine& line) {
            return line.section == QLatin1String("cost") && line.step == step;
        });
        return found == m_old.lines.cend() ? QString() : found->name;
    }
    [[nodiscard]] const OldLine* lineNamed(const QString& name) const
    {
        const auto found = std::find_if(m_old.lines.cbegin(), m_old.lines.cend(), [&name](const OldLine& line) { return same(line.name, name); });
        return found == m_old.lines.cend() ? nullptr : &*found;
    }

    // The money back of the first purchase: [resale] - [agency] - [left] - [penalty].
    bool findSale()
    {
        for (const OldLine& line : std::as_const(m_old.lines)) {
            if (line.section != QLatin1String("funding") || line.step <= kFirst) {
                continue;
            }
            const auto found = match(QStringLiteral("\\[([^\\]]+)\\] - \\[([^\\]]+)\\] - \\[([^\\]]+)\\] - \\[([^\\]]+)\\]"), line.formula);
            const OldLine* left = found.hasMatch() ? lineNamed(found.captured(3)) : nullptr;
            if (left != nullptr && lineNamed(found.captured(1)) != nullptr && lineNamed(found.captured(2)) != nullptr
                && lineNamed(found.captured(4)) != nullptr // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
                && match(QStringLiteral("(?:remaining|capital_restant)\\(\\[[^\\]]+\\]; \\[%1\\]\\)").arg(QRegularExpression::escape(m_holding)),
                         left->formula).hasMatch()) {
                m_resale = found.captured(1);
                m_agency = found.captured(2);
                m_penalty = found.captured(4); // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
                m_back = line.name;
                return true;
            }
        }
        return false;
    }

    void add(const OldLine& line, ProjectSection section, int step, const QString& formula = {})
    {
        m_new.lines.append({-1, section, step, line.name, formula.isEmpty() ? line.formula : formula, unitOf(line.unit)});
    }

    [[nodiscard]] bool isUsed(const QString& name) const
    {
        const QString reference = QStringLiteral("[%1]").arg(ProjectSheet::normalized(name));
        const auto uses = [&reference](const QString& formula) { return ProjectSheet::normalized(formula).contains(reference); };
        return std::any_of(m_old.lines.cbegin(), m_old.lines.cend(), [&uses](const OldLine& line) { return uses(line.formula); })
            || std::any_of(m_old.loans.cbegin(), m_old.loans.cend(), [&uses](const OldLoan& loan) {
                   return uses(loan.amount) || uses(loan.rate) || uses(loan.insurance) || uses(loan.months) || uses(loan.payment)
                       || uses(loan.fees) || uses(loan.maxPayment);
               });
    }

    // True for a part of the cost of buying that ProjectSheet::comparison() has.
    [[nodiscard]] bool isCounted(const OldLine& line) const
    {
        const QString& formula = line.formula;
        if (const auto cost = match(QStringLiteral("\\[([^\\]]+)\\]"), formula); cost.hasMatch()) {
            const OldLine* other = lineNamed(cost.captured(1));
            if (other != nullptr) {
                return other->section == QLatin1String("cost") && other->step == kFirst;
            }
        }
        if (const auto loss = match(QStringLiteral("\\[([^\\]]+)\\] - \\[([^\\]]+)\\]"), formula); loss.hasMatch()) {
            return same(loss.captured(1), firstCost(kFirst)) && same(loss.captured(2), m_resale);
        }
        return match(QStringLiteral("\\[[^\\]]+\\.(?:fees|frais)\\]"), formula).hasMatch()
            || match(QStringLiteral("(?:interest|interets|insurance|assurance)\\(\\[[^\\]]+\\]; \\[[^\\]]+\\]\\)"), formula).hasMatch()
            || match(QStringLiteral("(?:growth|evolution)\\((\\[[^\\]]+\\]); [^;]+; \\[[^\\]]+\\]\\) - \\1"), formula).hasMatch();
    }

    // The part of a formula before "* [months before the resale]".
    [[nodiscard]] std::optional<QString> timesHolding(const QString& formula, const QString& after) const
    {
        const auto found = match(QStringLiteral("(\\[[^\\]]+\\]) \\* \\[%1\\]").arg(QRegularExpression::escape(m_holding)) + after, formula);
        return found.hasMatch() ? std::optional(found.captured(1)) : std::nullopt;
    }

    void convert(const OldLine& line)
    {
        if (m_sale > 0 && (same(line.name, m_resale) || same(line.name, m_agency) || same(line.name, m_penalty) || same(line.name, m_back))) {
            return; // in the sale
        }
        const int step = line.step > kFirst && m_second > 0 ? m_second : kFirst;
        if (line.section == QLatin1String("cost")) {
            add(line, ProjectSection::Cost, step);
        } else if (line.section == QLatin1String("funding")) {
            add(line, ProjectSection::Funding, step);
        } else if (line.section == QLatin1String("assumption")) {
            add(line, ProjectSection::Assumption, 0);
        } else if (m_sale == 0 || (line.section != QLatin1String("buy") && line.section != QLatin1String("rent"))) {
            add(line, ProjectSection::Result, 0);
        } else if (line.section == QLatin1String("rent")) {
            m_new.alternative = QLocale().language() == QLocale::French ? QStringLiteral("Louer") : QStringLiteral("Rent");
            add(line, ProjectSection::Alternative, 0,
                timesHolding(line.formula, {}).value_or(QStringLiteral("(%1) / [%2]").arg(line.formula, m_holding)));
        } else if (isUsed(line.name)) {
            add(line, ProjectSection::Result, 0);
        } else if (!isCounted(line)) {
            if (const auto yearly = timesHolding(line.formula, QStringLiteral(" / 12"))) {
                add(line, ProjectSection::Yearly, kFirst, *yearly);
            } else {
                add(line, ProjectSection::Monthly, kFirst,
                    timesHolding(line.formula, {}).value_or(QStringLiteral("(%1) / [%2]").arg(line.formula, m_holding)));
            }
        }
    }

    void convert(const OldLoan& loan)
    {
        const auto orZero = [](const QString& formula) { return formula.trimmed().isEmpty() ? QStringLiteral("0") : formula; };
        Data::ProjectLoan entry;
        entry.step = loan.step > kFirst && m_second > 0 ? m_second : kFirst;
        entry.name = loan.name;
        entry.insurance = loan.insurance;
        entry.fees = loan.fees;
        entry.maxPayment = loan.maxPayment;
        entry.latestEnd = loan.latestEnd;
        const bool findsPayment = loan.unknown == QLatin1String("payment");
        if (loan.unknown != QLatin1String("rate")) { entry.rate = orZero(loan.rate); }
        if (loan.unknown != QLatin1String("duration")) { entry.months = orZero(loan.months); }
        if (!findsPayment) { entry.payment = orZero(loan.payment); }
        if (loan.unknown != QLatin1String("amount")) {
            entry.amount = orZero(loan.amount);
            makeAutomatic(loan, entry);
        }
        if (ProjectSheet::isPlainNumber(entry.months)) {
            entry.months += QLocale().language() == QLocale::French ? QStringLiteral(" mois") : QStringLiteral(" months");
        }
        m_new.loans.append(entry);
    }

    // "costs - funding - own money", with the fees in the loan or not.
    void makeAutomatic(const OldLoan& loan, Data::ProjectLoan& entry) const
    {
        const auto found = match(QStringLiteral("\\(?\\[#(?:total costs|total des coûts)( 2)?\\] - \\[#(?:total funding|total du financement)( 2)?\\]"
                                                "(?: - (\\[[^\\]]+\\]))?\\)?(?: / \\(1 - (\\[[^\\]]+\\])\\))?"), loan.amount);
        const bool alone = std::count_if(m_old.loans.cbegin(), m_old.loans.cend(),
                                         [&loan](const OldLoan& other) { return other.step == loan.step; }) == 1;
        const bool second = loan.step > kFirst && m_second > 0;
        if (!found.hasMatch() || !alone || found.captured(1).isEmpty() == second || found.captured(2).isEmpty() == second) {
            return;
        }
        const QString share = found.captured(4); // NOLINT(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
        const auto fees = match(QStringLiteral("(\\[[^\\]]+\\]) \\* \\[([^\\]]+)\\.(?:amount|montant)\\]"), loan.fees);
        const bool noFees = loan.fees.trimmed().isEmpty() || loan.fees.trimmed() == QLatin1String("0");
        if (share.isEmpty() ? !noFees : (!fees.hasMatch() || !same(fees.captured(1), share) || !same(fees.captured(2), loan.name))) {
            return;
        }
        entry.amount.clear();
        entry.fees = share;
        entry.own = found.captured(3);
        if (second) {
            // The loan used the money back of the sale, and nothing more.
            const QString sale = QStringLiteral("[%1.%2]").arg(m_new.events.first().name,
                                                               QLocale().language() == QLocale::French ? QStringLiteral("vente") : QStringLiteral("sale"));
            entry.own = m_sale == 0 ? (entry.own.isEmpty() ? QStringLiteral("0") : entry.own)
                                    : (entry.own.isEmpty() ? sale : entry.own + QStringLiteral(" + ") + sale);
        } else if (entry.own.isEmpty()) {
            entry.own = QStringLiteral("0");
        }
    }

    OldProject m_old;
    Data::Project m_new;
    QString m_holding;
    QString m_resale;
    QString m_agency;
    QString m_penalty;
    QString m_back;
    int m_sale = 0;
    int m_second = 0;
};

} // namespace

QString scriptOf(const OldProject& old)
{
    return Converter(old).run();
}

} // namespace ProjectUpgrade
