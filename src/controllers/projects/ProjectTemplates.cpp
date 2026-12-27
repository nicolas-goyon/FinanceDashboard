#include "ProjectTemplates.h"

#include "calc/ProjectSheet.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include <QVector>

namespace {

using Data::ProjectSection;
using Data::ProjectStyle;
using Data::ProjectUnit;
using Figure = ProjectSheet::Figure;
using Function = ProjectSheet::Function;
using LoanField = ProjectSheet::LoanField;

QString text(const char* source)
{
    return QCoreApplication::translate("ProjectTemplates", source);
}

// In a formula of this file, {key} is a line or a loan of the template,
// {loan.payment} a field of a loan, {#costs} a figure and {GROWTH} a function.
// localized() writes them with the names of the language of the app.
struct Line {
    const char* key;
    ProjectSection section;
    const char* name;
    const char* formula;
    ProjectUnit unit = ProjectUnit::Money;
    int step = 1;
    bool holding = false;
};
struct Loan {
    const char* key;
    const char* name;
    const char* amount;
    const char* rate;
    const char* insurance;
    const char* months;
    const char* fees;
    const char* maxPayment;
    int step = 1;
};
struct Template {
    const char* name;
    int monthsAhead;
    QVector<Line> lines;
    QVector<Loan> loans;
};

const QHash<QString, Figure>& figures()
{
    static const QHash<QString, Figure> names = {
        {QStringLiteral("costs"), Figure::TotalCosts}, {QStringLiteral("costs2"), Figure::TotalCosts2},
        {QStringLiteral("funding"), Figure::TotalFunding}, {QStringLiteral("funding2"), Figure::TotalFunding2},
        {QStringLiteral("income"), Figure::MonthlyIncome}, {QStringLiteral("savings"), Figure::SavingsAtDate},
        {QStringLiteral("return"), Figure::AverageReturn},
    };
    return names;
}

const QHash<QString, Function>& functions()
{
    static const QHash<QString, Function> names = {
        {QStringLiteral("MIN"), Function::Min}, {QStringLiteral("IF"), Function::If},
        {QStringLiteral("GROWTH"), Function::Growth}, {QStringLiteral("INTEREST"), Function::Interest},
        {QStringLiteral("INSURANCE"), Function::Insurance}, {QStringLiteral("REMAINING"), Function::Remaining},
    };
    return names;
}

const QHash<QString, LoanField>& loanFields()
{
    static const QHash<QString, LoanField> names = {
        {QStringLiteral("amount"), LoanField::Amount}, {QStringLiteral("rate"), LoanField::Rate},
        {QStringLiteral("payment"), LoanField::Payment}, {QStringLiteral("fees"), LoanField::Fees},
        {QStringLiteral("cost"), LoanField::Cost},
    };
    return names;
}

QString localized(const char* formula, const QHash<QString, QString>& names)
{
    static const QRegularExpression places(QStringLiteral("\\{([^}]*)\\}"));
    const QString source = QString::fromUtf8(formula);
    QString result;
    qsizetype last = 0;
    auto matches = places.globalMatch(source);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const QString key = match.captured(1);
        const qsizetype dot = key.indexOf(QLatin1Char('.'));
        result += QStringView(source).sliced(last, match.capturedStart() - last);
        if (key.startsWith(QLatin1Char('#'))) {
            result += QStringLiteral("[#%1]").arg(ProjectSheet::nameOf(figures().value(key.sliced(1))));
        } else if (functions().contains(key)) {
            result += ProjectSheet::nameOf(functions().value(key));
        } else if (dot > 0) {
            result += QStringLiteral("[%1.%2]").arg(names.value(key.first(dot)),
                                                    ProjectSheet::nameOf(loanFields().value(key.sliced(dot + 1))));
        } else {
            result += QStringLiteral("[%1]").arg(names.value(key));
        }
        last = match.capturedEnd();
    }
    return result + source.sliced(last);
}

constexpr auto kLoanAmount = "({#costs} - {#funding} - {own}) / (1 - {loanFees})";
constexpr auto kLoanAmount2 = "({#costs2} - {#funding2}) / (1 - {loanFees})";
constexpr auto kMaxPayment = "35 % * {#income}";

Template generic()
{
    return {QT_TRANSLATE_NOOP("ProjectTemplates", "My project"), 12, {
        {"first", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "First cost"), "1 000"},
        {"margin", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Unexpected costs"), "10 % * {first}"},
    }, {}};
}

Template small()
{
    return {QT_TRANSLATE_NOOP("ProjectTemplates", "New car"), 9, {
        {"own", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Own money"), "{#savings}"},
        {"kept", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Time you keep it"), "60", ProjectUnit::Months},
        {"loss", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Loss of value a year"), "15 %", ProjectUnit::Percent},
        {"running", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Insurance and maintenance a month"), "130"},
        {"price", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Price of the car"), "21 000"},
        {"card", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Registration"), "320"},
        {"extras", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Equipment"), "400"},
        {"tradeIn", ProjectSection::Funding, QT_TRANSLATE_NOOP("ProjectTemplates", "Trade-in of the old one"), "2 500"},
        {"resale", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Value at the resale"),
         "{GROWTH}({price}; -{loss}; {kept})"},
        {"monthly", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Real cost a month"),
         "({#costs} + {loan.cost} - {resale}) / {kept} + {running}"},
    }, {
        {"loan", QT_TRANSLATE_NOOP("ProjectTemplates", "Car loan"), "{#costs} - {#funding} - {own}", "5 %", "0 %", "48", "0", "350"},
    }};
}

Template large()
{
    return {QT_TRANSLATE_NOOP("ProjectTemplates", "House purchase"), 36, {
        {"own", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Own money"), "{#savings}"},
        {"loanFees", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Loan fees"), "1,2 %", ProjectUnit::Percent},
        {"tax", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Property tax a year"), "1 400"},
        {"running", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Maintenance and charges a month"), "150"},
        {"price", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Price of the house"), "250 000"},
        {"notary", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Notary fees"), "8 % * {price}"},
        {"works", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Works"), "15 000"},
        {"move", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Moving"), "1 500"},
        {"furniture", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Furniture"), "3 000"},
        {"budget", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Budget of the house a month"),
         "{loan.payment} + {tax} / 12 + {running}"},
        {"share", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Part of the loan in my income"),
         "{IF}({#income} > 0; {loan.payment} / {#income}; 0)", ProjectUnit::Percent},
    }, {
        {"loan", QT_TRANSLATE_NOOP("ProjectTemplates", "Home loan"), kLoanAmount, "3,9 %", "0,30 %", "240",
         "{loanFees} * {loan.amount}", kMaxPayment},
    }};
}

Template twoSteps()
{
    return {QT_TRANSLATE_NOOP("ProjectTemplates", "Two flats"), 9, {
        {"own", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Own money"), "{#savings}"},
        {"loanFees", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Loan fees"), "1,2 %", ProjectUnit::Percent},
        {"time", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Time before the resale"), "24",
         ProjectUnit::Months, 1, true},
        {"growth", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Change of the prices a year"), "0 %", ProjectUnit::Percent},
        {"agency", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Agency rate at the resale"), "5 %", ProjectUnit::Percent},
        {"rent", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Rent a month"), "950"},
        {"tax", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Property tax a year"), "1 000"},
        {"charges", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Owner charges a month"), "60"},
        {"return", ProjectSection::Assumption, QT_TRANSLATE_NOOP("ProjectTemplates", "Return of my savings"), "{#return}", ProjectUnit::Percent},
        {"price", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Price of flat 1"), "220 000"},
        {"notary", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Notary 1"), "8 % * {price}"},
        {"works", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Works"), "4 000"},
        {"move", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Moving 1"), "900"},
        {"resale", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Price of the resale"), "{GROWTH}({price}; {growth}; {time})"},
        {"left", ProjectSection::Result, QT_TRANSLATE_NOOP("ProjectTemplates", "Left to pay back on loan 1"), "{REMAINING}({loan}; {time})"},
        {"price2", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Price of flat 2"), "{resale}", ProjectUnit::Money, 2},
        {"notary2", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Notary 2"), "8 % * {price2}", ProjectUnit::Money, 2},
        {"move2", ProjectSection::Cost, QT_TRANSLATE_NOOP("ProjectTemplates", "Moving 2"), "900", ProjectUnit::Money, 2},
        {"back", ProjectSection::Funding, QT_TRANSLATE_NOOP("ProjectTemplates", "Money back from the resale"),
         "{resale} - {agencyCost} - {left} - {penalty}", ProjectUnit::Money, 2},
        {"notaryCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Notary fees"), "{notary}"},
        {"interest", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Interest of the loan"), "{INTEREST}({loan}; {time})"},
        {"insurance", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Insurance of the loan"), "{INSURANCE}({loan}; {time})"},
        {"fees", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Fees of the loan"), "{loan.fees}"},
        {"penalty", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Early repayment penalty"),
         "{MIN}(3 % * {left}; {left} * {loan.rate} / 2)"},
        {"agencyCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Agency at the resale"), "{agency} * {resale}"},
        {"worksCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Works that you do not get back"), "{works}"},
        {"taxCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Property tax"), "{tax} * {time} / 12"},
        {"chargesCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Owner charges"), "{charges} * {time}"},
        {"moveCost", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "One more move"), "{move}"},
        {"priceLoss", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Loss on the price"), "{price} - {resale}"},
        {"ownLoss", ProjectSection::Buy, QT_TRANSLATE_NOOP("ProjectTemplates", "Return lost on my own money"),
         "{GROWTH}({own}; {return}; {time}) - {own}"},
        {"rents", ProjectSection::Rent, QT_TRANSLATE_NOOP("ProjectTemplates", "Rents"), "{rent} * {time}"},
    }, {
        {"loan", QT_TRANSLATE_NOOP("ProjectTemplates", "Loan 1"), kLoanAmount, "3,9 %", "0,30 %", "300",
         "{loanFees} * {loan.amount}", kMaxPayment},
        {"loan2", QT_TRANSLATE_NOOP("ProjectTemplates", "Loan 2"), kLoanAmount2, "3,9 %", "0,30 %", "300",
         "{loanFees} * {loan2.amount}", kMaxPayment, 2},
    }};
}

Template templateOf(ProjectStyle style)
{
    switch (style) {
    case ProjectStyle::Small: return small();
    case ProjectStyle::Large: return large();
    case ProjectStyle::TwoSteps: return twoSteps();
    case ProjectStyle::Generic: break;
    }
    return generic();
}

} // namespace

namespace ProjectTemplates {

Data::Project make(ProjectStyle style, const QDate& today)
{
    const Template source = templateOf(style);
    Data::Project project;
    project.style = style;
    project.name = text(source.name);
    project.date = QDate(today.year(), today.month(), 1).addMonths(source.monthsAhead);

    QHash<QString, QString> names;
    for (const Line& line : source.lines) {
        names.insert(QString::fromUtf8(line.key), text(line.name));
    }
    for (const Loan& loan : source.loans) {
        names.insert(QString::fromUtf8(loan.key), text(loan.name));
    }
    int id = 0;
    for (const Line& line : source.lines) {
        project.lines.append({++id, line.section, line.step, text(line.name), localized(line.formula, names), line.unit, line.holding});
    }
    for (const Loan& loan : source.loans) {
        Data::ProjectLoan entry;
        entry.id = ++id;
        entry.step = loan.step;
        entry.name = text(loan.name);
        entry.amount = localized(loan.amount, names);
        entry.rate = localized(loan.rate, names);
        entry.insurance = localized(loan.insurance, names);
        entry.months = localized(loan.months, names);
        entry.fees = localized(loan.fees, names);
        entry.maxPayment = localized(loan.maxPayment, names);
        project.loans.append(entry);
    }
    return project;
}

QString title(ProjectStyle style)
{
    switch (style) {
    case ProjectStyle::Small: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Small investment"));
    case ProjectStyle::Large: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Large investment"));
    case ProjectStyle::TwoSteps: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Large investment in 2 steps"));
    case ProjectStyle::Generic: break;
    }
    return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Generic"));
}

QString question(ProjectStyle style)
{
    switch (style) {
    case ProjectStyle::Small: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A car: how much does it really cost a month?"));
    case ProjectStyle::Large: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A house: how much to borrow, and can you pay it each month?"));
    case ProjectStyle::TwoSteps: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Buy, sell, and buy again two years later: is it more expensive than a rent?"));
    case ProjectStyle::Generic: break;
    }
    return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A trip, works, a wedding: a sheet that is almost empty."));
}

QStringList contents(ProjectStyle style)
{
    switch (style) {
    case ProjectStyle::Small:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Trade-in of the old one")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Short loan")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Resale and cost a month"))};
    case ProjectStyle::Large:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Notary as a rate of the price, works, moving")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Long loan with insurance and a maximum payment")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Budget a month once you live there"))};
    case ProjectStyle::TwoSteps:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Two purchases and two loans")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Comparison with a rent")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "What costs the most, and when buying is cheaper"))};
    case ProjectStyle::Generic: break;
    }
    return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "An amount to reach")),
            text(QT_TRANSLATE_NOOP("ProjectTemplates", "As many lines and loans as you want"))};
}

} // namespace ProjectTemplates
