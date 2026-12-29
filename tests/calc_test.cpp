// calc_test — the calculations behind the texts and charts of the pages.
//
//   #41   Projects: no monthly contribution gives "Never", a project with no
//         gap has its own save-vs-borrow text, and "Still Needed" is never
//         negative
//   #42   Cash Flow: the two sides of the money flow have the same total, also
//         when the spending is more than the income
//   #210  Cash Flow on real data: no internal transfer, the top 5 categories
//   #56   Cash Flow: the 3-month average starts at the third month
//   InvestmentCalc: units in 10^-8, the average cost after a sell, the price
//         of a buy and of a price update, the gain of a sell, a sell of too
//         many units, the deposit of a month is not performance, and the value
//         of an account with assets in NetWorthCalc
//   YearGains: the gain of the units held at the start of a year and of the
//         units bought during it, with sells and money invested again
//   InvestorProfile: the money of each month, the size and the rhythm of the
//         buys, the sells, and no style from too few buys or months
//   #48   Fmt::money(): rounded to cents before the sign, "—" for NaN and
//         infinity, and the currency of the amount
//   #207  TransferMatcher: a debit and a credit of a similar amount on two
//         accounts of the net worth, 2 days apart or less, are one transfer
//   RegularCalc: a subscription with payments moved by weekends and holidays, a
//         price that goes up, yearly payments, the shopping that is not
//         regular, a stopped operation, the answers of the user
//   #208  NetWorthCalc: the value of an investment account between two
//         valuations, and savings + gains = change of the net worth
//   #211  SavingsCalc: the ceilings of the regulated accounts, the rows of
//         interest
//   #33   Money: whole cents (half away from zero), the amounts that the app
//         can store, and cents that survive a round trip through a double

#include "calc/LoanCalc.h"
#include "calc/ProjectSavings.h"
#include "calc/ProjectScript.h"
#include "calc/ProjectSheet.h"
#include "db/ProjectUpgrade.h"
#include "calc/Allocation.h"
#include "calc/CashFlowCalc.h"
#include "calc/Forecast.h"
#include "calc/InvestmentCalc.h"
#include "calc/InvestorProfile.h"
#include "calc/Retrospective.h"
#include "calc/NetWorthCalc.h"
#include "calc/RegularCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "calc/RoundUps.h"
#include "calc/TransferMatcher.h"
#include "calc/YearGains.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QTest>
#include <QVariantMap>

#include <array>
#include <cmath>
#include <limits>
#include <tuple>

namespace {

// `text` with each '_' made a narrow no-break space (U+202F), the separator
// of Fmt::money().
QString nb(const char* text)
{
    return QString::fromUtf8(text).replace(QLatin1Char('_'), QChar(0x202F));
}

double total(const QVariantList& side)
{
    double sum = 0.0;
    for (const QVariant& part : side) {
        sum += part.toMap().value(QStringLiteral("value")).toDouble();
    }
    return sum;
}

QStringList names(const QVariantList& side)
{
    QStringList result;
    for (const QVariant& part : side) {
        result.append(part.toMap().value(QStringLiteral("name")).toString());
    }
    return result;
}

} // namespace

class CalcTest : public QObject
{
    Q_OBJECT

private slots:
    void loanFindsEachField();
    void loanRefusesWhatHasNoSense();
    void projectSavingsFollowEachAccount();
    void sheetReadsFormulas();
    void sheetNamesTheErrors();
    void sheetOfAHouse();
    void sheetRenamesTheReferences();
    void scriptIsRead();
    void scriptNamesTheErrors();
    void scriptKeepsWhatTheUserWrote();
    void projectWithSeveralPurchases();
    void projectWithNothingToBorrow();
    void outlookComparesTheSituations();
    void timelineFollowsThePurchases();
    void timelineChangesWithTheYears();
    void outlookNamesTheErrors();
    void oldProjectBecomesAScript();
    void allocationGroupsAndConcentration();
    void allocationFollowsTheEuro();
    void moneyFlowTotalsMatchWithAnOverspend();
    void moneyFlowSavesTheLeftover();
    void rollingAverageStartsAtTheThirdMonth();
    void cashFlowLeavesTheTransfersOut();
    void regularPaymentsMoveWithTheWeekends();
    void regularPaymentsOfAYearAndOfAQuarter();
    void shoppingIsNotRegular();
    void regularAnswersAreNotSuggestedAgain();
    void regularOperationIsFollowed();
    void monthlyPerformanceLeavesTheDepositOut();
    void monthlyGainsLeaveTheDepositOut();
    void annualizedReturnOfOneBuyIsItsYearlyGrowth();
    void annualizedReturnNeedsEnoughTime();
    void unitsAreExactWithFractions();
    void monthlyAmountsCountEachMonth();
    void profileOfRegularSmallBuys();
    void profileOfAFewLargeBuys();
    void profileNeedsEnoughBuysAndTime();
    void sellThenBuyMovesTheMoney();
    void spreadFollowsTheLargestLine();
    void averageCostStaysAfterASell();
    void priceUpdateWinsOverTheTradeOfTheSameDay();
    void onlinePricesReplaceTheEnteredPrices();
    void sellOfTooManyUnitsIsRefused();
    void accountWithAssetsIsWorthItsAssets();
    void moneyIsRoundedBeforeItsSign();
    void moneyOfNotANumberIsADash();
    void moneyUsesTheGivenCurrency();
    void centsAreRoundedHalfAwayFromZero();
    void sumOfCentsIsExact();
    void onlyValidAmountsAreRounded();
    void centsSurviveARoundTrip();
    void transferIsADebitAndACreditOfTheNetWorth();
    void transferPairsTakeTheSmallestGap();
    void transferCanBeATrade();
    void startingBalanceIsNotADeposit();
    void roundUpsCompleteThePayments();
    void valueBetweenTwoValuations();
    void moneyAlreadyThereIsTheStartOfAnAccount();
    void startOfAStatementCountsItsDay();
    void rateConvertsTheValueAndTheFlows();
    void gainPercentNeedsMoneyInvested();
    void savingsPlusGainsIsTheChangeOfTheNetWorth();
    void savingsCeilingsAndInterest();
    void savingsBalancesFollowTheValuations();
    void savingsInterestCountsByFortnight();
    void savingsForecastStopsAtTheCeiling();
    void savingsGainsAreNotMoneyPaidIn();
    void accountGroupsInEnglishAndFrench();
    void accountKindDecidesTheGroup();
    void forecastValueAndRateAreInverse();
    void forecastReplaysThePastPeriods();
    void forecastSameKeepsAPartOfTheLead();
    void indexGetsTheSameMoneyAtTheSameDates();
    void sellTakesTheSameMoneyOfTheIndex();
    void movedMoneyCountsOnce();
    void yearsAndFragilityOfTheVerdict();
    void aPeriodStartsWithTheValueHeld();
    void theGainsOfAYearHaveTwoParts();
    void aSellTakesTheUnitsOfTheStartFirst();
    void returnsOverTimeEndOnTheResult();
    void regularInvestorGetsTheNewMoneyOfTheYear();
    void youngMoneyHasNoVerdict();
    void pricePaidIsComparedWithTheDaysAround();
};

namespace {
Data::Transaction row(int id, int account, const QDate& date, double debit, double credit, int transferId = 0)
{
    Data::Transaction transaction;
    transaction.id = id;
    transaction.accountId = account;
    transaction.operationDate = date;
    transaction.debit = debit;
    transaction.credit = credit;
    transaction.transferId = transferId;
    return transaction;
}
} // namespace

namespace {

ProjectSheet::Value valueOf(const QString& formula, const ProjectSheet::Outside& outside = {})
{
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "purchase \"House\"\n Prix = 250 000\nfunding\n Épargne à part = 1000\n"
        "loan \"Prêt 1\"\n amount = 200 000\n rate = 3,9 %\n insurance = 0,30 %\n duration = 240\n fees = 1 % * [Prêt 1.montant]\n"
        "assumptions\n Test (number) = %1").arg(formula));
    return ProjectSheet(project, outside).line(project.lines.last().id);
}

} // namespace

void CalcTest::loanFindsEachField()
{
    using Data::LoanUnknown;
    // 200 000 at 3.9 % for 20 years, insurance 0.3 %: 1 201.45 + 50 a month.
    LoanCalc::Terms terms{LoanUnknown::Payment, 200000, 0.039, 0.003, 240, 0};
    const LoanCalc::Loan loan = LoanCalc::solve(terms);
    QCOMPARE(loan.problem, LoanCalc::Problem::None);
    QCOMPARE(std::round(loan.payment * 100) / 100, 1251.45);
    QCOMPARE(loan.totalInsurance, 12000.0);
    QCOMPARE(loan.balance.size(), qsizetype(241));
    QCOMPARE(loan.balance.last(), 0.0);
    // The payments pay the amount, the interest and the insurance.
    QVERIFY(std::abs((loan.payment * 240) - 200000 - loan.totalInterest - loan.totalInsurance) < 0.01);

    terms.payment = loan.payment;
    for (const LoanUnknown unknown : {LoanUnknown::Amount, LoanUnknown::Rate, LoanUnknown::Duration}) {
        terms.unknown = unknown;
        const LoanCalc::Loan same = LoanCalc::solve(terms);
        QCOMPARE(same.problem, LoanCalc::Problem::None);
        QVERIFY(std::abs(same.amount - 200000) < 0.01);
        QVERIFY(std::abs(same.rate - 0.039) < 1e-8);
        QCOMPARE(same.months, 240);
    }
    // No interest.
    QCOMPARE(LoanCalc::solve({LoanUnknown::Payment, 1200, 0, 0, 12, 0}).payment, 100.0);
}

void CalcTest::loanRefusesWhatHasNoSense()
{
    using Data::LoanUnknown;
    using LoanCalc::Problem;
    QCOMPARE(LoanCalc::solve({LoanUnknown::Payment, 1000, 3.9, 0, 12, 0}).problem, Problem::Rate);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Payment, 1000, 0.04, 0, 0, 0}).problem, Problem::Months);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Payment, 1000, 0.04, 0, std::nan(""), 0}).problem, Problem::Months);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Duration, 100000, 0.12, 0, 0, 1000}).problem, Problem::InterestNotPaid);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Duration, 100000, 0, 0, 0, 100}).problem, Problem::TooLong);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Rate, 1000, 0, 0, 10, 50}).problem, Problem::AmountNotPaid);
    QCOMPARE(LoanCalc::solve({LoanUnknown::Rate, 0, 0, 0, 10, 50}).problem, Problem::NothingToBorrow);
    // A negative amount is no loan.
    QCOMPARE(LoanCalc::solve({LoanUnknown::Payment, -5000, 0.04, 0.003, 12, 0}).payment, 0.0);
}

void CalcTest::projectSavingsFollowEachAccount()
{
    // The example of the maintainer: 3 %, 7 % and 13 %, with 100, 200 and 200 a month.
    double sum = 0;
    for (const auto& [start, percent, monthly] : {std::tuple(18660.0, 3.0, 100.0), {12410.0, 7.0, 200.0}, {6200.0, 13.0, 200.0}}) {
        sum += ProjectSavings::project({start, percent, monthly, std::nullopt}, 36).last().value;
    }
    QCOMPARE(std::round(sum), 64912.0);

    // Over a year the return is the one of the year, and no payment earns in its month.
    QVERIFY(std::abs(ProjectSavings::project({1000, 12, 0, std::nullopt}, 12).last().value - 1120) < 1e-9);
    QCOMPARE(ProjectSavings::project({0, 50, 100, std::nullopt}, 1).last().value, 100.0);

    // The ceiling: the money that does not fit counts, with no interest.
    const QVector<ProjectSavings::Point> full = ProjectSavings::project({900, 0, 100, 1000.0}, 3);
    QCOMPARE(full.last().value, 1200.0);
    QCOMPARE(full.last().outside, 200.0);
    const ProjectSavings::Point above = ProjectSavings::project({1500, 12, 100, 1000.0}, 12).last();
    QCOMPARE(above.outside, 1200.0);
    QVERIFY(std::abs(above.value - 1200 - 1680) < 1e-9);
}

void CalcTest::sheetReadsFormulas()
{
    const struct {
        const char* formula;
        double value;
    } cases[] = {
        {"1 + 2 * 3", 7}, {"(1 + 2) * 3", 9}, {"= 10 - 4 - 3", 3}, {"-5 + 2", -3}, {"--5", 5}, {"8 %", 0.08},
        {"3,5 + 3.5", 7}, {"1 234 567,5", 1234567.5}, {"12 / 4 / 3", 1}, {"2 \u00d7 3 \u00f7 6", 1}, {"5 \u2212 2", 3},
        {"1\u202f000 + 1\u00a0000", 2000},
        {"8 % * [Prix]", 20000}, {"[prix] / 2", 125000}, {"[epargne a part]", 1000},
        {"[#Total des coûts]", 250000}, {"[#Total costs]", 250000}, {"[#total funding]", 1000},
        {"[Prêt 1]", 200000}, {"[Prêt 1.montant]", 200000}, {"[pret 1.fees]", 2000}, {"[Prêt 1.durée]", 240},
        {"[Prêt 1.coût] - [Prêt 1.interest] - [Prêt 1.assurance]", 2000},
        {"MIN(3; 1; 2) + max(3; 1; 2)", 4}, {"SOMME(1; 2; 3)", 6}, {"SUM()", 0}, {"ARRONDI(2,6)", 3},
        {"2 ans + 3 mois", 27}, {"24 months", 24}, {"250 \u20ac * 2", 500}, {"CROISSANCE(100; 10 %; 1 an)", 110},
        {"[House.Prix] + [house.total]", 500000}, {"[House.reste]", -50000}, {"[House.mois gardés]", 0},
        {"SI(1 > 2; 10; 20)", 20}, {"IF([Prix] >= 250000; 1; 0)", 1}, {"IF(0 <> 0; 1/0; 7)", 7}, {"(2 = 2) + (2 < 1)", 1},
        {"EVOLUTION(100; 10 %; 24)", 121}, {"CAPITAL_RESTANT([Prêt 1]; 0)", 200000}, {"REMAINING([Prêt 1]; 999)", 0},
        {"ASSURANCE([Prêt 1]; 24)", 1200}, {"INTERETS([Prêt 1]; 1)", 650}, {"MENSUALITE(1200; 0; 12)", 100},
        {"[#Savings today]", 1000}, {"[@Livret A] + [#Revenus mensuels]", 23000}, {"[#Rendement moyen]", 0.05},
    };
    ProjectSheet::Outside outside;
    outside.savings = {1000};
    outside.monthlyIncome = 3000;
    outside.averageReturn = 0.05;
    outside.accounts.insert(ProjectSheet::normalized(u"Livret A"), 20000);
    for (const auto& test : cases) {
        const ProjectSheet::Value value = valueOf(QString::fromUtf8(test.formula), outside);
        QVERIFY2(value.ok(), qPrintable(QString::fromUtf8(test.formula) + QStringLiteral(": ") + value.error));
        QVERIFY2(std::abs(value.number - test.value) < 1e-6,
                 qPrintable(QStringLiteral("%1 = %2").arg(QString::fromUtf8(test.formula)).arg(value.number)));
    }
}

void CalcTest::sheetNamesTheErrors()
{
    const struct {
        const char* formula;
        const char* error;
    } cases[] = {
        {"1 +", "not complete"}, {"(1 + 2", "parenthesis"}, {"[Prix", "\"]\" is missing"},
        {"1 2", "not expected"}, {"Prix * 2", "between brackets: [Prix]"}, {"[Loyer]", "\"Loyer\" does not exist"},
        {"[@Compte]", "does not exist"}, {"[#Nothing]", "does not exist"}, {"[Prêt 1.x]", "does not exist"},
        {"[House.x]", "\"House.x\" does not exist"}, {"[Garage.Prix]", "does not exist"}, {"FOO(1)", "FOO does not exist"}, {"SI(1; 2)", "SI needs 3 values"}, {"1 / 0", "not a number"},
        {"1 / (1 / 0)", "not a number"}, {"MAX(1; 1 / 0)", "not a number"},
        {"INTERETS([Prix]; 2)", "is a loan"}, {"[Test] + 1", "uses itself, through \"Test\""},
    };
    for (const auto& test : cases) {
        const ProjectSheet::Value value = valueOf(QString::fromUtf8(test.formula));
        QVERIFY2(value.error.contains(QString::fromUtf8(test.error)),
                 qPrintable(QStringLiteral("%1: %2").arg(QString::fromUtf8(test.formula), value.error)));
    }
    // No limit on the depth would break the stack.
    QVERIFY(valueOf(QString(100000, QLatin1Char('('))).error.contains(QStringLiteral("too long")));

    // A loan that needs its own payment.
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "purchase \"A\"\n price = 1\nloan \"L\"\n amount = [L.payment] * 10\n rate = 1 %\n duration = 12"));
    QVERIFY(ProjectSheet(project, {}).loan(project.loans.first().id).error.contains(QStringLiteral("uses itself")));
}

void CalcTest::sheetOfAHouse()
{
    // The house of the approved mockup, of 2026-12-27.
    using Data::ProjectSection;
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "achat \"Maison\"\n prix = 250 000\n frais de notaire = 8 % * [prix]\n travaux = 19 500\n"
        "prêt \"Prêt maison\"\n taux = 3,9 %\n assurance = 0,30 %\n durée = 20 ans\n frais = 1,2 %"));
    QVERIFY(project.problems.isEmpty());
    const int loanId = project.loans.first().id;
    ProjectSheet::Outside outside;
    outside.savings = {64912};
    ProjectSheet sheet(project, outside);
    QCOMPARE(sheet.total(ProjectSection::Cost, 1).number, 289500.0);
    const ProjectSheet::LoanValue value = sheet.loan(loanId);
    QVERIFY2(value.ok(), qPrintable(value.error));
    QCOMPARE(std::round(value.loan.amount), 227316.0);
    QCOMPARE(std::round(value.loan.payment), 1422.0);
    QCOMPARE(std::round(value.cost), 116781.0);
    // The savings pay what the loan does not: exactly the savings of the date.
    QVERIFY(std::abs(sheet.ownMoney(1).number - 64912) < 0.01);
    QVERIFY(std::abs(sheet.left(1).number) < 0.01);

    // Another price: the notary and the loan follow. Then as before.
    sheet.setOverride(project.lines.first().id, 200000);
    QCOMPARE(sheet.total(ProjectSection::Cost, 1).number, 235500.0);
    QVERIFY(sheet.loan(loanId).loan.amount < value.loan.amount - 50000);
    sheet.clearOverrides();
    QCOMPARE(sheet.loan(loanId).loan.amount, value.loan.amount);
}

void CalcTest::sheetRenamesTheReferences()
{
    QCOMPARE(ProjectSheet::renamed(QStringLiteral("8 % * [prix] + [Prix.x] - [Prix 2]"), QStringLiteral("Prix"), QStringLiteral("Coût")),
             QStringLiteral("8 % * [Coût] + [Coût.x] - [Prix 2]"));
    QCOMPARE(ProjectSheet::renamed(QStringLiteral("[#Prix]"), QStringLiteral("Prix"), QStringLiteral("A")), QStringLiteral("[#Prix]"));
    QCOMPARE(ProjectSheet::cleanName(QStringLiteral(" #[A];  b ")), QStringLiteral("A b"));
    QVERIFY(ProjectSheet::isPlainNumber(QStringLiteral("250 000,5 %")));
    QVERIFY(!ProjectSheet::isPlainNumber(QStringLiteral("2 * 3")));
}

void CalcTest::scriptIsRead()
{
    using Data::ProjectSection;
    using Data::ProjectUnit;
    // The two languages, and no rule for the indentation.
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "# House and car\n"
        "PROJET \"House and car\"  # the name\n"
        "hypotheses\n"
        "rate = 3,9 %\n"
        "  kept = 2 ans\n"
        "  part (%) = 1 / 3\n"
        "purchase \"Car\" in September 2029\n"
        "  price = 14 000 # with the taxes\n"
        "  other = 0\n"
        "achat \"House\" après \"Car\" 24 mois\n"
        "  price = 235 000\n"
        "aides\n"
        "  gift = 10 000\n"
        "loan \"Bank\"\n"
        "  Own Money = 20 000\n"
        "  taux = [rate]\n"
        "  payment = 900\n"
        "  latest end = 06/2050\n"
        "every month\n"
        "  charges = 60\n"
        "chaque année\n"
        "  tax = 1 200\n"
        "sale \"House\" after [kept]\n"
        "  price = 250 000\n"
        "results\n"
        "  a = 1\n"
        "compare \"Rent\"\n"
        "  rent = 950\n"));
    QVERIFY2(project.problems.isEmpty(), qPrintable(project.problems.isEmpty() ? QString() : project.problems.first().text));
    QCOMPARE(project.name, QStringLiteral("House and car"));
    QCOMPARE(project.alternative, QStringLiteral("Rent"));
    QCOMPARE(project.events.size(), qsizetype(3));
    QCOMPARE(project.events.at(0).date, QDate(2029, 9, 1));
    QCOMPARE(project.events.at(1).after, QStringLiteral("Car"));
    QCOMPARE(project.events.at(1).delay, QStringLiteral("24 mois"));
    QVERIFY(project.events.at(2).sale);
    QCOMPARE(project.events.at(2).after, QStringLiteral("House"));
    const QVector<std::tuple<int, ProjectSection, int, ProjectUnit>> lines = {
        {4, ProjectSection::Assumption, 0, ProjectUnit::Percent}, {5, ProjectSection::Assumption, 0, ProjectUnit::Months},
        {6, ProjectSection::Assumption, 0, ProjectUnit::Percent}, {8, ProjectSection::Cost, 1, ProjectUnit::Money},
        {9, ProjectSection::Cost, 1, ProjectUnit::Money}, {11, ProjectSection::Cost, 2, ProjectUnit::Money},
        {13, ProjectSection::Funding, 2, ProjectUnit::Money}, {20, ProjectSection::Monthly, 2, ProjectUnit::Money},
        {22, ProjectSection::Yearly, 2, ProjectUnit::Money}, {24, ProjectSection::Sale, 3, ProjectUnit::Money},
        {26, ProjectSection::Result, 0, ProjectUnit::Money}, {28, ProjectSection::Alternative, 0, ProjectUnit::Money},
    };
    QCOMPARE(project.lines.size(), lines.size());
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const Data::ProjectLine& line = project.lines.at(i);
        QVERIFY2(std::tuple(line.id, line.section, line.step, line.unit) == lines.at(i), qPrintable(line.name));
    }
    const Data::ProjectLoan& loan = project.loans.first();
    QVERIFY(loan.unknown == Data::LoanUnknown::Duration && loan.automatic());
    QCOMPARE(loan.own, QStringLiteral("20 000"));
    QCOMPARE(loan.latestEnd, QDate(2050, 6, 1));

    // Written again, it is the same project.
    const Data::Project same = ProjectScript::make(ProjectScript::write(project));
    QVERIFY(same.problems.isEmpty());
    ProjectSheet::Outside outside;
    outside.today = QDate(2028, 9, 10);
    outside.savings = {50000};
    const ProjectSheet a(project, outside);
    const ProjectSheet b(same, outside);
    QCOMPARE(a.month(1).number, 12.0);
    QCOMPARE(a.order(), (QVector<int>{1, 2, 3}));
    for (int step = 1; step <= 3; ++step) {
        QVERIFY2(a.left(step).ok(), qPrintable(a.left(step).error));
        QCOMPARE(b.left(step).number, a.left(step).number);
        QCOMPARE(b.month(step).number, a.month(step).number);
    }
    QCOMPARE(b.comparison().buy, a.comparison().buy);
    QCOMPARE(b.comparison().other, 950.0 * 24);
    // Both languages have a guide, with its keywords.
    QVERIFY(ProjectScript::guide().contains(QStringLiteral("purchase \"")));
    QCOMPARE(ProjectScript::keywordLength(QStringLiteral("  loan \"Bank\"")), qsizetype(7));
    QCOMPARE(ProjectScript::keywordLength(QStringLiteral("  price = 1")), qsizetype(0));
}

void CalcTest::scriptNamesTheErrors()
{
    const struct {
        const char* script;
        int line;
        const char* error;
    } cases[] = {
        {"hello", 1, "not understood"}, {"purchase \"A\"\n price =", 2, "missing"}, {"purchase \"A\"\n = 2", 2, "missing"},
        {"funding\n gift = 1", 1, "under a purchase"}, {"project \"A\" x", 1, "Nothing goes after"}, {"loan \"L\"\n rate = 1", 1, "under a purchase"},
        {"purchase \"\"", 1, "another name"}, {"purchase \"A;\"", 1, "another name"}, {"purchase \"A\" tomorrow", 1, "Write when"},
        {"sale \"A\"", 1, "Write when"}, {"sale \"A\" after 2 months", 1, "no purchase \"A\""},
        {"purchase \"B\" after \"A\" 2 months", 1, "no purchase \"A\""}, {"purchase \"A\"\npurchase \"a\"", 2, "two purchases"},
        {"purchase \"A\"\n x = 1\n X = 2", 3, "already in this part"}, {"purchase \"A\"\nloan \"L\"\n x = 1", 3, "not a field"},
        {"purchase \"A\"\nloan \"L\"\n latest end = soon", 3, "Write a month"},
        {"purchase \"A\"\nloan \"L\"\nloan \"l\"", 3, "already a loan"}, {"compare \"R\"\ncompare \"S\"", 2, "already a comparison"},
    };
    for (const auto& test : cases) {
        const Data::Project project = ProjectScript::make(QString::fromUtf8(test.script));
        QVERIFY2(std::any_of(project.problems.cbegin(), project.problems.cend(),
                             [&test](const Data::ProjectProblem& problem) {
                                 return problem.line == test.line && problem.text.contains(QString::fromUtf8(test.error));
                             }),
                 test.script);
    }
    // Two prices with the same name: which one?
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "purchase \"A\"\n price = 1\npurchase \"B\"\n price = 2\n half = [price] / 2\nresults\n x = [price]\n y = [B.price]"));
    const ProjectSheet sheet(project, {});
    QCOMPARE(sheet.line(5).number, 1.0);
    QVERIFY(sheet.line(7).error.contains(QStringLiteral("Several lines")));
    QCOMPARE(sheet.line(8).number, 2.0);
}

void CalcTest::scriptKeepsWhatTheUserWrote()
{
    using Data::ProjectSection;
    Data::Project project = ProjectScript::make(QStringLiteral(
        "project \"P\"\n"
        "\n"
        "purchase \"Flat\" in 2 months\n"
        "    price = 100 # to check\n"
        "    fees = 8 % * [price]\n"
        "    # the bank\n"
        "    loan \"L\"\n"
        "    rate = 2 %\n"
        "\n"
        "sale \"Flat\" after 24 months\n"
        "    price = [Flat.price] + [L.amount]\n"
        "\n"
        "results\n"
        "    x = [Flat.price] + [sale Flat.price] + [Flat.total]\n"));
    ProjectScript::fixDates(project, QDate(2026, 11, 30));
    const auto row = [&project](int line) { return project.script.split(QLatin1Char('\n')).at(line - 1); };
    QCOMPARE(row(3), QStringLiteral("purchase \"Flat\" in January 2027"));

    // One line changes, with its indentation and its comment.
    QVERIFY(ProjectScript::setFormula(project, 4, QStringLiteral(" 200 # no \n 3")));
    QCOMPARE(row(4), QStringLiteral("    price = 200 # to check"));
    QVERIFY(!ProjectScript::setFormula(project, 3, QStringLiteral("1")));
    QVERIFY(ProjectScript::setUnit(project, 5, Data::ProjectUnit::Percent));
    QCOMPARE(row(5), QStringLiteral("    fees (%) = 8 % * [price]"));
    QVERIFY(ProjectScript::setUnit(project, 5, Data::ProjectUnit::Money));

    // A name changes in the formulas that mean this line, and in no other.
    QVERIFY(ProjectScript::setLineName(project, 4, QStringLiteral("cost")));
    QCOMPARE(row(5), QStringLiteral("    fees = 8 % * [cost]"));
    QCOMPARE(row(11), QStringLiteral("    price = [Flat.cost] + [L.amount]"));
    QCOMPARE(row(14), QStringLiteral("    x = [Flat.cost] + [sale Flat.price] + [Flat.total]"));
    QVERIFY(!ProjectScript::setLineName(project, 4, QStringLiteral("Fees")));
    QVERIFY(ProjectScript::setLoanName(project, 7, QStringLiteral("Bank")));
    QVERIFY(ProjectScript::setEventName(project, 3, QStringLiteral("House")));
    QCOMPARE(row(10), QStringLiteral("sale \"House\" after 24 months"));
    QCOMPARE(row(11), QStringLiteral("    price = [House.cost] + [Bank.amount]"));
    QCOMPARE(row(14), QStringLiteral("    x = [House.cost] + [sale House.price] + [House.total]"));

    // The dates.
    QVERIFY(ProjectScript::setEventDate(project, 3, QDate(2030, 2, 1)));
    QCOMPARE(project.events.first().date, QDate(2030, 2, 1));
    QVERIFY(ProjectScript::setEventDelay(project, 10, QStringLiteral("3 years")));
    QCOMPARE(row(10), QStringLiteral("sale \"House\" after 3 years"));

    // New rows go at the end of their part, and a missing part is made.
    const auto added = [&project](ProjectSection section, int step) {
        const int id = ProjectScript::addLine(project, section, step, QStringLiteral("new"));
        const auto found = std::find_if(project.lines.cbegin(), project.lines.cend(), [id](const Data::ProjectLine& line) { return line.id == id; });
        const bool ok = found != project.lines.cend() && found->section == section && found->step == step && project.problems.isEmpty();
        return ok && ProjectScript::removeLine(project, id);
    };
    for (const ProjectSection section : {ProjectSection::Cost, ProjectSection::Funding, ProjectSection::Monthly, ProjectSection::Yearly}) {
        QVERIFY(added(section, 1));
    }
    QVERIFY(added(ProjectSection::Sale, 2));
    for (const ProjectSection section : {ProjectSection::Assumption, ProjectSection::Result, ProjectSection::Alternative}) {
        QVERIFY(added(section, 0));
    }
    QCOMPARE(ProjectScript::addLine(project, ProjectSection::Cost, 2, QStringLiteral("no")), -1);
    QCOMPARE(ProjectScript::addLine(project, ProjectSection::Cost, 9, QStringLiteral("no")), -1);

    int loan = project.loans.first().id;
    QVERIFY(ProjectScript::setLoanField(project, loan, ProjectScript::LoanKey::Months, QStringLiteral("10 years")));
    QVERIFY(ProjectScript::setLoanField(project, loan, ProjectScript::LoanKey::Rate, QString()));
    QCOMPARE(project.loans.first().months, QStringLiteral("10 years"));
    QVERIFY(project.loans.first().rate.isEmpty());
    loan = ProjectScript::addLoan(project, 1, QStringLiteral("Second"));
    QVERIFY(loan > 0 && project.loans.size() == 2 && project.loans.last().step == 1);
    QVERIFY(ProjectScript::removeLoan(project, loan));
    QCOMPARE(project.loans.size(), qsizetype(1));
    QVERIFY(project.script.contains(QStringLiteral("# the bank")));

    // Another purchase, and its sale. A purchase goes away with its sale.
    const int car = ProjectScript::addPurchase(project, QStringLiteral("Car"), QDate(2031, 1, 1));
    QVERIFY(car > 0 && project.events.size() == 3);
    const int sale = ProjectScript::addSale(project, 3);
    QVERIFY(sale > 0 && project.events.last().sale);
    QCOMPARE(ProjectScript::addSale(project, 3), -1);
    QVERIFY(project.problems.isEmpty());
    QVERIFY(ProjectScript::removeEvent(project, project.events.first().id));
    QCOMPARE(project.events.size(), qsizetype(2));
    QVERIFY(ProjectScript::setProjectName(project, QStringLiteral("  \"Q\" ")));
    QCOMPARE(project.name, QStringLiteral("Q"));
}

void CalcTest::projectWithSeveralPurchases()
{
    // 100 000 today, then 1 000 a month.
    ProjectSheet::Outside outside;
    outside.today = QDate(2027, 1, 15);
    for (int month = 0; month <= 120; ++month) {
        outside.savings.append(100000 + (1000 * month));
    }
    // The order is the one of the dates, not of the script.
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "purchase \"C\" after \"A\" 24 months\n price = 10 000\n"
        "purchase \"B\" in January 2028\n price = 30 000\n"
        "purchase \"A\" in 6 months\n price = 80 000\nloan \"L\"\n amount = 40 000\n rate = 0 %\n duration = 40 months\n"
        "sale \"A\" after 24 months\n price = 90 000\n agency = 5 000\n"));
    QVERIFY(project.problems.isEmpty());
    ProjectSheet sheet(project, outside);
    QCOMPARE(sheet.order(), (QVector<int>{3, 2, 4, 1}));
    QCOMPARE(sheet.available(3).number, 106000.0);
    QCOMPARE(sheet.left(3).number, 66000.0);
    QCOMPARE(sheet.available(2).number, 72000.0); // 112 000 - 40 000
    QCOMPARE(sheet.left(2).number, 42000.0);
    // The sale pays the rest of the loan: 24 of 40 payments are done.
    QCOMPARE(sheet.saleDebt(4).number, 16000.0);
    QCOMPARE(sheet.saleMoney(4).number, 69000.0);
    // The sale is before the purchase of the same month.
    QCOMPARE(sheet.available(1).number, 130000.0 - 40000 - 30000 + 69000);
    // The first purchase moves, and the ones after it too.
    sheet.setMonth(3, 18);
    QCOMPARE(sheet.month(1).number, 42.0);
    QCOMPARE(sheet.order().first(), 2);
}

void CalcTest::projectWithNothingToBorrow()
{
    ProjectSheet::Outside outside;
    outside.savings = {50000};
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "purchase \"Car\"\n price = 20 000\nloan \"L\"\n rate = 5 %\n duration = 48 months\n fees = 1,2 %\n"
        "purchase \"House\"\n price = 100 000\nloan \"M\"\n payment = 800\n rate = 4 %"));
    ProjectSheet sheet(project, outside);
    // The savings are more than the price: no loan, no fees, no error.
    const ProjectSheet::LoanValue none = sheet.loan(project.loans.first().id);
    QVERIFY2(none.ok(), qPrintable(none.error));
    QCOMPARE(none.loan.amount, 0.0);
    QCOMPARE(none.loan.payment, 0.0);
    QCOMPARE(none.fees, 0.0);
    QCOMPARE(sheet.left(1).number, 30000.0);
    // What is left goes to the next purchase.
    const ProjectSheet::LoanValue next = sheet.loan(project.loans.last().id);
    QVERIFY(next.ok() && std::abs(next.loan.amount - 70000) < 0.01);
    QVERIFY(std::abs(sheet.left(2).number) < 0.01);
    // The same with a payment and no duration.
    outside.savings = {500000};
    sheet.setOutside(outside);
    QVERIFY(sheet.loan(project.loans.last().id).ok());
    QCOMPARE(sheet.left(2).number, 380000.0);
    QVERIFY(sheet.comparison().sale == 0);
}

void CalcTest::outlookComparesTheSituations()
{
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "project \"P\"\nassumptions\n kept = 12 months\n"
        "extra savings\n gift = 20 000\n"
        "purchase \"A\" in 6 months\n price = 60 000\n fees = 5 000\nevery month\n charges = 100\n"
        "sale \"A\" after [kept]\n price = 60 000\n agency = 2 000\n"
        "purchase \"B\" after \"A\" [kept]\n price = 200 000\nloan \"L\"\n rate = 3 %\n duration = 120 months\n"
        "compare \"Rent\"\n rent = 1 000\n"
        "outlook\n duration = 2 years\n savings a month = 500\n return = 0 %\n change of the prices = 0 %\n"
        "situation \"All\"\n purchases = all\n"
        "situation \"Later\"\n purchases = \"B\"\n"
        "situation \"Rent\"\n purchases = none\n"
        "situation \"Six\"\n purchases = A; B\n kept = 6 months\n"));
    QVERIFY2(project.problems.isEmpty(), qPrintable(project.problems.isEmpty() ? QString() : project.problems.first().text));
    ProjectSheet::Outside outside;
    outside.today = QDate(2027, 1, 15);
    outside.savings = {80000};
    const auto run = [&](int index) { return ProjectSheet(ProjectScript::inSituation(project, project.situations.at(index)), outside); };

    // A rent: 500 more each month, and the rent is lost.
    const ProjectSheet::Outlook rent = run(2).outlook();
    QVERIFY2(rent.error.isEmpty(), qPrintable(rent.error));
    QCOMPARE(rent.start, 6);
    QCOMPARE(rent.months.size(), qsizetype(25));
    QCOMPARE(rent.months.last().net(), 112000.0);
    QCOMPARE(rent.months.last().cost, 24000.0);
    QCOMPARE(rent.months.last().saved, 12000.0);
    QCOMPARE(rent.months.last().paid, 24000.0);

    // Buy, sell, and buy again. One year with no rent: 1 500 - 100 a month put aside.
    const ProjectSheet all = run(0);
    QCOMPARE(all.available(1).number, 100000.0);
    QCOMPARE(all.available(3).number, 100000.0 - 65000 + (12 * 1400) + 58000);
    const LoanCalc::Loan loan = all.loan(project.loans.first().id).loan;
    QVERIFY(std::abs(loan.amount - (200000 - 109800)) < 0.01);
    const ProjectSheet::Outlook bought = all.outlook();
    QVERIFY(std::abs(bought.months.last().savings - (12 * (1500 - loan.payment))) < 0.01);
    QCOMPARE(bought.months.last().goods, 200000.0);
    QCOMPARE(bought.months.last().debt, loan.balanceAfter(12));
    // Lost: the fees, the agency, the charges and the interest.
    QVERIFY(std::abs(bought.months.last().cost - (5000 + 2000 + 1200 + loan.interestAfter(12))) < 0.01);

    // Only the second purchase, at the same date. The rent before it.
    const ProjectSheet later = run(1);
    QCOMPARE(later.month(3).number, 18.0);
    QCOMPARE(later.available(3).number, 106000.0);
    QCOMPARE(later.outlook().start, 6);
    QVERIFY(later.isSkipped(1) && later.isSkipped(2) && !later.isSkipped(3));

    // Another value for an assumption. The script does not change.
    QCOMPARE(run(3).month(3).number, 12.0);
    QCOMPARE(ProjectScript::inSituation(project, project.situations.at(3)).script, project.script);
    const Data::Project same = ProjectScript::make(ProjectScript::write(project));
    QVERIFY2(same.problems.isEmpty(), qPrintable(same.problems.isEmpty() ? QString() : same.problems.first().text + same.script));
    QCOMPARE(same.situations.size(), qsizetype(4));
    QCOMPARE(ProjectSheet(ProjectScript::inSituation(same, same.situations.last()), outside).outlook().months.last().net(),
             run(3).outlook().months.last().net());

    // The return and the change of the prices, a year.
    const Data::Project grows = ProjectScript::make(QStringLiteral(
        "purchase \"A\"\n price = 50 000\noutlook\n duration = 12 months\n savings a month = 0\n return = 10 %\n change of the prices = 2 %\n"));
    const ProjectSheet::Outlook grown = ProjectSheet(grows, outside).outlook();
    QVERIFY(std::abs(grown.months.last().savings - 33000) < 0.01);
    QVERIFY(std::abs(grown.months.last().goods - 51000) < 0.01);

    // The names follow the purchases and the assumptions.
    Data::Project changed = project;
    QVERIFY(ProjectScript::setEventName(changed, changed.events.first().id, QStringLiteral("Flat")));
    QCOMPARE(changed.situations.last().purchases, (QStringList{QStringLiteral("Flat"), QStringLiteral("B")}));
    QVERIFY(ProjectScript::setLineName(changed, changed.lines.first().id, QStringLiteral("time")));
    QCOMPARE(changed.situations.last().changes.first().name, QStringLiteral("time"));
    QVERIFY(changed.problems.isEmpty());
    QVERIFY(ProjectScript::removeEvent(changed, changed.events.last().id));
    QVERIFY(!changed.situations.at(1).all && changed.situations.at(1).purchases.isEmpty());
}

void CalcTest::timelineFollowsThePurchases()
{
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "projet \"P\"\n"
        "hypothèses\n    # ce que je mets par mois\n    mise = 1 500\n    loyer = 660 # sans les charges\n"
        "épargne en plus dès achat\n    cadeau = 95 000\n"
        "achat \"T3\" dans 12 mois\n    prix = 100 000\n    frais = 5 000\n"
        "valeur\n    neuf = 120 000\n    hausse = 0 %\n"
        "chaque mois\n    charges = 50\n"
        "chaque année dès janvier 2029\n    taxe = 1 200\n"
        "recettes chaque mois après \"T3\" 2 mois pendant 12 mois\n    loyer reçu = 700\n"
        "tous les 6 mois\n    entretien = 100\n"
        "achat \"Autre\" dans 12 mois\n    prix = 90 000\n"
        "chronologie\n"
        "chaque mois avant \"T3\" 14 mois\n    loyer payé = [loyer]\n"
        "budget chaque mois dès décembre 2029\n    prime = 100\n"
        "bilan\n    jusqu'à = janvier 2030\n    budget par mois = [mise]\n    rendement = 0 %\n    évolution des prix = 0 %\n"
        "situation \"Acheter\"\n    achats = \"T3\"\n"
        "situation \"Rester\"\n    achats = aucun\n"
        "une fois en janvier 2029\n    déménagement = 900\n"
        "recettes une fois en janvier 2029\n    caution = 400\n"
        "graphique \"Épargne\"\n    Acheter = [Acheter.épargne]\n    Rester = [Rester.épargne]\n"
        "barres \"Fin\"\n    biens = [Acheter.biens]\n"
        "résultats\n    mis de côté = [Acheter.mis de côté]\n    à l'achat = A_LA_DATE([Acheter.épargne]; [T3.mois])\n"
        "    loin = A_LA_DATE([Rester.patrimoine]; 24)\n    prix du T3 = [T3.total]\n    ici = [bilan.patrimoine]\n"));
    QVERIFY2(project.problems.isEmpty(), qPrintable(project.problems.isEmpty() ? QString() : QString::number(project.problems.first().line) + project.problems.first().text));
    QCOMPARE(project.lines.first().note, QStringLiteral("ce que je mets par mois"));
    QCOMPARE(project.lines.at(1).note, QStringLiteral("sans les charges"));
    QCOMPARE(project.graphs.size(), qsizetype(2));
    ProjectSheet::Outside outside;
    outside.today = QDate(2027, 1, 15);
    outside.savings = {10000};
    const ProjectSheet sheet(project, outside);
    QVERIFY(sheet.fromToday());

    // No purchase: the rent goes on. The gift never comes. January 2029 is the month 24.
    const ProjectSheet::Outlook stay = sheet.situation(1).outlook();
    QVERIFY2(stay.error.isEmpty(), qPrintable(stay.error));
    QCOMPARE(stay.start, 0);
    QCOMPARE(stay.months.size(), qsizetype(37));
    // What is paid in January is there one month later.
    QCOMPARE(stay.months.at(24).savings, 10000.0 + (24 * 840));
    QCOMPARE(stay.months.at(25).savings, 10000.0 + (25 * 840) - 500);
    QCOMPARE(stay.months.last().net(), 10000.0 + (36 * 840) - 500 + 100);
    QCOMPARE(stay.months.last().once, 500.0);
    QCOMPARE(stay.months.last().paid, (36 * 660.0) + 500);

    // The purchase at the month 12. The rent is paid up to the month 26.
    const ProjectSheet& bought = sheet.situation(0);
    QCOMPARE(bought.available(1).number, 10000.0 + (12 * 840) + 95000);
    const ProjectSheet::Outlook buy = bought.outlook();
    QVERIFY2(buy.error.isEmpty(), qPrintable(buy.error));
    QCOMPARE(buy.months.last().goods, 120000.0);
    const double running = 24 * 50;
    const double tax = 12 * 100;
    const double upkeep = 4 * 100;
    const double paid = (26 * 660) + running + tax + upkeep - (12 * 700);
    QVERIFY2(std::abs(buy.months.last().savings - (10000 + 95000 - 105000 + (36 * 1500) + 100 - paid)) < 0.01,
             qPrintable(QString::number(buy.months.last().savings)));
    QVERIFY(std::abs(buy.months.last().paid - (paid + 105000)) < 0.01);
    QVERIFY(std::abs(buy.months.last().cost - (paid + 105000 - 120000)) < 0.01);

    // The figures of the outlook in the formulas, also at another month.
    const auto value = [&](const QString& name) {
        for (const Data::ProjectLine& line : project.lines) {
            if (line.name == name && line.section == Data::ProjectSection::Result) {
                return sheet.line(line.id);
            }
        }
        return ProjectSheet::Value{0, QStringLiteral("no line")};
    };
    QCOMPARE(value(QStringLiteral("mis de côté")).number, buy.months.last().saved);
    QCOMPARE(value(QStringLiteral("à l'achat")).number, buy.months.at(12).savings);
    QCOMPARE(value(QStringLiteral("loin")).number, stay.months.at(24).net());
    QVERIFY2(value(QStringLiteral("ici")).ok(), qPrintable(value(QStringLiteral("ici")).error));
    QCOMPARE(bought.line(project.lines.last().id).number, buy.months.last().net());
    QVERIFY(std::abs(sheet.situation(1).line(project.lines.at(project.lines.size() - 2).id).number - 105000) < 0.01);
    for (const Data::ProjectLine& line : project.lines) {
        if (line.section == Data::ProjectSection::Graph && line.name == QStringLiteral("Rester")) {
            QCOMPARE(sheet.lineAt(line.id, 24).number, stay.months.at(24).savings);
            QCOMPARE(sheet.lineAt(line.id, 36).number, stay.months.at(36).savings);
        }
    }

    // The app writes the same project again.
    const QString written = ProjectScript::write(project);
    const Data::Project same = ProjectScript::make(written);
    QVERIFY2(same.problems.isEmpty(), qPrintable(same.problems.isEmpty() ? QString() : same.problems.first().text + written));
    QCOMPARE(same.periods.size(), project.periods.size());
    QCOMPARE(ProjectSheet(same, outside).situation(0).outlook().months.last().net(), buy.months.last().net());
    QCOMPARE(ProjectSheet(same, outside).situation(1).outlook().months.last().net(), stay.months.last().net());

    // A period follows the name of its purchase.
    Data::Project changed = project;
    QVERIFY(ProjectScript::setEventName(changed, changed.events.first().id, QStringLiteral("Flat")));
    QVERIFY2(changed.problems.isEmpty(), qPrintable(changed.problems.isEmpty() ? QString() : changed.problems.first().text));
    QCOMPARE(ProjectSheet(changed, outside).situation(0).outlook().months.last().net(), buy.months.last().net());
}

void CalcTest::timelineChangesWithTheYears()
{
    // The costs and the budget go up at the start of each year of the outlook.
    const Data::Project project = ProjectScript::make(QStringLiteral(
        "timeline\nevery month\n rent = 1 000\noutlook\n duration = 24 months\n budget a month = 2 000\n return = 0 %\n"
        " change of the costs = 10 %\n change of the budget = 5 %\n"));
    QVERIFY2(project.problems.isEmpty(), qPrintable(project.problems.isEmpty() ? QString() : project.problems.first().text));
    ProjectSheet::Outside outside;
    outside.today = QDate(2027, 1, 15);
    outside.savings = {0, 700}; // the payments of the accounts do not count
    const ProjectSheet::Outlook outlook = ProjectSheet(project, outside).outlook();
    QVERIFY2(outlook.error.isEmpty(), qPrintable(outlook.error));
    QVERIFY(std::abs(outlook.months.last().paid - (12000 + 13200)) < 0.01);
    QVERIFY(std::abs(outlook.months.last().savings - (24000 + 25200 - 25200)) < 0.01);

    // A cost that uses its own outlook is an error, not a crash.
    const Data::Project circle = ProjectScript::make(QStringLiteral(
        "timeline\nevery month\n rent = [outlook.savings]\noutlook\n budget a month = 1\n"));
    QVERIFY(!ProjectSheet(circle, outside).outlook().error.isEmpty());
    const Data::Project nested = ProjectScript::make(QStringLiteral(
        "timeline\nevery month\n rent = [S.savings]\noutlook\n budget a month = 1\nsituation \"S\"\n purchases = none\n"));
    QVERIFY(!ProjectSheet(nested, outside).outlook().error.isEmpty());
    // Two lines with the same name in two periods.
    const Data::Project twice = ProjectScript::make(QStringLiteral(
        "timeline\nevery month before June 2027\n rent = 1\nevery month after June 2027\n rent = 2\nresults\n all = [rent]\n"));
    QVERIFY2(twice.problems.isEmpty(), qPrintable(twice.problems.isEmpty() ? QString() : twice.problems.first().text));
    QVERIFY(!ProjectSheet(twice, outside).line(twice.lines.last().id).ok());
}

void CalcTest::outlookNamesTheErrors()
{
    const QVector<std::tuple<QString, int, QString>> scripts = {
        {QStringLiteral("outlook\n duration = 1 year"), 1, QStringLiteral("put aside")},
        {QStringLiteral("outlook\n savings a month = 1\n other = 2"), 3, QStringLiteral("not a field")},
        {QStringLiteral("outlook\n savings a month = 1\noutlook\n return = 2 %"), 3, QStringLiteral("already")},
        {QStringLiteral("situation \"A\""), 1, QStringLiteral("need a part")},
        {QStringLiteral("outlook\n savings a month = 1\nsituation \"A\"\n purchases = B"), 4, QStringLiteral("no purchase \"B\"")},
        {QStringLiteral("outlook\n savings a month = 1\nsituation \"A\"\n rent = 2"), 4, QStringLiteral("not in the assumptions")},
        {QStringLiteral("outlook\n savings a month = 1\nsituation \"A\"\nsituation \"a\""), 4, QStringLiteral("two situations")},
    };
    for (const auto& [script, line, text] : scripts) {
        const Data::Project project = ProjectScript::make(script);
        QVERIFY2(!project.problems.isEmpty(), qPrintable(script));
        QCOMPARE(project.problems.first().line, line);
        QVERIFY2(project.problems.first().text.contains(text), qPrintable(project.problems.first().text));
    }
    // A saving that needs the savings of a later purchase is a circle, not a crash.
    const Data::Project circle = ProjectScript::make(QStringLiteral(
        "purchase \"A\"\n price = 1\npurchase \"B\" after \"A\" 2 months\n price = 1\noutlook\n savings a month = [B.left]\n"));
    QVERIFY(!ProjectSheet(circle, {}).outlook().error.isEmpty());
    QVERIFY(!ProjectSheet(ProjectScript::make(QStringLiteral("extra savings\n a = [#Savings today]")), {}).line(2).ok());
}

void CalcTest::oldProjectBecomesAScript()
{
    // The project of two flats of the schema versions 22 and 23, with its figures.
    const auto line = [](const char* section, const char* name, const char* formula, const char* unit = "money", int step = 1, bool holding = false) {
        return ProjectUpgrade::OldLine{QLatin1String(section), step, QString::fromUtf8(name), QString::fromUtf8(formula), QLatin1String(unit), holding};
    };
    ProjectUpgrade::OldProject old;
    old.name = QStringLiteral("Two flats");
    old.date = QDate(2027, 9, 1);
    old.lines = {
        line("assumption", "Own money", "[#Savings at the date]"), line("assumption", "Loan fees", "1,2 %", "percent"),
        line("assumption", "Time before the resale", "24", "months", 1, true),
        line("assumption", "Change of the prices a year", "0 %", "percent"), line("assumption", "Agency rate", "5 %", "percent"),
        line("assumption", "Rent a month", "950"), line("assumption", "Property tax a year", "1 000"),
        line("assumption", "Owner charges a month", "60"), line("assumption", "Return of my savings", "[#Average return]", "percent"),
        line("cost", "Price of flat 1", "220 000"), line("cost", "Notary 1", "8 % * [Price of flat 1]"),
        line("cost", "Works = #1", "4 000"), line("cost", "Moving 1", "900"),
        line("result", "Price of the resale", "GROWTH([Price of flat 1]; [Change of the prices a year]; [Time before the resale])"),
        line("result", "Left on loan 1", "REMAINING([Loan 1]; [Time before the resale])"),
        line("cost", "Price of flat 2", "[Price of the resale]", "money", 2), line("cost", "Notary 2", "8 % * [Price of flat 2]", "money", 2),
        line("cost", "Moving 2", "900", "money", 2),
        line("funding", "Money back", "[Price of the resale] - [Agency] - [Left on loan 1] - [Penalty]", "money", 2),
        line("buy", "Notary fees", "[Notary 1]"), line("buy", "Interest", "INTEREST([Loan 1]; [Time before the resale])"),
        line("buy", "Insurance", "INSURANCE([Loan 1]; [Time before the resale])"), line("buy", "Fees", "[Loan 1.fees]"),
        line("buy", "Penalty", "MIN(3 % * [Left on loan 1]; [Left on loan 1] * [Loan 1.rate] / 2)"),
        line("buy", "Agency", "[Agency rate] * [Price of the resale]"), line("buy", "Works lost", "[Works = #1]"),
        line("buy", "Property tax", "[Property tax a year] * [Time before the resale] / 12"),
        line("buy", "Owner charges", "[Owner charges a month] * [Time before the resale]"), line("buy", "One more move", "[Moving 1]"),
        line("buy", "Loss on the price", "[Price of flat 1] - [Price of the resale]"),
        line("buy", "Return lost", "GROWTH([Own money]; [Return of my savings]; [Time before the resale]) - [Own money]"),
        line("buy", "Added by the user", "240"),
        line("rent", "Rents", "[Rent a month] * [Time before the resale]"),
    };
    const auto loan = [](int step, const char* name, const char* amount, const char* fees) {
        return ProjectUpgrade::OldLoan{step, QLatin1String(name), QStringLiteral("payment"), QLatin1String(amount), QStringLiteral("3,9 %"),
                                       QStringLiteral("0,30 %"), QStringLiteral("300"), QStringLiteral("12"), QLatin1String(fees),
                                       QStringLiteral("35 % * [#Monthly income]"), step == 1 ? QDate() : QDate(2060, 1, 1)};
    };
    old.loans = {loan(1, "Loan 1", "([#Total costs] - [#Total funding] - [Own money]) / (1 - [Loan fees])", "[Loan fees] * [Loan 1.amount]"),
                 loan(2, "Loan 2", "([#Total costs 2] - [#Total funding 2]) / (1 - [Loan fees])", "[Loan fees] * [Loan 2.amount]")};
    const QString script = ProjectUpgrade::scriptOf(old);
    Data::Project project = ProjectScript::make(script);
    QVERIFY2(project.problems.isEmpty(), qPrintable(script));
    QCOMPARE(project.events.size(), qsizetype(3));
    QCOMPARE(project.events.first().name, QStringLiteral("Flat 1"));
    QCOMPARE(project.events.first().date, old.date);
    QVERIFY(project.loans.first().automatic() && project.loans.last().automatic());

    ProjectSheet::Outside outside;
    outside.today = QDate(2026, 12, 28);
    outside.averageReturn = 0.05;
    for (const double savings : {0.0, 40000.0}) {
        outside.savings = {savings};
        const ProjectSheet sheet(project, outside);
        for (const Data::ProjectLine& entry : project.lines) {
            QVERIFY2(sheet.line(entry.id).ok(), qPrintable(entry.name + QStringLiteral(": ") + sheet.line(entry.id).error));
        }
        const ProjectSheet::LoanValue first = sheet.loan(project.loans.first().id);
        const ProjectSheet::LoanValue second = sheet.loan(project.loans.last().id);
        QCOMPARE(sheet.total(Data::ProjectSection::Cost, 1).number, 242500.0);
        QCOMPARE(sheet.total(Data::ProjectSection::Cost, 3).number, 238500.0);
        if (savings == 0) {
            // As the version before this one.
            QCOMPARE(std::round(first.loan.amount), 245445.0);
            QCOMPARE(std::round(first.loan.payment * 100) / 100, 1343.40);
            QCOMPARE(std::round(second.loan.amount), 270675.0);
            QCOMPARE(std::round(second.loan.payment * 100) / 100, 1481.49);
        }
        // The cost of buying: the sum of the formulas of before.
        double buy = 0;
        for (const ProjectUpgrade::OldLine& entry : std::as_const(old.lines)) {
            if (entry.section == QLatin1String("buy")) {
                Data::Project other = project;
                other.lines.append({9999, Data::ProjectSection::Result, 0, QStringLiteral("old"),
                                    QString(entry.formula).replace(QStringLiteral("Works = #1"), QStringLiteral("Works 1")), Data::ProjectUnit::Money});
                const ProjectSheet::Value value = ProjectSheet(other, outside).line(9999);
                QVERIFY2(value.ok(), qPrintable(entry.name + QStringLiteral(": ") + value.error));
                buy += value.number;
            }
        }
        const ProjectSheet::Comparison comparison = sheet.comparison();
        QVERIFY2(comparison.error.isEmpty(), qPrintable(comparison.error));
        QCOMPARE(comparison.months, 24);
        QVERIFY2(std::abs(comparison.buy - buy) < 0.01, qPrintable(QStringLiteral("%1, not %2").arg(comparison.buy).arg(buy)));
        QCOMPARE(comparison.other, 950.0 * 24);
    }
    ProjectSheet moved(project, outside);
    moved.setHolding(60);
    QCOMPARE(moved.comparison().months, 60);
    QCOMPARE(moved.month(3).number, moved.month(1).number + 60);

    // A sheet that the user wrote: each line is still there.
    ProjectUpgrade::OldProject own;
    own.name = QStringLiteral("Trip");
    own.lines = {line("cost", "Plane", ""), line("rent", "Other", "2 * [Plane]"), line("buy", "Lost", "3"), line("result", "Total (number)", "[#Total costs]", "percent")};
    own.loans = {{1, QStringLiteral("L"), QStringLiteral("rate"), QStringLiteral("[Plane]"), QStringLiteral("9"), QString(), QStringLiteral("12"),
                  QStringLiteral("50"), QString(), QString(), {}}};
    project = ProjectScript::make(ProjectUpgrade::scriptOf(own));
    QVERIFY(project.problems.isEmpty());
    QCOMPARE(project.lines.size(), qsizetype(4));
    QVERIFY(project.loans.first().unknown == Data::LoanUnknown::Rate);
    QCOMPARE(project.loans.first().amount, QStringLiteral("[Plane]"));
}

namespace {

Data::Transaction paid(int id, const QDate& date, const char* name, double debit)
{
    Data::Transaction transaction = row(id, 1, date, debit, 0.0);
    transaction.name = QString::fromUtf8(name);
    return transaction;
}

} // namespace

void CalcTest::regularPaymentsMoveWithTheWeekends()
{
    // A rent due on the 1st: Saturday 1 August 2026 → Monday 3. Sunday 1
    // November is a public holiday → Monday 2. The price of the subscription
    // goes up. The two months of the gym have the same amount: enough.
    const QVector<Data::Transaction> rows = {
        paid(1, QDate(2026, 8, 3), "PRLV LOYER SCI DU PARC", 980.0),
        paid(2, QDate(2026, 9, 1), "PRLV LOYER SCI DU PARC", 980.0),
        paid(3, QDate(2026, 10, 1), "PRLV LOYER SCI DU PARC", 980.0),
        paid(4, QDate(2026, 11, 2), "PRLV LOYER SCI DU PARC", 980.0),
        paid(5, QDate(2026, 9, 14), "CARTE 14/09 NETFLIX.COM", 13.49),
        paid(6, QDate(2026, 10, 14), "CARTE 14/10 NETFLIX.COM", 13.49),
        paid(7, QDate(2026, 11, 16), "CARTE 16/11 NETFLIX.COM", 14.99),
        paid(8, QDate(2026, 10, 5), "BASIC FIT", 24.99),
        paid(9, QDate(2026, 11, 5), "BASIC FIT", 24.99),
        // Two months with two amounts: not enough yet.
        paid(10, QDate(2026, 10, 8), "ORANGE", 20.0),
        paid(11, QDate(2026, 11, 8), "ORANGE", 21.0),
    };
    const QVector<RegularCalc::Series> found = RegularCalc::detect(RegularCalc::paymentsOf(rows), {});
    QCOMPARE(found.size(), qsizetype(3)); // the largest first
    QCOMPARE(found.at(0).payments.size(), qsizetype(4));
    QCOMPARE(found.at(0).operation.amountCents, qint64(98000));
    QCOMPARE(found.at(0).nextDate, QDate(2026, 12, 2));
    QCOMPARE(found.at(1).operation.amountCents, qint64(2499));
    QCOMPARE(found.at(2).payments.size(), qsizetype(3));
    QCOMPARE(found.at(2).operation.amountCents, qint64(1499)); // the last price
    for (const RegularCalc::Series& series : found) {
        QCOMPARE(series.operation.periodMonths, 1);
    }
}

void CalcTest::regularPaymentsOfAYearAndOfAQuarter()
{
    const QVector<Data::Transaction> rows = {
        paid(1, QDate(2025, 10, 3), "ASSURANCE MAIF", 240.0),
        paid(2, QDate(2026, 10, 12), "ASSURANCE MAIF", 252.0),
        paid(3, QDate(2026, 5, 20), "EAU DE LYON", 60.0),
        paid(4, QDate(2026, 8, 24), "EAU DE LYON", 66.0),
        paid(5, QDate(2026, 11, 20), "EAU DE LYON", 58.0),
        // One payment only: nothing to compare with.
        paid(6, QDate(2026, 3, 1), "CARTE AMAZON PRIME", 69.90),
    };
    const QVector<RegularCalc::Series> found = RegularCalc::detect(RegularCalc::paymentsOf(rows), {});
    QCOMPARE(found.size(), qsizetype(2));
    QCOMPARE(found.at(0).operation.periodMonths, 12);
    QCOMPARE(RegularCalc::monthlyCents(found.at(0).operation.amountCents, 12), qint64(2100));
    QCOMPARE(found.at(1).operation.periodMonths, 3);
}

void CalcTest::shoppingIsNotRegular()
{
    QVector<Data::Transaction> rows;
    int id = 1;
    // Each week, 40 to 48: there is always one near the same day of the month.
    for (QDate day(2026, 6, 3); day < QDate(2026, 12, 1); day = day.addDays(7)) {
        rows.append(paid(id, day, "CARREFOUR MARKET", 40.0 + (id * 3 % 9)));
        ++id;
    }
    // A subscription at a shop where the user also buys other things.
    for (int month = 6; month <= 11; ++month) {
        rows.append(paid(id++, QDate(2026, month, 18), "AMAZON", 6.99));
        rows.append(paid(id++, QDate(2026, month, 2 + month), "AMAZON", 7.10 + (month * 0.05)));
        rows.append(paid(id++, QDate(2026, month, 22), "AMAZON", 5.0 * month));
    }
    // It stopped in August, and the account has later rows.
    for (int month = 5; month <= 8; ++month) {
        rows.append(paid(id++, QDate(2026, month, 9), "CANAL PLUS", 22.99));
    }
    // The credit side of an internal transfer.
    for (int month = 9; month <= 11; ++month) {
        Data::Transaction received = row(id++, 1, QDate(2026, month, 5), 0.0, 300.0, 1);
        received.name = QStringLiteral("DEPUIS COMPTE COURANT");
        rows.append(received);
    }
    // The round-ups of a subscription.
    for (int month = 9; month <= 11; ++month) {
        Data::Transaction roundUp = row(id++, 1, QDate(2026, month, 7), 0.51, 0.0, 1);
        roundUp.name = QStringLiteral("NETFLIX COM");
        roundUp.roundUp = true;
        rows.append(roundUp);
    }
    const QVector<RegularCalc::Series> found = RegularCalc::detect(RegularCalc::paymentsOf(rows), {});
    QCOMPARE(found.size(), qsizetype(1));
    QCOMPARE(found.first().operation.amountCents, qint64(699));
    QCOMPARE(found.first().payments.size(), qsizetype(6));
}

void CalcTest::regularAnswersAreNotSuggestedAgain()
{
    QVector<Data::Transaction> rows;
    for (int month = 8; month <= 11; ++month) {
        rows.append(paid(month, QDate(2026, month, 14), "SPOTIFY", 10.99));
    }
    const QVector<RegularCalc::Payment> payments = RegularCalc::paymentsOf(rows);
    QVector<RegularCalc::Series> found = RegularCalc::detect(payments, {});
    QCOMPARE(found.size(), qsizetype(1));
    Data::RegularOperation answer = found.first().operation;
    QVERIFY(RegularCalc::detect(payments, {answer}).isEmpty());
    answer.refused = true;
    QVERIFY(RegularCalc::detect(payments, {answer}).isEmpty());
    // Another account has its own answer.
    answer.accountId = 2;
    QCOMPARE(RegularCalc::detect(payments, {answer}).size(), qsizetype(1));
}

void CalcTest::regularOperationIsFollowed()
{
    // October is missing. The purchase of 11.50 is not a payment of the series.
    const QVector<Data::Transaction> rows = {
        paid(1, QDate(2026, 7, 14), "SPOTIFY", 10.99),
        paid(2, QDate(2026, 8, 14), "SPOTIFY", 10.99),
        paid(3, QDate(2026, 9, 14), "SPOTIFY", 10.99),
        paid(4, QDate(2026, 9, 25), "SPOTIFY", 11.50),
        paid(5, QDate(2026, 11, 16), "SPOTIFY", 12.14),
    };
    Data::RegularOperation operation;
    operation.accountId = 1;
    operation.pattern = QStringLiteral("SPOTIFY");
    operation.amountCents = 1099;
    operation.date = QDate(2026, 8, 14);
    RegularCalc::Series series = RegularCalc::follow(operation, RegularCalc::paymentsOf(rows));
    QCOMPARE(series.payments.size(), qsizetype(4));
    QCOMPARE(series.payments.last().id, 5);
    QCOMPARE(series.nextDate, QDate(2026, 12, 16));
    QVERIFY(series.active);

    // The account has data long after the expected payment: it has stopped.
    QVector<Data::Transaction> later = rows;
    later.append(paid(6, QDate(2026, 12, 30), "BOULANGERIE", 3.0));
    series = RegularCalc::follow(operation, RegularCalc::paymentsOf(later));
    QVERIFY(!series.active);

    // The transactions were cleared.
    series = RegularCalc::follow(operation, {});
    QVERIFY(series.payments.isEmpty() && !series.active);
}

namespace {
QVector<CashFlowCalc::Part> parts(const QVector<double>& values)
{
    const QStringList kNames = {QStringLiteral("Rent"), QStringLiteral("Groceries"), QStringLiteral("Transport"),
                                QStringLiteral("Utilities"), QStringLiteral("Leisure"), QStringLiteral("Other")};
    QVector<CashFlowCalc::Part> result;
    for (qsizetype i = 0; i < values.size(); ++i) {
        result.append(CashFlowCalc::Part{kNames.at(i), values.at(i), QStringLiteral("#ffffff")});
    }
    return result;
}
} // namespace

void CalcTest::moneyFlowTotalsMatchWithAnOverspend()
{
    // 2 300 € spent with an income of 2 000 €: 300 € come from the savings.
    const CashFlowCalc::FlowSides sides = CashFlowCalc::moneyFlow(2000.0, parts({950, 450, 150, 180, 320, 250}));

    QCOMPARE(total(sides.inputs), 2300.0);
    QCOMPARE(total(sides.outputs), 2300.0);
    QCOMPARE(names(sides.inputs), QStringList({QStringLiteral("Income"), QStringLiteral("Overspend")}));
    QCOMPARE(sides.inputs.last().toMap().value(QStringLiteral("value")).toDouble(), 300.0);
    QVERIFY(!names(sides.outputs).contains(QStringLiteral("Savings")));
}

void CalcTest::moneyFlowSavesTheLeftover()
{
    const CashFlowCalc::FlowSides sides = CashFlowCalc::moneyFlow(3000.0, parts({950, 450, 150, 180, 320, 250}));

    QCOMPARE(total(sides.inputs), 3000.0);
    QCOMPARE(total(sides.outputs), 3000.0);
    QCOMPARE(names(sides.inputs), QStringList({QStringLiteral("Income")}));
    QCOMPARE(names(sides.outputs).last(), QStringLiteral("Savings"));
    QCOMPARE(sides.outputs.last().toMap().value(QStringLiteral("value")).toDouble(), 700.0);

    // A negative value is not drawn, and not counted.
    const CashFlowCalc::FlowSides refund = CashFlowCalc::moneyFlow(1000.0, parts({950, -100, 0, 0, 0, 0}));
    QCOMPARE(total(refund.inputs), 1000.0);
    QCOMPARE(total(refund.outputs), 1000.0);
    QCOMPARE(names(refund.outputs), QStringList({QStringLiteral("Rent"), QStringLiteral("Savings")}));
}

void CalcTest::rollingAverageStartsAtTheThirdMonth()
{
    // 100, 200, 300, … of spending in the 12 months.
    const QDate today(2026, 11, 4);
    QVector<Data::Transaction> rows;
    for (int m = 0; m < CashFlowCalc::kMonths; ++m) {
        rows.append(row(m + 1, 1, QDate(2025, 12, 10).addMonths(m), 100.0 * (m + 1), 0.0));
    }
    const CashFlowCalc::Result result = CashFlowCalc::compute(rows, today);
    QCOMPARE(result.months.first(), QDate(2025, 12, 1));
    QCOMPARE(result.months.last(), QDate(2026, 11, 1));
    QCOMPARE(result.spendingCents.first(), qint64(10000));
    QCOMPARE(result.rolling.size(), qsizetype(10));
    QCOMPARE(result.rolling.first(), 200.0); // (100 + 200 + 300) / 3
    QCOMPARE(result.rolling.last(), 1100.0); // (1000 + 1100 + 1200) / 3
}

void CalcTest::cashFlowLeavesTheTransfersOut()
{
    // #210: a transfer to the Livret A is not spending; a row older than the
    // 12 months is not counted; the 6th category and after go to "Other".
    const QDate today(2026, 11, 4);
    Data::Transaction salary = row(1, 1, QDate(2026, 11, 1), 0.0, 2500.0);
    salary.category = QStringLiteral("Income");
    Data::Transaction toLivret = row(2, 1, QDate(2026, 11, 2), 1000.0, 0.0, 2);
    QVector<Data::Transaction> rows = {salary, toLivret, row(3, 1, QDate(2025, 11, 30), 999.0, 0.0)};
    const QStringList categories = {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"),
                                    QStringLiteral("D"), QStringLiteral("E"), QStringLiteral("F"),
                                    QStringLiteral("G")};
    for (qsizetype i = 0; i < categories.size(); ++i) {
        Data::Transaction spent = row(int(10 + i), 1, QDate(2026, 11, 3), 70.0 - (10.0 * double(i)), 0.0);
        spent.category = categories.at(i);
        rows.append(spent);
    }
    const CashFlowCalc::Result result = CashFlowCalc::compute(rows, today);
    QCOMPARE(result.incomeCents.last(), qint64(250000));
    QCOMPARE(result.spendingCents.last(), qint64(28000)); // 70 + 60 + … + 10, no transfer
    QCOMPARE(result.spendingCents.first(), qint64(0));    // 30/11/2025 is before the 12 months
    QCOMPARE(result.stackedNames, QStringList({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"),
                                               QStringLiteral("D"), QStringLiteral("E"), QStringLiteral("Other")}));
    QCOMPARE(result.stackedCents.at(5).last(), qint64(3000)); // F (20) + G (10)
    QCOMPARE(result.biggest.last().size(), qsizetype(CashFlowCalc::kBiggestRows));
    QCOMPARE(result.biggest.last().first().category, QStringLiteral("A"));
}

namespace {
Data::AssetOperation op(int id, const QDate& date, Data::AssetOperationKind kind, double quantity, double price,
                        double fees = 0)
{
    Data::AssetOperation operation;
    operation.id = id;
    operation.assetId = 1;
    operation.date = date;
    operation.kind = kind;
    operation.quantity = quantity;
    operation.unitPrice = price;
    operation.fees = fees;
    return operation;
}
} // namespace

void CalcTest::monthlyPerformanceLeavesTheDepositOut()
{
    // 10 100 € → 10 600 € with a deposit of 250 €: a gain of 250 € on 10 350 €.
    const double gain = InvestmentCalc::performancePercent(1010000, 1060000, 25000);
    QVERIFY2(qAbs(gain - (250.0 / 10350.0 * 100.0)) < 1e-9, qPrintable(QString::number(gain)));
    // 10 600 € → 10 200 € with a deposit of 250 €: a loss on top of the deposit.
    const double loss = InvestmentCalc::performancePercent(1060000, 1020000, 25000);
    QVERIFY2(qAbs(loss - (-650.0 / 10850.0 * 100.0)) < 1e-9, qPrintable(QString::number(loss)));
    // No money at work: 0, not a division by 0.
    QCOMPARE(InvestmentCalc::performancePercent(0, 0, 0), 0.0);
}

void CalcTest::monthlyGainsLeaveTheDepositOut()
{
    using Kind = Data::AssetOperationKind;
    Data::InvestmentAsset asset;
    asset.operations = {op(1, QDate(2025, 12, 10), Kind::Buy, 10, 100),   // 1 000 €
                        op(2, QDate(2026, 1, 20), Kind::Price, 0, 110),   // +100 €
                        op(3, QDate(2026, 2, 10), Kind::Buy, 5, 110),     // new money, no gain
                        op(4, QDate(2026, 3, 5), Kind::Price, 0, 104)};   // 15 × -6 €
    const QDate today(2026, 3, 15);
    // January counts from the end of December, March stops today.
    const QVector<qint64> gains = InvestmentCalc::monthlyGainCents({asset}, QDate(2026, 1, 1), today);
    QCOMPARE(gains, QVector<qint64>({10000, 0, -9000}));
    // A period that starts later: only the months of the period.
    QCOMPARE(InvestmentCalc::monthlyGainCents({asset}, QDate(2026, 3, 1), today), QVector<qint64>({-9000}));
}

void CalcTest::annualizedReturnOfOneBuyIsItsYearlyGrowth()
{
    // 1 000 € on 1 Jan 2025, worth 1 210 € two years later: 10 % a year.
    const QDate end(2027, 1, 1);
    const double rate = InvestmentCalc::annualizedReturnPercent({{QDate(2025, 1, 1), 100000}}, end, 121000);
    QVERIFY2(qAbs(rate - 10.0) < 0.05, qPrintable(QString::number(rate)));
    // A second buy of 1 000 € one year later: at 10 % a year the whole would be
    // worth 1 210 + 1 100 = 2 310 €. At 2 200 € the rate is lower.
    const double lower = InvestmentCalc::annualizedReturnPercent(
        {{QDate(2025, 1, 1), 100000}, {QDate(2026, 1, 1), 100000}}, end, 220000);
    QVERIFY(lower > 0 && lower < 10.0);
    // A sell gives money back: 1 000 € in, 600 € out after a year, 550 € left
    // a year later. At 10 % a year: 1 000 × 1.21 = 600 × 1.1 + 550.
    const double withSell = InvestmentCalc::annualizedReturnPercent(
        {{QDate(2025, 1, 1), 100000}, {QDate(2026, 1, 1), -60000}}, end, 55000);
    QVERIFY2(qAbs(withSell - 10.0) < 0.1, qPrintable(QString::number(withSell)));
    // The flows of the buys and the sells, with their fees; not the prices.
    Data::InvestmentAsset asset;
    asset.operations = {op(1, QDate(2025, 1, 1), Data::AssetOperationKind::Buy, 10, 100, 1),
                        op(2, QDate(2025, 6, 1), Data::AssetOperationKind::Price, 0, 110),
                        op(3, QDate(2026, 1, 1), Data::AssetOperationKind::Sell, 4, 120, 2)};
    const QVector<InvestmentCalc::CashFlow> flows = InvestmentCalc::cashFlows({asset});
    QCOMPARE(flows.size(), 2);
    QCOMPARE(flows.at(0).cents, 100100);
    QCOMPARE(flows.at(1).cents, -47800);
}

void CalcTest::annualizedReturnNeedsEnoughTime()
{
    const QDate end(2027, 1, 1);
    QVERIFY(std::isnan(InvestmentCalc::annualizedReturnPercent({}, end, 0)));
    QVERIFY(std::isnan(InvestmentCalc::annualizedReturnPercent({{end.addDays(-30), 100000}}, end, 105000)));
}

void CalcTest::unitsAreExactWithFractions()
{
    // Three buys of 0.1 unit, then a sell of 0.3: 0 units left, not 5.5e-17.
    Data::InvestmentAsset asset;
    asset.operations = {
        op(1, QDate(2026, 1, 5), Data::AssetOperationKind::Buy, 0.1, 100.0),
        op(2, QDate(2026, 1, 6), Data::AssetOperationKind::Buy, 0.1, 100.0),
        op(3, QDate(2026, 1, 7), Data::AssetOperationKind::Buy, 0.1, 100.0),
    };
    QCOMPARE(InvestmentCalc::positionAt(asset, QDate(2026, 1, 7)).units, qint64(30000000));
    asset.operations.append(op(4, QDate(2026, 1, 8), Data::AssetOperationKind::Sell, 0.3, 110.0));
    const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, QDate(2026, 1, 8));
    QCOMPARE(position.units, qint64(0));
    QCOMPARE(position.costCents, qint64(0));
    QCOMPARE(position.realizedCents, qint64(300)); // 33 € - 30 €
    // 8 decimals are kept; the 9th is rounded.
    QCOMPARE(InvestmentCalc::toUnits(0.123456789), qint64(12345679));
    QVERIFY(!InvestmentCalc::isValidQuantity(0.000000004));
    QVERIFY(InvestmentCalc::isValidQuantity(0.00000001));
}

void CalcTest::averageCostStaysAfterASell()
{
    // 10 units at 50 € + 5 € of fees, 10 units at 70 € + 5 €: 1 210 €, 60.50 € a unit.
    Data::InvestmentAsset asset;
    asset.operations = {
        op(1, QDate(2026, 2, 1), Data::AssetOperationKind::Buy, 10, 50.0, 5.0),
        op(2, QDate(2026, 3, 1), Data::AssetOperationKind::Buy, 10, 70.0, 5.0),
        op(3, QDate(2026, 4, 1), Data::AssetOperationKind::Sell, 5, 80.0, 2.0),
    };
    const InvestmentCalc::Position before = InvestmentCalc::positionAt(asset, QDate(2026, 3, 31));
    QCOMPARE(before.costCents, qint64(121000));
    QCOMPARE(before.averageCost(), 60.5);
    // A sell of 5 units at 80 € - 2 €: 398 € received, the cost of 5 units is 302.50 €.
    const InvestmentCalc::Position after = InvestmentCalc::positionAt(asset, QDate(2026, 4, 1));
    QCOMPARE(after.units, qint64(15) * InvestmentCalc::kUnitsPerUnit);
    QCOMPARE(after.averageCost(), 60.5);
    QCOMPARE(after.costCents, qint64(90750));
    QCOMPARE(after.realizedCents, qint64(39800 - 30250));
    QCOMPARE(after.investedCents, qint64(121000 - 39800));
    QCOMPARE(after.valueCents, qint64(120000));                       // 15 × 80 €, the price of the sell
    QCOMPARE(after.unrealizedCents(), qint64(120000 - 90750));
    // Before the first buy: nothing.
    QCOMPARE(InvestmentCalc::positionAt(asset, QDate(2026, 1, 31)).valueCents, qint64(0));
}

void CalcTest::onlinePricesReplaceTheEnteredPrices()
{
    Data::InvestmentAsset asset;
    asset.operations = {
        op(1, QDate(2026, 5, 1), Data::AssetOperationKind::Buy, 2, 100.0),
        op(2, QDate(2026, 5, 20), Data::AssetOperationKind::Price, 0, 500.0),
        op(3, QDate(2026, 6, 10), Data::AssetOperationKind::Price, 0, 130.0),
    };
    asset.onlinePrices = {{QDate(2026, 5, 4), 101.0}, {QDate(2026, 5, 15), 110.0}, {QDate(2026, 6, 1), 120.0}};
    const auto value = [&asset](const QDate& date) { return InvestmentCalc::positionAt(asset, date).valueCents; };
    QCOMPARE(value(QDate(2026, 5, 2)), qint64(20000));  // before the first online price: the buy
    QCOMPARE(value(QDate(2026, 5, 14)), qint64(20200));
    QCOMPARE(value(QDate(2026, 5, 20)), qint64(22000)); // not the price of 500
    QCOMPARE(InvestmentCalc::positionAt(asset, QDate(2026, 5, 20)).priceDate, QDate(2026, 5, 15));
    QCOMPARE(value(QDate(2026, 6, 9)), qint64(24000));
    QCOMPARE(value(QDate(2026, 6, 10)), qint64(26000)); // after the last online price
    QCOMPARE(value(QDate(2026, 4, 30)), qint64(0));

    QVERIFY(!InvestmentCalc::farFromOnline(asset.operations, asset.onlinePrices)); // a typed price does not count
    asset.operations.append(op(4, QDate(2026, 6, 2), Data::AssetOperationKind::Buy, 1, 169.0));
    const auto gap = InvestmentCalc::farFromOnline(asset.operations, asset.onlinePrices);
    QVERIFY(gap.has_value());
    QCOMPARE(gap->date, QDate(2026, 6, 2));
    QCOMPARE(gap->online, 120.0);
    asset.operations.last().unitPrice = 0; // a gift
    QVERIFY(!InvestmentCalc::farFromOnline(asset.operations, asset.onlinePrices));
}

void CalcTest::priceUpdateWinsOverTheTradeOfTheSameDay()
{
    Data::InvestmentAsset asset;
    asset.operations = {
        op(5, QDate(2026, 5, 10), Data::AssetOperationKind::Price, 0, 101.0), // entered before the buy
        op(6, QDate(2026, 5, 10), Data::AssetOperationKind::Buy, 2, 100.0),
        op(7, QDate(2026, 6, 30), Data::AssetOperationKind::Price, 0, 120.123456),
    };
    QCOMPARE(InvestmentCalc::positionAt(asset, QDate(2026, 5, 10)).valueCents, qint64(20200));
    QCOMPARE(InvestmentCalc::positionAt(asset, QDate(2026, 6, 29)).valueCents, qint64(20200));
    const InvestmentCalc::Position june = InvestmentCalc::positionAt(asset, QDate(2026, 6, 30));
    QCOMPARE(june.valueCents, qint64(24025)); // 240.246912 €
    QCOMPARE(june.priceDate, QDate(2026, 6, 30));
}

void CalcTest::sellOfTooManyUnitsIsRefused()
{
    QVector<Data::AssetOperation> operations = {
        op(1, QDate(2026, 1, 1), Data::AssetOperationKind::Buy, 1.5, 10.0),
        op(2, QDate(2026, 2, 1), Data::AssetOperationKind::Sell, 1.5, 12.0),
    };
    QVERIFY(InvestmentCalc::unitsNeverNegative(operations));
    // A sell before the buy that it needs.
    operations.append(op(3, QDate(2025, 12, 31), Data::AssetOperationKind::Sell, 0.5, 9.0));
    QVERIFY(!InvestmentCalc::unitsNeverNegative(operations));
    // A buy and a sell on the same day: the buy comes first.
    const QVector<Data::AssetOperation> sameDay = {
        op(9, QDate(2026, 3, 1), Data::AssetOperationKind::Sell, 1, 10.0),
        op(8, QDate(2026, 3, 1), Data::AssetOperationKind::Buy, 1, 10.0),
    };
    QVERIFY(InvestmentCalc::unitsNeverNegative(sameDay));
}

void CalcTest::accountWithAssetsIsWorthItsAssets()
{
    // The account has a valuation of 9 999 € too: its assets win.
    NetWorthCalc::AccountHistory account;
    account.accountId = 1;
    account.checkpoints = {Data::AccountBalanceCheckpoint{1, 1, QDate(2026, 1, 31), 9999.0, QString()}};
    Data::InvestmentAsset etf;
    etf.operations = {op(1, QDate(2026, 2, 1), Data::AssetOperationKind::Buy, 3.25, 100.0),
                      op(2, QDate(2026, 3, 1), Data::AssetOperationKind::Price, 0, 110.0)};
    Data::InvestmentAsset share;
    share.operations = {op(3, QDate(2026, 2, 15), Data::AssetOperationKind::Buy, 2, 40.0)};
    account.assets = {etf, share};
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 1, 31)), qint64(0));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 2, 20)), qint64(32500 + 8000));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 1)), qint64(35750 + 8000));
    const InvestmentCalc::Totals totals = InvestmentCalc::totalsAt(account.assets, QDate(2026, 3, 1));
    QCOMPARE(totals.investedCents, qint64(40500));
    QCOMPARE(totals.gainCents(), qint64(3250));
    QCOMPARE(InvestmentCalc::firstDate(account.assets), QDate(2026, 2, 1));
}

void CalcTest::moneyIsRoundedBeforeItsSign()
{
    QCOMPARE(Fmt::money(-1e-12, true), nb("+0,00_€"));
    QCOMPARE(Fmt::money(-0.004), nb("0,00_€"));
    QCOMPARE(Fmt::money(-0.006), nb("-0,01_€"));
    QCOMPARE(Fmt::money(19.99), nb("19,99_€"));
    QCOMPARE(Fmt::money(0.999), nb("1,00_€"));
    QCOMPARE(Fmt::money(-1234567.891), nb("-1_234_567,89_€"));
    QCOMPARE(Fmt::money(80.5, true), nb("+80,50_€"));
}

void CalcTest::moneyOfNotANumberIsADash()
{
    QCOMPARE(Fmt::money(std::numeric_limits<double>::quiet_NaN()), QStringLiteral("—"));
    QCOMPARE(Fmt::money(std::numeric_limits<double>::infinity()), QStringLiteral("—"));
    QCOMPARE(Fmt::money(-std::numeric_limits<double>::infinity(), true), QStringLiteral("—"));
    QCOMPARE(Fmt::money(1e300), QStringLiteral("—"));
}

void CalcTest::moneyUsesTheGivenCurrency()
{
    QCOMPARE(Fmt::money(80.5, Fmt::Currency::USD), nb("80,50_$"));
    QCOMPARE(Fmt::money(-80.5, Fmt::Currency::USD, true), nb("-80,50_$"));
    QCOMPARE(Fmt::money(80.5, Fmt::Currency::EUR), nb("80,50_€"));
    QCOMPARE(Fmt::currencyFromCode(QStringLiteral("USD")), Fmt::Currency::USD);
    QCOMPARE(Fmt::currencyFromCode(QStringLiteral("usd")), Fmt::Currency::USD);
    QCOMPARE(Fmt::currencyFromCode(QStringLiteral("EUR")), Fmt::Currency::EUR);
    QCOMPARE(Fmt::currencyFromCode(QString()), Fmt::Currency::EUR);
    QCOMPARE(Fmt::currencySymbol(Fmt::Currency::USD), QStringLiteral("$"));
}

void CalcTest::centsAreRoundedHalfAwayFromZero()
{
    QCOMPARE(Money::toCents(19.99), qint64(1999));
    QCOMPARE(Money::toCents(-86.4), qint64(-8640));
    QCOMPARE(Money::toCents(1.006), qint64(101));
    QCOMPARE(Money::toCents(-2.004), qint64(-200));
    QCOMPARE(Money::toCents(0.125), qint64(13));   // 0.125 is exact in a double
    QCOMPARE(Money::toCents(-0.125), qint64(-13));
    QCOMPARE(Money::toCents(0.00999999999999995), qint64(1));
    QVERIFY(Money::fromCents(-8640) == -86.4);
    // The same cents as Fmt::money().
    QCOMPARE(Fmt::money(Money::roundToCents(0.125)), nb("0,13_€"));
}

void CalcTest::sumOfCentsIsExact()
{
    // The example of #33: 0.10 + 0.20 is not 0.30 in a double, so a check
    // with a tolerance of 0.01 took a gap of one cent for no gap.
    const double sum = 0.10 + 0.20;
    QVERIFY(sum != 0.30);
    QVERIFY(std::abs(0.31 - sum) < 0.01);
    const qint64 gap = Money::toCents(0.31) - (Money::toCents(0.10) + Money::toCents(0.20));
    QCOMPARE(gap, qint64(1));
    QCOMPARE(Money::toCents(0.30) - (Money::toCents(0.10) + Money::toCents(0.20)), qint64(0));
    QVERIFY(Money::roundToCents(sum) == 0.30); // exact, not a fuzzy QCOMPARE
}

void CalcTest::onlyValidAmountsAreRounded()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    QVERIFY(Money::isValid(0.0));
    QVERIFY(Money::isValid(Money::kMaxAmount));
    QVERIFY(Money::isValid(-Money::kMaxAmount));
    QVERIFY(!Money::isValid(nan));
    QVERIFY(!Money::isValid(infinity));
    QVERIFY(!Money::isValid(2e13));
    // An amount that is not valid stays as it is, so that Database refuses it.
    QVERIFY(std::isnan(Money::roundToCents(nan)));
    QVERIFY(Money::roundToCents(2e13 + 0.004) == 2e13 + 0.004);
    QVERIFY(Money::roundToCents(-infinity) == -infinity);
    // toCents() has a result for every value: 0 for NaN, the limit for larger.
    QCOMPARE(Money::toCents(nan), qint64(0));
    QCOMPARE(Money::toCents(infinity), qint64(1'000'000'000'000'000));
    QCOMPARE(Money::toCents(-1e300), qint64(-1'000'000'000'000'000));
}

void CalcTest::centsSurviveARoundTrip()
{
    // Up to kMaxAmount, an amount rounded to the cent gives back its cents:
    // the migration keeps the fingerprints (TransactionsTable::fingerprint()).
    const std::array<qint64, 8> cents = {
        1, -1, 30, 1999, 123'456'789, -987'654'321'012, 999'999'999'999'999, -1'000'000'000'000'000,
    };
    for (const qint64 value : cents) {
        const double amount = Money::fromCents(value);
        QCOMPARE(Money::toCents(amount), value);
        QCOMPARE(Money::toCents(Money::roundToCents(amount)), value);
        QVERIFY(Money::roundToCents(amount) == amount);
    }
    for (qint64 value = -100'000; value <= 100'000; value += 7) {
        QCOMPARE(Money::toCents(Money::fromCents(value)), value);
    }
}

void CalcTest::transferIsADebitAndACreditOfTheNetWorth()
{
    // Account 1: checking, 2: Livret A, 3: a joint account outside the net worth.
    const QSet<int> scope = {1, 2};
    const QDate day(2026, 3, 10);
    const QVector<Data::Transaction> rows = {
        row(1, 1, day, 500.0, 0.0),                // checking → Livret A, two days later
        row(2, 2, day.addDays(2), 0.0, 500.0),
        row(3, 1, day, 80.0, 0.0),                 // to the joint account: spending
        row(4, 3, day, 0.0, 80.0),
        row(5, 1, day, 40.0, 0.0),                 // 3 days apart: not suggested
        row(6, 2, day.addDays(3), 0.0, 40.0),
        row(7, 1, day, 25.0, 0.0),                 // same account: not a transfer
        row(8, 1, day, 0.0, 25.0),
        row(9, 1, day, 300.0, 0.0, Data::kNotATransfer), // the user said no
        row(10, 2, day, 0.0, 300.0),
        row(11, 1, day, 12.34, 0.0),               // more than 1 % apart
        row(12, 2, day, 0.0, 12.50),
        row(13, 1, day, 9000.0, 0.0),              // the Livret A started with it: no other side
        row(14, 2, day, 0.0, 9000.0, Data::kStartingBalance),
    };
    const QVector<TransferMatcher::Pair> pairs = TransferMatcher::find(rows, {}, scope);
    QCOMPARE(pairs.size(), qsizetype(1));
    QCOMPARE(pairs.first().from.id, 1);
    QCOMPARE(pairs.first().to.id, 2);
    QCOMPARE(pairs.first().days, 2);
    QCOMPARE(pairs.first().gapCents, qint64(0));
    // A wider window finds the 3-day pair too.
    QCOMPARE(TransferMatcher::find(rows, {}, scope, {}, 3).size(), qsizetype(2));
}

void CalcTest::transferPairsTakeTheSmallestGap()
{
    // Two debits of 100 and two credits of 100: each row is in one pair, and
    // the closest dates go together.
    const QSet<int> scope = {1, 2};
    const QDate day(2026, 5, 1);
    QVector<Data::Transaction> rows = {
        row(1, 1, day, 100.0, 0.0),
        row(2, 1, day.addDays(3), 100.0, 0.0),
        row(3, 2, day.addDays(1), 0.0, 100.0),
        row(4, 2, day.addDays(3), 0.0, 100.0),
    };
    QVector<TransferMatcher::Pair> pairs = TransferMatcher::find(rows, {}, scope);
    QCOMPARE(pairs.size(), qsizetype(2));
    QCOMPARE(pairs.at(0).from.id, 2); // same day
    QCOMPARE(pairs.at(0).to.id, 4);
    QCOMPARE(pairs.at(1).from.id, 1);
    QCOMPARE(pairs.at(1).to.id, 3);

    // The same amount comes before a closer date with another amount.
    rows = {
        row(1, 1, day, 100.0, 0.0),
        row(2, 2, day, 0.0, 99.5),
        row(3, 2, day.addDays(2), 0.0, 100.0),
    };
    pairs = TransferMatcher::find(rows, {}, scope);
    QCOMPARE(pairs.size(), qsizetype(1));
    QCOMPARE(pairs.first().to.id, 3);
    // That pair refused: the debit can still go with the other credit.
    pairs = TransferMatcher::find(rows, {}, scope, {{pairs.first().from, pairs.first().to}});
    QCOMPARE(pairs.size(), qsizetype(1));
    QCOMPARE(pairs.first().to.id, 2);
    QCOMPARE(pairs.first().gapCents, qint64(50));
}

void CalcTest::transferCanBeATrade()
{
    // Account 1: checking, 2: a PEA.
    const QSet<int> scope = {1, 2};
    const QDate day(2026, 6, 1);
    const auto trade = [](int id, const QDate& date, Data::AssetOperationKind kind, double quantity, double price,
                          double fees, int transferId = 0) {
        return Data::AssetTrade{{id, 1, date, kind, quantity, price, fees, transferId}, 2, QStringLiteral("ETF")};
    };
    using Kind = Data::AssetOperationKind;
    const QVector<Data::Transaction> rows = {
        row(1, 1, day, 500.0, 0.0),                    // paid the buy 1, 12.01 stay in cash
        row(2, 1, day.addDays(10), 0.0, 198.0),        // from the sell 2, less its fees
        row(3, 1, day.addDays(20), 100.0, 0.0, 3),     // marked by hand, no other side yet
        row(4, 1, day.addDays(30), 70.0, 0.0, 4),      // its other side is the buy 4
        row(5, 1, day.addDays(40), 500.0, 0.0),        // the buy 6 is too small
    };
    const QVector<Data::AssetTrade> trades = {
        trade(1, day.addDays(1), Kind::Buy, 3, 162.0, 1.99),
        trade(2, day.addDays(9), Kind::Sell, 1, 200.0, 2.0),
        trade(3, day.addDays(20), Kind::Buy, 1, 100.0, 0.0),
        trade(4, day.addDays(30), Kind::Buy, 1, 70.0, 0.0, 4),
        trade(5, day.addDays(30), Kind::Buy, 1, 70.0, 0.0),
        trade(6, day.addDays(40), Kind::Buy, 1, 470.0, 0.0),
        trade(7, day.addDays(40), Kind::Sell, 1, 470.0, 0.0), // a sell and a buy: no transaction
    };
    const QVector<TransferMatcher::Pair> pairs = TransferMatcher::find(rows, trades, scope);
    QCOMPARE(pairs.size(), qsizetype(3));
    QCOMPARE(pairs.at(0).from.id, 3);
    QVERIFY(pairs.at(0).to == (Data::TransferSide{Data::TransferSource::AssetOperation, 3}));
    QVERIFY(pairs.at(1).from == (Data::TransferSide{Data::TransferSource::AssetOperation, 2}));
    QVERIFY(pairs.at(1).to == (Data::TransferSide{Data::TransferSource::Transaction, 2}));
    QCOMPARE(pairs.at(1).gapCents, qint64(0));
    QCOMPARE(pairs.at(2).to.id, 1);
    QCOMPARE(pairs.at(2).gapCents, qint64(1201));
}

void CalcTest::roundUpsCompleteThePayments()
{
    const QDate day(2026, 4, 1);
    const QString toSavings = QStringLiteral("Round-up");
    const QVector<RoundUps::Row> rows = {
        {day, 1240, QStringLiteral("Baker")},
        {day, 60, toSavings},                        // 1: of the baker
        {day, 5000, QStringLiteral("Fuel")},         // a whole amount has no round-up
        {day, 60, QStringLiteral("Parking")},        // no payment is left for it
        {day.addDays(10), 0, QStringLiteral("Pay")}, // a credit
        {day.addDays(10), 35, toSavings},            // 5: of the 0.65 below, by its name
        {day.addDays(10), 65, QStringLiteral("Coffee")},
        {day.addDays(20), 990, QStringLiteral("Book")},
        {day.addDays(24), 10, toSavings},            // 4 days apart
        {day.addDays(30), 1250, QStringLiteral("A")},
        {day.addDays(30), 1250, QStringLiteral("B")}, // two payments: neither is a round-up
    };
    QCOMPARE(RoundUps::find(rows), (QSet<int>{1, 5}));
    QVERIFY(RoundUps::find({}).isEmpty());
}

void CalcTest::startingBalanceIsNotADeposit()
{
    // A Livret A typed from 5 January with 10 000 that were already there, then
    // a deposit of 200.
    NetWorthCalc::AccountHistory account;
    account.accountId = 1;
    account.rows = {
        row(1, 1, QDate(2026, 1, 5), 0.0, 10000.0, Data::kStartingBalance),
        row(2, 1, QDate(2026, 2, 5), 0.0, 200.0),
    };
    account.rows[0].balanceAfter = 10000.0;
    const QDate from(2026, 1, 1);
    const QDate to(2026, 3, 1);
    QCOMPARE(NetWorthCalc::flows({account}, from, to).incomeCents, qint64(20000));
    QCOMPARE(NetWorthCalc::startCents(account, from, to), qint64(1000000));
    SavingsCalc::PaidIn paid = SavingsCalc::paidIn(account);
    QCOMPARE(paid.centsAt(to), qint64(1020000));
    QCOMPARE(paid.addedCents(from, to), qint64(20000));
    QCOMPARE(paid.flows(to).size(), qsizetype(2));
    QCOMPARE(SavingsCalc::gainCents(account, paid, QDate(), to), qint64(0));
    QCOMPARE(CashFlowCalc::compute(account.rows, to).incomeCents.at(CashFlowCalc::kMonths - 3), qint64(0));

    // The same after another row: it counts once, on its day.
    account.rows = {
        row(1, 1, QDate(2026, 1, 3), 0.0, 50.0),
        row(2, 1, QDate(2026, 1, 5), 0.0, 10000.0, Data::kStartingBalance),
    };
    account.rows[0].balanceAfter = 50.0;
    paid = SavingsCalc::paidIn(account);
    QCOMPARE(NetWorthCalc::startCents(account, from, to), qint64(1000000));
    QCOMPARE(paid.centsAt(QDate(2026, 1, 4)), qint64(5000));
    QCOMPARE(paid.centsAt(to), qint64(1005000));
    QCOMPARE(paid.addedCents(from, to), qint64(5000));
    QCOMPARE(SavingsCalc::gainCents(account, paid, QDate(), to), qint64(0));
}

void CalcTest::valueBetweenTwoValuations()
{
    // An assurance vie: 10 000 on 01/31, a deposit of 500 on 02/10, then a
    // valuation of 11 200 on 03/31.
    NetWorthCalc::AccountHistory account;
    account.accountId = 1;
    account.checkpoints = {
        Data::AccountBalanceCheckpoint{1, 1, QDate(2026, 1, 31), 10000.0, QString()},
        Data::AccountBalanceCheckpoint{2, 1, QDate(2026, 3, 31), 11200.0, QString()},
    };
    Data::Transaction deposit = row(1, 1, QDate(2026, 2, 10), 0.0, 500.0);
    deposit.balanceAfter = 500.0; // the cash line of the statement: not the value
    account.rows = {deposit};
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 1, 15)), qint64(0)); // before anything
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 2, 9)), qint64(1000000));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 2, 15)), qint64(1050000));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 31)), qint64(1120000));
    // February and March: 500 deposited, so 700 of gains.
    const NetWorthCalc::Period period = NetWorthCalc::period({account}, QDate(2026, 2, 1), QDate(2026, 3, 31));
    QCOMPARE(period.changeCents(), qint64(120000));
    QCOMPARE(period.flows.savingsCents(), qint64(50000));
    QCOMPARE(period.gainsCents(), qint64(70000));

    // A checking account with no checkpoint: the balance before its first
    // row comes from that row.
    NetWorthCalc::AccountHistory checking;
    checking.accountId = 2;
    Data::Transaction first = row(2, 2, QDate(2026, 1, 5), 100.0, 0.0);
    first.balanceAfter = 1000.0;
    checking.rows = {row(3, 2, QDate(2026, 1, 20), 0.0, 2000.0), first};
    QCOMPARE(NetWorthCalc::valueCentsAt(checking, QDate(2026, 1, 4)), qint64(0));
    QCOMPARE(NetWorthCalc::valueCentsAt(checking, QDate(2026, 1, 5)), qint64(100000));
    QCOMPARE(NetWorthCalc::valueCentsAt(checking, QDate(2026, 1, 31)), qint64(300000));
}

namespace {
Data::Transaction bookedRow(int id, const QDate& date, double credit, double debit, double balanceAfter)
{
    Data::Transaction row;
    row.id = id;
    row.operationDate = date;
    row.confirmationDate = date;
    row.credit = credit;
    row.debit = debit;
    row.balanceAfter = balanceAfter;
    return row;
}
} // namespace

void CalcTest::moneyAlreadyThereIsTheStartOfAnAccount()
{
    const QDate from(2026, 1, 1);
    const QDate to(2026, 12, 31);
    // 8 000 on the account before its first row, then two deposits of 200.
    NetWorthCalc::AccountHistory livret;
    livret.rows = {bookedRow(1, QDate(2026, 3, 5), 200, 0, 8200), bookedRow(2, QDate(2026, 4, 5), 200, 0, 8400)};
    QCOMPARE(NetWorthCalc::startCents(livret, from, to), qint64(800000));
    QCOMPARE(NetWorthCalc::valueCentsAt(livret, to) - NetWorthCalc::startCents(livret, from, to), qint64(40000));
    // The data began before the period: the value before it.
    QCOMPARE(NetWorthCalc::startCents(livret, QDate(2026, 4, 1), to), qint64(820000));
    // The data begins after the period.
    QCOMPARE(NetWorthCalc::startCents(livret, from, QDate(2026, 2, 1)), qint64(0));
    // A really new account starts at 0: its first deposit counts.
    NetWorthCalc::AccountHistory fresh;
    fresh.rows = {bookedRow(1, QDate(2026, 3, 5), 200, 0, 200)};
    QCOMPARE(NetWorthCalc::startCents(fresh, from, to), qint64(0));
    // A first valuation is money already there.
    NetWorthCalc::AccountHistory valued;
    valued.checkpoints = {{1, 1, QDate(2026, 2, 1), 5000, {}}, {2, 1, QDate(2026, 6, 1), 5100, {}}};
    QCOMPARE(NetWorthCalc::startCents(valued, from, to), qint64(500000));
    QCOMPARE(NetWorthCalc::startCents({}, from, to), qint64(0));
}

void CalcTest::startOfAStatementCountsItsDay()
{
    // The statement starts on 1 March with 1 000, before the debit of the day.
    NetWorthCalc::AccountHistory account;
    account.rows = {bookedRow(1, QDate(2026, 3, 1), 0, 100, 900), bookedRow(2, QDate(2026, 3, 2), 0, 50, 850)};
    account.checkpoints = {{1, 1, QDate(2026, 3, 1), 1000, {}}};
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 1)), qint64(90000));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 2)), qint64(85000));
    QCOMPARE(NetWorthCalc::startCents(account, QDate(2026, 1, 1), QDate(2026, 3, 2)), qint64(100000));
    // Read at the end of the day: the debit is already in it.
    account.checkpoints = {{1, 1, QDate(2026, 3, 1), 900, {}}};
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 1)), qint64(90000));
    QCOMPARE(NetWorthCalc::valueCentsAt(account, QDate(2026, 3, 2)), qint64(85000));
}

void CalcTest::rateConvertsTheValueAndTheFlows()
{
    NetWorthCalc::AccountHistory dollars;
    dollars.rows = {bookedRow(1, QDate(2026, 3, 1), 1000, 0, 1000), bookedRow(2, QDate(2026, 3, 2), 0, 100, 900)};
    dollars.rate = 0.8;
    QCOMPARE(NetWorthCalc::valueCentsAt(dollars, QDate(2026, 3, 2)), qint64(72000));
    const NetWorthCalc::Flows flows = NetWorthCalc::flows({dollars}, QDate(2026, 3, 1), QDate(2026, 3, 31));
    QCOMPARE(flows.incomeCents, qint64(80000));
    QCOMPARE(flows.spendingCents, qint64(8000));
}

void CalcTest::gainPercentNeedsMoneyInvested()
{
    QCOMPARE(InvestmentCalc::gainPercent(2500, 10000), 25.0);
    QCOMPARE(InvestmentCalc::gainPercent(-2500, 10000), -25.0);
    // Sold for more than the buys cost: a gain, but no money invested any more.
    QVERIFY(std::isnan(InvestmentCalc::gainPercent(5000, -2000)));
    QVERIFY(std::isnan(InvestmentCalc::gainPercent(5000, 0)));
}

void CalcTest::savingsPlusGainsIsTheChangeOfTheNetWorth()
{
    // A year of fictitious data: a salary, rent, a transfer to the Livret A
    // (an internal transfer, both sides), a payment to a joint account outside
    // the net worth (spending), interest in a row, and a valuation of an
    // investment account.
    NetWorthCalc::AccountHistory checking;
    checking.accountId = 1;
    checking.checkpoints = {Data::AccountBalanceCheckpoint{1, 1, QDate(2025, 12, 31), 1000.0, QString()}};
    checking.rows = {
        row(1, 1, QDate(2026, 1, 28), 0.0, 2500.0),        // salary
        row(2, 1, QDate(2026, 2, 1), 900.0, 0.0),          // rent
        row(3, 1, QDate(2026, 2, 3), 1000.0, 0.0, 3),      // → Livret A
        row(5, 1, QDate(2026, 2, 5), 150.0, 0.0),          // → joint account
    };
    NetWorthCalc::AccountHistory livret;
    livret.accountId = 2;
    livret.checkpoints = {Data::AccountBalanceCheckpoint{2, 2, QDate(2025, 12, 31), 5000.0, QString()}};
    livret.rows = {
        row(4, 2, QDate(2026, 2, 4), 0.0, 1000.0, 3),      // ← checking
        row(6, 2, QDate(2026, 12, 31), 0.0, 150.0),        // interest
    };
    NetWorthCalc::AccountHistory pea;
    pea.accountId = 3;
    pea.checkpoints = {
        Data::AccountBalanceCheckpoint{3, 3, QDate(2025, 12, 31), 8000.0, QString()},
        Data::AccountBalanceCheckpoint{4, 3, QDate(2026, 12, 31), 8600.0, QString()},
    };
    const QVector<NetWorthCalc::AccountHistory> scope = {checking, livret, pea};
    const NetWorthCalc::Period year = NetWorthCalc::period(scope, QDate(2026, 1, 1), QDate(2026, 12, 31));
    QCOMPARE(year.flows.incomeCents, qint64(265000));   // salary + interest
    QCOMPARE(year.flows.spendingCents, qint64(105000)); // rent + joint account, not the transfer
    QCOMPARE(year.flows.savingsCents(), qint64(160000));
    QCOMPARE(year.startValueCents, qint64(1400000));
    QCOMPARE(year.endValueCents, qint64(1620000));
    QCOMPARE(year.gainsCents(), qint64(60000));         // the PEA
    QCOMPARE(year.flows.savingsCents() + year.gainsCents(), year.changeCents());
}

void CalcTest::savingsCeilingsAndInterest()
{
    QCOMPARE(SavingsCalc::ceilingCents(QStringLiteral("Livret A")), qint64(2295000));
    QCOMPARE(SavingsCalc::ceilingCents(QStringLiteral("ldds")), qint64(1200000));
    QCOMPARE(SavingsCalc::ceilingCents(QStringLiteral("CCP")), qint64(0));

    Data::Transaction interest = row(1, 1, QDate(2026, 12, 31), 0.0, 150.0);
    interest.name = QStringLiteral("INTERETS 2026");
    QVERIFY(SavingsCalc::isInterest(interest));
    interest.name = QStringLiteral("Int\u00e9r\u00eats cr\u00e9diteurs");
    QVERIFY(SavingsCalc::isInterest(interest));
    interest.name = QStringLiteral("TRANSFER");
    interest.category = QStringLiteral("Interest");
    QVERIFY(SavingsCalc::isInterest(interest));
    // A debit is not interest; neither is a word that only contains it.
    Data::Transaction fee = row(2, 1, QDate(2026, 12, 31), 10.0, 0.0);
    fee.name = QStringLiteral("INTERETS DEBITEURS");
    QVERIFY(!SavingsCalc::isInterest(fee));
    Data::Transaction other = row(3, 1, QDate(2026, 12, 31), 0.0, 10.0);
    other.name = QStringLiteral("DISINTERESTED");
    QVERIFY(!SavingsCalc::isInterest(other));
}

void CalcTest::savingsInterestCountsByFortnight()
{
    const QVector<Data::SavingsRate> rates = {{2, 1, QDate(2026, 2, 1), 1.2}, {1, 1, QDate(2025, 8, 1), 2.4}};
    QVERIFY(!SavingsForecast::percentAt(rates, QDate(2025, 7, 31)));
    QCOMPARE(SavingsForecast::percentAt(rates, QDate(2026, 1, 31)).value_or(0), 2.4);
    QCOMPARE(SavingsForecast::percentAt(rates, QDate(2026, 2, 1)).value_or(0), 1.2);
    QCOMPARE(SavingsForecast::fortnightStart(QDate(2026, 2, 15)), QDate(2026, 2, 1));
    QCOMPARE(SavingsForecast::fortnightStart(QDate(2026, 2, 16)), QDate(2026, 2, 16));

    NetWorthCalc::AccountHistory livret;
    livret.checkpoints = {Data::AccountBalanceCheckpoint{1, 1, QDate(2025, 12, 31), 1000.0, QString()}};
    livret.rows = {row(1, 1, QDate(2026, 1, 10), 0.0, 100.0), row(2, 1, QDate(2026, 2, 3), 50.0, 0.0)};
    // A deposit counts from the next fortnight. A withdrawal removes its own.
    QCOMPARE(SavingsForecast::earningCents(livret, QDate(2026, 1, 15)), qint64(100000));
    QCOMPARE(SavingsForecast::earningCents(livret, QDate(2026, 1, 31)), qint64(110000));
    QCOMPARE(SavingsForecast::earningCents(livret, QDate(2026, 2, 15)), qint64(105000));
    // 1 000 x 2.4 % / 24 + 1 100 x 2.4 % / 24 + 1 050 x 1.2 % / 24, in cents.
    // The fortnight of today is not over.
    const QDate today(2026, 2, 20);
    QCOMPARE(SavingsForecast::pendingInterestCents(livret, rates, today), 262.5);
    QCOMPARE(SavingsForecast::pendingInterestCents(livret, {}, today), 0.0);

    // The interest of last year, booked in January, changes nothing. The one
    // that the bank already paid for this year is not to come.
    Data::Transaction interest = row(3, 1, QDate(2026, 2, 18), 0.0, 2.0);
    interest.name = QStringLiteral("INTERETS");
    livret.rows.append(interest);
    QCOMPARE(SavingsForecast::pendingInterestCents(livret, rates, today), 62.5);
}

void CalcTest::savingsForecastStopsAtTheCeiling()
{
    SavingsForecast::Plan plan;
    plan.today = QDate(2026, 11, 20);
    plan.startCents = 100000;
    plan.earningCents = 100000;
    plan.pendingCents = 1000;
    plan.monthlyCents = 10000;
    plan.ceilingCents = 115000;
    plan.rates = {{1, 1, QDate(2026, 1, 1), 2.4}}; // 0.1 % a fortnight
    QCOMPARE(SavingsForecast::monthsToEndOf(2026, plan.today), 2);
    QVector<SavingsForecast::Point> points = SavingsForecast::project(plan, 2);
    QCOMPARE(points.size(), qsizetype(3));
    QCOMPARE(points.at(1).date, QDate(2026, 11, 30));
    QCOMPARE(points.at(1).valueCents, 110000.0);
    // December: 50 of the 100 fit, then the interest goes above the ceiling:
    // 10 + 1 (November) + 2 x 1.10 (December).
    QCOMPARE(points.at(2).date, QDate(2026, 12, 31));
    QCOMPARE(points.at(2).paidCents, 15000.0);
    QCOMPARE(points.at(2).refusedCents, 5000.0);
    QCOMPARE(points.at(2).interestCents, 1320.0);
    QCOMPARE(points.at(2).valueCents, 116320.0);

    // A year later: no payment, and the interest earns interest.
    points = SavingsForecast::project(plan, 14);
    QCOMPARE(points.last().paidCents, 15000.0);
    QCOMPARE(points.last().valueCents, 116320.0 * 1.024);

    // No ceiling, the payment of the month already made, another rate.
    plan.ceilingCents.reset();
    plan.payThisMonth = false;
    plan.percent = 0.0;
    points = SavingsForecast::project(plan, 2);
    QCOMPARE(points.at(1).valueCents, 100000.0);
    QCOMPARE(points.at(2).valueCents, 111000.0);

    // A rate that the bank announced counts from its day.
    plan.percent.reset();
    plan.pendingCents = 0;
    plan.monthlyCents = 0;
    plan.rates.append({2, 1, QDate(2026, 12, 1), 4.8});
    QCOMPARE(SavingsForecast::project(plan, 2).last().interestCents, 500.0);
}

void CalcTest::savingsBalancesFollowTheValuations()
{
    // 1 000 € before the first row; a valuation on 31 January, a row on that
    // same day, and rows after it.
    NetWorthCalc::AccountHistory livret;
    livret.rows = {row(1, 1, QDate(2026, 1, 10), 0.0, 200.0), row(2, 1, QDate(2026, 1, 31), 0.0, 100.0),
                   row(3, 1, QDate(2026, 2, 5), 50.0, 0.0), row(4, 1, QDate(2026, 2, 5), 0.0, 10.0)};
    livret.rows[0].balanceAfter = 1200.0;
    QCOMPARE(NetWorthCalc::openingCents(livret.rows), qint64(100000));

    QHash<int, qint64> balances = SavingsCalc::balancesAfter(livret);
    QCOMPARE(balances.value(1), qint64(120000));
    QCOMPARE(balances.value(4), qint64(126000));

    Data::AccountBalanceCheckpoint january;
    january.id = 7;
    january.date = QDate(2026, 1, 31);
    january.balance = 1310.0; // 10 € more than the rows: the interest
    livret.checkpoints = {january};
    balances = SavingsCalc::balancesAfter(livret);
    QCOMPARE(balances.value(2), qint64(130000)); // before the end of the day
    QCOMPARE(balances.value(3), qint64(126000)); // from the valuation
    QCOMPARE(balances.value(4), NetWorthCalc::valueCentsAt(livret, QDate(2026, 2, 5)));
    QCOMPARE(SavingsCalc::expectedCents(livret, january).value_or(-1), qint64(130000));

    // The points: a step on each day with data, up to the last day.
    const QVector<SavingsCalc::BalancePoint> points =
        SavingsCalc::balancePoints(livret, QDate(), QDate(2026, 3, 1));
    QCOMPARE(points.first().date, QDate(2026, 1, 10));
    QCOMPARE(points.at(1).date, QDate(2026, 1, 30));
    QCOMPARE(points.at(1).cents, qint64(120000));
    QCOMPARE(points.at(2).cents, qint64(131000));
    QCOMPARE(points.last().date, QDate(2026, 3, 1));
    QCOMPARE(points.last().cents, qint64(127000));
    // A later start: the balance of that day first.
    QCOMPARE(SavingsCalc::balancePoints(livret, QDate(2026, 2, 1), QDate(2026, 3, 1)).first().cents, qint64(131000));

    // A valuation with nothing before it has no gap to show.
    livret.rows.clear();
    QVERIFY(!SavingsCalc::expectedCents(livret, january).has_value());
    QVERIFY(SavingsCalc::balancePoints({}, QDate(), QDate(2026, 3, 1)).isEmpty());
}

void CalcTest::savingsGainsAreNotMoneyPaidIn()
{
    // 1 000 € before the first row, 200 + 100 − 50 paid in, 10 € of interest,
    // and a valuation 10 € above the operations.
    NetWorthCalc::AccountHistory livret;
    livret.rows = {row(1, 1, QDate(2026, 1, 10), 0.0, 200.0), row(2, 1, QDate(2026, 1, 31), 0.0, 100.0),
                   row(3, 1, QDate(2026, 2, 5), 50.0, 0.0), row(4, 1, QDate(2026, 2, 5), 0.0, 10.0)};
    livret.rows[0].balanceAfter = 1200.0;
    livret.rows[3].name = QStringLiteral("Interest");
    Data::AccountBalanceCheckpoint january;
    january.id = 7;
    january.date = QDate(2026, 1, 31);
    january.balance = 1310.0;
    livret.checkpoints = {january};
    const QDate end(2026, 3, 1);

    SavingsCalc::PaidIn paid = SavingsCalc::paidIn(livret);
    QCOMPARE(paid.firstDate, QDate(2026, 1, 10));
    QCOMPARE(paid.openingCents, qint64(100000));
    QCOMPARE(paid.centsAt(QDate(2026, 1, 9)), qint64(0));
    QCOMPARE(paid.centsAt(QDate(2026, 1, 10)), qint64(120000));
    QCOMPARE(paid.centsAt(end), qint64(125000));
    QCOMPARE(paid.addedCents(QDate(2026, 1, 1), end), qint64(25000));
    QCOMPARE(paid.flows(QDate(2026, 1, 31)).size(), qsizetype(3)); // the opening and 2 deposits
    QCOMPARE(SavingsCalc::gainCents(livret, paid, QDate(), end), qint64(2000));
    QCOMPARE(SavingsCalc::gainCents(livret, paid, QDate(2026, 2, 1), end), qint64(1000));
    QCOMPARE(SavingsCalc::gainCents(livret, paid, QDate(2025, 1, 1), QDate(2025, 12, 31)), qint64(0));

    // In its own currency: the rate of the account does not count.
    livret.rate = 0.5;
    paid = SavingsCalc::paidIn(livret);
    QCOMPARE(paid.openingCents, qint64(100000));
    QCOMPARE(SavingsCalc::gainCents(livret, paid, QDate(), end), qint64(2000));

    // Valuations only: the first is money paid in, the next one a gain (3 % in
    // a year), or a loss.
    NetWorthCalc::AccountHistory fund;
    Data::AccountBalanceCheckpoint start;
    start.id = 1;
    start.date = QDate(2025, 1, 1);
    start.balance = 1000.0;
    Data::AccountBalanceCheckpoint later = start;
    later.id = 2;
    later.date = QDate(2026, 1, 1);
    later.balance = 1030.0;
    fund.checkpoints = {later, start};
    paid = SavingsCalc::paidIn(fund);
    QCOMPARE(paid.centsAt(later.date), qint64(100000));
    QCOMPARE(SavingsCalc::gainCents(fund, paid, QDate(), later.date), qint64(3000));
    const double rate = InvestmentCalc::annualizedReturnPercent(paid.flows(later.date), later.date, 103000);
    QVERIFY(std::abs(rate - 3.0) < 1e-6);
    fund.checkpoints[0].balance = 990.0;
    QCOMPARE(SavingsCalc::gainCents(fund, paid, QDate(), later.date), qint64(-1000));

    // No data.
    paid = SavingsCalc::paidIn({});
    QVERIFY(!paid.firstDate.isValid());
    QCOMPARE(paid.centsAt(end), qint64(0));
    QVERIFY(paid.flows(end).isEmpty());
}

void CalcTest::accountGroupsInEnglishAndFrench()
{
    // The upgrade to the kinds (schema step 12) guesses the kind of an old
    // account from its names. A database made in French has the default
    // account categories in French: the guess still finds them.
    using Data::AccountKind;
    const QString other = QStringLiteral("Other");
    QCOMPARE(Data::guessKindFromNames(other, QStringLiteral("\u00c9pargne")), AccountKind::Savings);
    QCOMPARE(Data::guessKindFromNames(other, QStringLiteral("Savings")), AccountKind::Savings);
    QCOMPARE(Data::guessKindFromNames(other, QStringLiteral("Investissements")), AccountKind::Investment);
    QCOMPARE(Data::guessKindFromNames(other, QStringLiteral("investments")), AccountKind::Investment);
    QCOMPARE(Data::guessKindFromNames(other, QStringLiteral("Courant")), AccountKind::Current);
    QCOMPARE(Data::guessKindFromNames(QStringLiteral("PEA"), QString()), AccountKind::Investment);
    QCOMPARE(Data::guessKindFromNames(QStringLiteral("livret a"), QString()), AccountKind::Savings);
    // An investment type wins over the category "Savings".
    QCOMPARE(Data::guessKindFromNames(QStringLiteral("CTO"), QStringLiteral("Savings")), AccountKind::Investment);
}

void CalcTest::accountKindDecidesTheGroup()
{
    // After the upgrade, only the kind counts: the names are labels.
    Data::Account account;
    account.type = QStringLiteral("PEA");
    account.category = QStringLiteral("Investments");
    QVERIFY(!Data::isInvestment(account));
    QVERIFY(!Data::isSavings(account));
    account.kind = Data::AccountKind::Savings;
    QVERIFY(Data::isSavings(account));
    QVERIFY(!Data::isInvestment(account));
    account.kind = Data::AccountKind::Investment;
    QVERIFY(Data::isInvestment(account));
    QVERIFY(!Data::isSavings(account));
    // The stored text: an unknown value (a newer app) reads as Current.
    for (const Data::AccountKind kind : {Data::AccountKind::Current, Data::AccountKind::Investment,
                                         Data::AccountKind::Savings}) {
        QCOMPARE(Data::kindFromString(Data::kindToString(kind)), kind);
        QVERIFY(Data::isKnownKind(Data::kindToString(kind)));
    }
    QCOMPARE(Data::kindFromString(u"loan"), Data::AccountKind::Current);
    QVERIFY(!Data::isKnownKind(u"loan"));
}

namespace {

Data::InvestmentAsset assetWith(const QVector<Data::AssetOperation>& operations)
{
    Data::InvestmentAsset asset;
    asset.operations = operations;
    return asset;
}

Data::AssetOperation trade(Data::AssetOperationKind kind, const QDate& date, double amount, double fees = 0)
{
    Data::AssetOperation op;
    op.kind = kind;
    op.date = date;
    op.quantity = 1;
    op.unitPrice = amount;
    op.fees = fees;
    return op;
}

} // namespace

void CalcTest::monthlyAmountsCountEachMonth()
{
    using Kind = Data::AssetOperationKind;
    const QVector<Data::InvestmentAsset> assets = {
        assetWith({trade(Kind::Buy, QDate(2025, 11, 3), 999), // before the period
                   trade(Kind::Buy, QDate(2025, 12, 31), 100, 2), trade(Kind::Price, QDate(2026, 1, 5), 120),
                   trade(Kind::Sell, QDate(2026, 2, 10), 60, 1)}),
        assetWith({trade(Kind::Buy, QDate(2025, 12, 1), 50), trade(Kind::Buy, QDate(2026, 2, 20), 30)}),
    };
    // Up to the 15th of February: the buy of the 20th does not count.
    const QVector<InvestorProfile::Month> months =
        InvestorProfile::monthlyAmounts(assets, QDate(2025, 12, 1), QDate(2026, 2, 15));
    QCOMPARE(months.size(), 3);
    QCOMPARE(months.at(0).month, QDate(2025, 12, 1));
    QCOMPARE(months.at(0).boughtCents, qint64(15200)); // with the fees
    QCOMPARE(months.at(1).boughtCents, qint64(0));     // a price update is not money
    QCOMPARE(months.at(2).boughtCents, qint64(0));
    QCOMPARE(months.at(2).soldCents, qint64(5900));    // without the fees
    QVERIFY(InvestorProfile::monthlyAmounts(assets, QDate(), QDate(2026, 2, 15)).isEmpty());
}

void CalcTest::profileOfRegularSmallBuys()
{
    using Kind = Data::AssetOperationKind;
    QVector<Data::AssetOperation> operations;
    for (int month = 1; month <= 12; ++month) {
        if (month != 8) { // one month with no buy
            operations.append(trade(Kind::Buy, QDate(2026, month, 5), 100));
            operations.append(trade(Kind::Buy, QDate(2026, month, 6), 100));
        }
    }
    operations.append(trade(Kind::Sell, QDate(2026, 12, 10), 101, 1));
    const InvestorProfile::Profile profile =
        InvestorProfile::profile({assetWith(operations)}, {assetWith(operations)}, QDate(2025, 1, 1), QDate(2026, 12, 22));
    QCOMPARE(profile.buys, 22);
    QCOMPARE(profile.boughtCents, qint64(220000));
    QCOMPARE(profile.months, 12); // from the first buy, not from the start of the period
    QCOMPARE(profile.monthsWithBuy, 11);
    QCOMPARE(profile.longestPause, 1);
    QCOMPARE(profile.size, InvestorProfile::Size::ManySmall);
    QCOMPARE(profile.rhythm, InvestorProfile::Rhythm::Steady);
    QCOMPARE(profile.sells, 1);
    QCOMPARE(profile.soldCents, qint64(10000));
    QCOMPARE(profile.newMoneyCents(), qint64(210000));
    QCOMPARE(profile.feesCents, qint64(100));
    QCOMPARE(profile.holding, InvestorProfile::Holding::TakesOutLittle);
}

void CalcTest::profileOfAFewLargeBuys()
{
    using Kind = Data::AssetOperationKind;
    const QVector<Data::InvestmentAsset> assets = {
        assetWith({trade(Kind::Buy, QDate(2026, 1, 5), 5000), trade(Kind::Buy, QDate(2026, 1, 6), 100),
                   trade(Kind::Buy, QDate(2026, 7, 5), 3000), trade(Kind::Buy, QDate(2026, 7, 6), 200),
                   trade(Kind::Buy, QDate(2026, 7, 7), 300), trade(Kind::Buy, QDate(2026, 7, 8), 400)})};
    const InvestorProfile::Profile profile =
        InvestorProfile::profile(assets, assets, QDate(2026, 1, 1), QDate(2026, 12, 22));
    QCOMPARE(profile.size, InvestorProfile::Size::FewLarge);
    QVERIFY(qAbs(profile.topBuysPercent - (8400.0 / 9000.0 * 100.0)) < 1e-9);
    QCOMPARE(profile.medianBuyCents, qint64(35000)); // between 300 and 400
    QCOMPARE(profile.largestBuyCents, qint64(500000));
    QCOMPARE(profile.largestBuyDate, QDate(2026, 1, 5));
    QCOMPARE(profile.monthsWithBuy, 2);
    QCOMPARE(profile.longestPause, 5);
    QCOMPARE(profile.rhythm, InvestorProfile::Rhythm::Occasional);
    QCOMPARE(profile.holding, InvestorProfile::Holding::Keeps);
}

void CalcTest::profileNeedsEnoughBuysAndTime()
{
    using Kind = Data::AssetOperationKind;
    const InvestorProfile::Profile few = InvestorProfile::profile(
        {assetWith({trade(Kind::Buy, QDate(2026, 12, 16), 100), trade(Kind::Buy, QDate(2026, 12, 16), 200)})}, {},
        QDate(2026, 1, 1), QDate(2026, 12, 22));
    QCOMPARE(few.buys, 2);
    QCOMPARE(few.months, 1);
    QCOMPARE(few.size, InvestorProfile::Size::Unknown);
    QCOMPARE(few.rhythm, InvestorProfile::Rhythm::Unknown);

    const InvestorProfile::Profile none = InvestorProfile::profile({}, {}, QDate(2026, 1, 1), QDate(2026, 12, 22));
    QCOMPARE(none.buys, 0);
    QCOMPARE(none.holding, InvestorProfile::Holding::Unknown);
}

void CalcTest::sellThenBuyMovesTheMoney()
{
    using Kind = Data::AssetOperationKind;
    using InvestorProfile::Holding;
    const QDate from(2026, 1, 1);
    const QDate to(2026, 12, 22);
    const QDate sell(2026, 6, 10);
    // 1000 € in, 400 € sold, then `again` in another line `days` after.
    const auto portfolio = [&](int days, double again) {
        Data::InvestmentAsset sold = assetWith({trade(Kind::Buy, QDate(2026, 2, 1), 1000), trade(Kind::Sell, sell, 400)});
        sold.id = 1;
        Data::InvestmentAsset bought = assetWith({trade(Kind::Buy, sell.addDays(days), again)});
        bought.id = 2;
        return QVector<Data::InvestmentAsset>{sold, bought};
    };
    const auto habits = [&](const QVector<Data::InvestmentAsset>& assets) {
        return InvestorProfile::profile(assets, assets, from, to);
    };
    QCOMPARE(habits(portfolio(30, 500)).movedCents, qint64(40000)); // never more than the sell
    QCOMPARE(habits(portfolio(30, 500)).holding, Holding::MovesMoney);
    QCOMPARE(habits(portfolio(0, 200)).movedCents, qint64(20000));
    QCOMPARE(habits(portfolio(0, 200)).holding, Holding::MovesMoney); // half of it
    // Too late, or before the sell: the money went out (400 € of 1100 €).
    QCOMPARE(habits(portfolio(31, 100)).movedCents, qint64(0));
    QCOMPARE(habits(portfolio(31, 100)).holding, Holding::TakesOutMuch);
    QCOMPARE(habits(portfolio(-1, 100)).movedCents, qint64(0));
    QCOMPARE(habits(portfolio(31, 5000)).holding, Holding::TakesOutLittle);

    // A filter hides the line that was bought: the money moved all the same.
    const QVector<Data::InvestmentAsset> all = portfolio(5, 400);
    QCOMPARE(InvestorProfile::profile({all.first()}, all, from, to).holding, Holding::MovesMoney);
    QCOMPARE(InvestorProfile::movedCents({all.last()}, all, from, to), qint64(0));

    // Two sells and one buy: its money counts once.
    Data::InvestmentAsset other = assetWith({trade(Kind::Buy, QDate(2026, 2, 1), 500), trade(Kind::Sell, sell.addDays(1), 400)});
    other.id = 3;
    QVector<Data::InvestmentAsset> three = portfolio(5, 500);
    three.append(other);
    QCOMPARE(habits(three).movedCents, qint64(50000));
    // A sell before the period took its part of the buy first.
    QCOMPARE(InvestorProfile::movedCents(three, three, sell.addDays(1), to), qint64(10000));
}

void CalcTest::spreadFollowsTheLargestLine()
{
    using InvestorProfile::Spread;
    QCOMPARE(InvestorProfile::spreadOf(0), Spread::Unknown);
    QCOMPARE(InvestorProfile::spreadOf(20), Spread::Spread);
    QCOMPARE(InvestorProfile::spreadOf(30), Spread::Balanced);
    QCOMPARE(InvestorProfile::spreadOf(40), Spread::Concentrated);
}

namespace {

// An index that is 100 on `first`, and then `later` from `from` on.
QVector<Data::DatedPrice> indexOf(const QDate& first, const QDate& from, double later)
{
    return {{first, 100}, {from, later}};
}

} // namespace

void CalcTest::forecastValueAndRateAreInverse()
{
    // 1000 at +10 % for a year, and a payment a month with no return.
    QVERIFY(std::abs(Forecast::valueAfter(1000, 0, 10, 12) - 1100) < 1e-6);
    QVERIFY(std::abs(Forecast::valueAfter(1000, 50, 0, 12) - 1600) < 1e-6);
    // The last payment has no return: 100 for a month, then 100.
    QVERIFY(std::abs(Forecast::valueAfter(0, 100, 100, 2) - (100 + (100 * std::pow(2.0, 1.0 / 12)))) < 1e-6);
    for (const double rate : {-20.0, 0.0, 7.0, 35.0}) {
        QVERIFY(std::abs(Forecast::rateFor(5000, 100, 60, Forecast::valueAfter(5000, 100, rate, 60)) - rate) < 1e-6);
    }
    const double end = Forecast::valueAfter(5000, 100, 7, 60);
    QVERIFY(std::abs(Forecast::paymentFor(5000, 7, 60, end) - 100) < 1e-6);
    QCOMPARE(Forecast::paymentFor(5000, 7, 60, 1000), 0.0);
    QVERIFY(std::isnan(Forecast::paymentFor(5000, 7, 0, 9000)));
    QVERIFY(std::isnan(Forecast::rateFor(5000, 100, 0, 5000)));
    QVERIFY(std::isnan(Forecast::rateFor(0, 0, 60, 0)));
    QVERIFY(std::isnan(Forecast::rateFor(0, 100, 1, 100)));
}

void CalcTest::forecastReplaysThePastPeriods()
{
    // Three periods of 2 months: ×2 ×1, ×1 ×0.5, ×0.5 ×4.
    const Forecast::Replay replay = Forecast::replay(1000, 100, 2, {100, 200, 200, 100, 400});
    QCOMPARE(replay.periods, 3);
    QCOMPARE(replay.ends, (QVector<double>{650, 2200, 2500}));
    QCOMPARE(replay.worse.size(), qsizetype(3));
    QCOMPARE(replay.worse.first(), 1000.0);
    QCOMPARE(replay.better.first(), 1000.0);
    // The 10th percentile: a fifth of the way from the first to the second.
    QCOMPARE(replay.worse.last(), 650 + (0.2 * 1550));
    QCOMPARE(replay.better.last(), 2200 + (0.8 * 300));
    QCOMPARE(replay.shareUnder(650), 0.0);
    QCOMPARE(replay.shareUnder(1200), 1.0 / 3);
    QCOMPARE(replay.shareUnder(9999), 1.0);
    // No period as long as the plan.
    QCOMPARE(Forecast::replay(1000, 100, 5, {100, 200, 200, 100, 400}).periods, 0);
    QCOMPARE(Forecast::replay(1000, 100, 2, {}).periods, 0);
    QCOMPARE(Forecast::Replay{}.shareUnder(1), 0.0);
}

void CalcTest::forecastSameKeepsAPartOfTheLead()
{
    // +5 % each year for 11 years: every period of 10 years has it.
    QVector<double> prices;
    for (int month = 0; month <= 11 * 12; ++month) {
        prices.append(100 * std::pow(1.05, month / 12.0));
    }
    QVERIFY(std::abs(Forecast::longTermPercent(prices) - 5) < 1e-6);
    QVERIFY(std::isnan(Forecast::longTermPercent(prices.first(120))));

    // 22 % against 16 %, with money invested for a year: a tenth of the lead.
    const Forecast::SameAsNow same = Forecast::sameAsNow(6, 22, 16, 365);
    QCOMPARE(same.leadPoints, 6.0);
    QCOMPARE(same.leadShare, 0.1);
    QVERIFY(std::abs(same.annualPercent() - 6.6) < 1e-9);
    // A delay counts the same way, and never more than all of it.
    QVERIFY(std::abs(Forecast::sameAsNow(6, 10, 14, 365).annualPercent() - 5.6) < 1e-9);
    QVERIFY(std::abs(Forecast::sameAsNow(6, 10, 8, 9000).annualPercent() - 8) < 1e-9);
    // No return a year yet: the market only.
    QCOMPARE(Forecast::sameAsNow(6, std::nan(""), 14, 60).annualPercent(), 6.0);
}

void CalcTest::indexGetsTheSameMoneyAtTheSameDates()
{
    using Kind = Data::AssetOperationKind;
    const QDate first(2024, 1, 10);
    const QDate end(2026, 1, 10);
    // 1000 € then 500 € at the double of the price. The line follows the index.
    Data::InvestmentAsset follows = assetWith({trade(Kind::Buy, first, 1000), trade(Kind::Price, QDate(2025, 1, 10), 2000)});
    follows.id = 1;
    Data::InvestmentAsset falls = assetWith({trade(Kind::Buy, QDate(2025, 1, 10), 490, 10), trade(Kind::Price, end, 400)});
    falls.id = 2;
    const auto result = Retrospective::compare({falls, follows}, indexOf(first, QDate(2025, 1, 10), 200), end);
    QVERIFY(result.has_value());
    QCOMPARE(result->from, first);
    QCOMPARE(result->investedCents, qint64(150000));
    QCOMPARE(result->you.wealthCents, qint64(240000));
    QCOMPARE(result->index.wealthCents, qint64(250000));
    QCOMPARE(result->lineEffectCents(), qint64(-10000));
    // The best line first; the fees count in the money of the index.
    QCOMPARE(result->lines.first().assetId, 1);
    QCOMPARE(result->lines.first().gapCents(), qint64(0));
    QCOMPARE(result->lines.last().gapCents(), qint64(-10000));
    // 25 parts of 60 €, 12 of them before the index doubles.
    QCOMPARE(result->regularParts, 25);
    QCOMPARE(result->regularPartCents, qint64(6000));
    QCOMPARE(result->regular.wealthCents, qint64((12 * 2 + 13) * 6000));
    QCOMPARE(result->regular.gainCents, qint64(72000));
    // Each step of the two references, newest first, adds up to the wealth.
    QCOMPARE(result->indexSteps.size(), qsizetype(2));
    QCOMPARE(result->indexSteps.last().cents, qint64(100000));
    QCOMPARE(result->indexSteps.last().todayCents, qint64(200000));
    QCOMPARE(result->regularSteps.size(), qsizetype(25));
    QCOMPARE(result->regularSteps.first().date, end);
    // The money: 1000 € for 731 days and 500 € for 365 days.
    QCOMPARE(result->ageDays, (2 * 731 + 365) / 3);
    QVERIFY(result->verdict != Retrospective::Verdict::TooEarly);
    // Less than the index on the same dates, but more than the regular investor:
    // 900 € against 720 € of gain, for 1500 € and two years.
    QVERIFY(result->you.annualPercent < result->index.annualPercent);
    QVERIFY(std::abs(result->gapPoints - 6.0) < 0.02);
    // The chart starts at the first buy and ends at the end.
    QCOMPARE(result->points.first().date, first);
    QCOMPARE(result->points.first().yourCents, qint64(100000));
    QCOMPARE(result->points.first().indexCents, qint64(100000));
    QCOMPARE(result->points.first().regularCents, qint64(6000));
    QCOMPARE(result->points.last().date, end);
    QCOMPARE(result->points.last().yourCents, result->you.wealthCents);
    QCOMPARE(result->points.last().regularCents, result->regular.wealthCents);
    // The buys, newest first, with their own result.
    QCOMPARE(result->buys.size(), qsizetype(2));
    QCOMPARE(result->buys.first().assetId, 2);
    QCOMPARE(result->buys.first().resultPercent, -20.0);
    QCOMPARE(result->buys.first().indexPercent, 0.0);
    QCOMPARE(result->buys.last().gapPoints(), 0.0);
    QVERIFY(!result->buys.first().aroundPercent);
}

void CalcTest::sellTakesTheSameMoneyOfTheIndex()
{
    using Kind = Data::AssetOperationKind;
    const QDate first(2024, 1, 10);
    const QDate end(2025, 12, 31);
    const QVector<Data::DatedPrice> index = {{first, 100}, {QDate(2025, 1, 1), 200}, {QDate(2025, 6, 1), 100}};
    // 2 units at 100, one sold at 150 when the index is at 200: 0.75 of its 2 units.
    Data::AssetOperation buy = trade(Kind::Buy, first, 100);
    buy.quantity = 2;
    const auto result = Retrospective::compare({assetWith({buy, trade(Kind::Sell, QDate(2025, 1, 9), 150)})}, index, end);
    QVERIFY(result.has_value());
    QCOMPARE(result->investedCents, qint64(20000));
    QCOMPARE(result->pocketCents, qint64(15000));
    QCOMPARE(result->you.wealthCents, qint64(30000));
    QCOMPARE(result->index.wealthCents, qint64(12500 + 15000));

    // Everything sold for more than the index has: the index gives all it has.
    const auto sold = Retrospective::compare({assetWith({trade(Kind::Buy, first, 100), trade(Kind::Sell, QDate(2025, 1, 9), 250)})},
                                             index, end);
    QVERIFY(sold.has_value());
    QCOMPARE(sold->you.wealthCents, qint64(25000));
    QCOMPARE(sold->index.wealthCents, qint64(20000));
}

void CalcTest::movedMoneyCountsOnce()
{
    using Kind = Data::AssetOperationKind;
    const QDate first(2024, 1, 10);
    const QDate move(2025, 1, 10);
    const QDate end(2026, 1, 9);
    // 100 € become 300 €, then buy another line that stays flat. The index
    // stays at 100: the user is 200 € ahead, with 100 € of new money.
    Data::InvestmentAsset won = assetWith({trade(Kind::Buy, first, 100), trade(Kind::Sell, move, 300)});
    won.id = 1;
    Data::InvestmentAsset flat = assetWith({trade(Kind::Buy, move.addDays(5), 300)});
    flat.id = 2;
    const auto level = Retrospective::compare({won, flat}, {{first, 100}}, end);
    QVERIFY(level.has_value());
    QCOMPARE(level->investedCents, qint64(10000));
    QCOMPARE(level->pocketCents, qint64(0));
    QCOMPARE(level->ageDays, 730); // the day of the first buy, not of the move
    QCOMPARE(level->you.wealthCents, qint64(30000));
    // The index had 100 € only: it does not find 300 € for the second buy.
    QCOMPARE(level->index.wealthCents, qint64(10000));
    QCOMPARE(level->index.annualPercent, 0.0);
    QCOMPARE(level->regular.wealthCents, qint64(10000));
    QCOMPARE(level->lineEffectCents(), qint64(20000));
    // The lines add up to the whole gap.
    QCOMPARE(level->lines.first().gapCents() + level->lines.last().gapCents(), qint64(20000));

    // The money of a sell is moved while the lines follow the index: no gap at
    // all, in money and in points. Before, the index had more money at work.
    Data::InvestmentAsset a = assetWith({trade(Kind::Buy, first, 100), trade(Kind::Sell, move, 150)});
    Data::InvestmentAsset b = assetWith({trade(Kind::Buy, move, 150), trade(Kind::Price, end, 300)});
    const auto same = Retrospective::compare({a, b}, {{first, 100}, {move, 150}, {end, 300}}, end);
    QVERIFY(same.has_value());
    QCOMPARE(same->index.wealthCents, qint64(30000));
    QCOMPARE(same->lineEffectCents(), qint64(0));
    QVERIFY(std::abs(same->you.annualPercent - same->index.annualPercent) < 1e-6);
}

void CalcTest::yearsAndFragilityOfTheVerdict()
{
    using Kind = Data::AssetOperationKind;
    const QDate first(2024, 7, 1);
    const QDate end(2026, 6, 30);
    // The index: +10 % in 2024, 0 in 2025, +20 % in 2026.
    const QVector<Data::DatedPrice> index = {{first, 100}, {QDate(2024, 12, 31), 110}, {QDate(2026, 6, 1), 132}};
    Data::InvestmentAsset star = assetWith({trade(Kind::Buy, first, 100), trade(Kind::Price, QDate(2024, 12, 31), 110),
                                            trade(Kind::Price, QDate(2025, 12, 31), 220)});
    star.id = 1;
    Data::InvestmentAsset weak = assetWith({trade(Kind::Buy, first, 100), trade(Kind::Price, QDate(2024, 12, 31), 110)});
    weak.id = 2;
    const auto result = Retrospective::compare({star, weak}, index, end);
    QVERIFY(result.has_value());
    QCOMPARE(result->years.size(), qsizetype(3));
    const Retrospective::Year& year2024 = result->years.at(2);
    QCOMPARE(year2024.from, first);
    QVERIFY(std::abs(year2024.yourPercent - 10.0) < 1e-9);
    QVERIFY(std::abs(year2024.gapPoints()) < 1e-9);
    // 220 € → 330 € when the index did nothing.
    QVERIFY(std::abs(result->years.at(1).yourPercent - 50.0) < 1e-9);
    QVERIFY(std::abs(result->years.at(1).indexPercent) < 1e-9);
    QCOMPARE(result->years.at(1).gapCents, qint64(11000));
    // A good year of the index, not of the user.
    QCOMPARE(result->years.first().to, end);
    QVERIFY(std::abs(result->years.first().indexPercent - 20.0) < 1e-9);
    QCOMPARE(result->years.first().yourPercent, 0.0);

    // Ahead since the end of 2025, but because of one line.
    QCOMPARE(result->decisiveLine, 0);
    QCOMPARE(result->lines.at(result->decisiveLine).assetId, 1);
    QVERIFY(result->isFragile());

    // A line that wakes up at the end of 2025: ahead of the regular investor for
    // less than 6 months, then for longer.
    const Data::InvestmentAsset late = assetWith({trade(Kind::Buy, first, 100), trade(Kind::Price, QDate(2025, 12, 31), 220)});
    QCOMPARE(Retrospective::compare({late}, index, QDate(2026, 5, 31))->decisiveLine, -1);
    QVERIFY(Retrospective::compare({late}, index, QDate(2026, 5, 31))->isFragile());
    QVERIFY(!Retrospective::compare({late}, index, QDate(2026, 12, 31))->isFragile());
}

void CalcTest::theGainsOfAYearHaveTwoParts()
{
    using Kind = Data::AssetOperationKind;
    const QDate before(2025, 12, 31);
    const QDate end(2026, 12, 26);
    // 1 000 € at the start of the year (bought for 800 €), +8 %. 500 € during the
    // year (with 4 € of fees), then 2 units at 540 €.
    Data::InvestmentAsset asset = assetWith({trade(Kind::Buy, QDate(2024, 5, 2), 400), trade(Kind::Buy, QDate(2024, 5, 2), 400),
                                             trade(Kind::Price, QDate(2025, 12, 30), 500),
                                             trade(Kind::Buy, QDate(2026, 6, 1), 496, 4),
                                             trade(Kind::Price, QDate(2026, 12, 24), 540)});
    const YearGains::Gains gains = YearGains::between({asset}, before, end);
    QVERIFY(gains.active);
    QCOMPARE(gains.held.putInCents, qint64(100000));
    QCOMPARE(gains.held.gainCents(), qint64(8000));
    QCOMPARE(gains.held.gainPercent(), 8.0);
    QCOMPARE(gains.bought.putInCents, qint64(50000));
    QCOMPARE(gains.bought.gainCents(), qint64(4000));
    QCOMPARE(gains.bought.gainPercent(), 8.0);
    QCOMPARE(gains.gainCents(), qint64(12000));
    QCOMPARE(gains.valueCents(), qint64(162000));

    // The year before the first buy: nothing. Its first year: only buys.
    QVERIFY(!YearGains::between({asset}, QDate(2022, 12, 31), QDate(2023, 12, 31)).active);
    const YearGains::Gains first = YearGains::between({asset}, QDate(2023, 12, 31), QDate(2024, 12, 31));
    QCOMPARE(first.held.putInCents, qint64(0));
    QVERIFY(std::isnan(first.held.gainPercent()));
    QCOMPARE(first.bought.putInCents, qint64(80000));
}

void CalcTest::aSellTakesTheUnitsOfTheStartFirst()
{
    using Kind = Data::AssetOperationKind;
    const QDate before(2025, 12, 31);
    const QDate end(2026, 12, 31);
    // One unit held (100 €), one bought at 120 €, then 1.5 units sold at 200 €
    // with 3 € of fees: 297 €, 198 € of them for the unit held at the start.
    Data::AssetOperation sell = trade(Kind::Sell, QDate(2026, 5, 4), 200, 3);
    sell.quantity = 1.5;
    const Data::InvestmentAsset sold = assetWith({trade(Kind::Buy, QDate(2025, 1, 6), 90), trade(Kind::Price, before, 100),
                                                  trade(Kind::Buy, QDate(2026, 2, 2), 120), sell,
                                                  trade(Kind::Price, QDate(2026, 12, 30), 220)});
    const YearGains::Gains gains = YearGains::between({sold}, before, end);
    QCOMPARE(gains.held.soldCents, qint64(19800));
    QCOMPARE(gains.held.valueCents, qint64(0));
    QCOMPARE(gains.held.gainCents(), qint64(9800));
    QCOMPARE(gains.bought.soldCents, qint64(9900));
    QCOMPARE(gains.bought.valueCents, qint64(11000));
    QCOMPARE(gains.bought.gainCents(), qint64(8900));
    QCOMPARE(gains.reinvestedCents, qint64(0));

    // The money of the sell buys another line on the same day: it counts once in
    // the money of the year, and as a buy of the other line.
    const Data::InvestmentAsset other = assetWith({trade(Kind::Buy, QDate(2026, 5, 4), 400)});
    const YearGains::Gains both = YearGains::between({other, sold}, before, end);
    QCOMPARE(both.reinvestedCents, qint64(29700));
    QCOMPARE(both.bought.putInCents, qint64(52000));
    QCOMPARE(both.gainCents(), gains.gainCents());
    // 187 € of gain on 100 € + 520 € − 297 €.
    QVERIFY(std::abs(both.gainPercent() - 18700.0 / 323.0) < 1e-9);
    // The two parts are the gain of InvestmentCalc over the year.
    QCOMPARE(both.gainCents(), InvestmentCalc::totalsAt({other, sold}, end).gainCents()
                                   - InvestmentCalc::totalsAt({other, sold}, before).gainCents());
}

void CalcTest::aPeriodStartsWithTheValueHeld()
{
    using Kind = Data::AssetOperationKind;
    const QDate start(2024, 12, 31);
    const QDate end(2026, 12, 31);
    // 100 € that are worth 300 € at the start of the period, then 230 € more.
    const Data::InvestmentAsset asset = assetWith({trade(Kind::Buy, QDate(2022, 1, 3), 100),
                                                   trade(Kind::Price, QDate(2024, 6, 1), 300),
                                                   trade(Kind::Buy, QDate(2026, 1, 1), 230)});
    const QVector<Data::DatedPrice> index = {{QDate(2022, 1, 3), 50}, {start, 100}, {QDate(2026, 1, 1), 200}};
    const auto result = Retrospective::compare({asset}, index, end, start);
    QVERIFY(result.has_value());
    QCOMPARE(result->from, start);
    QCOMPARE(result->openingCents, qint64(30000));
    QCOMPARE(result->investedCents, qint64(53000));
    // The gain before the period is out.
    QCOMPARE(result->points.first().yourCents, qint64(30000));
    QCOMPARE(result->points.first().indexCents, qint64(30000));
    QCOMPARE(result->index.wealthCents, qint64(60000 + 23000));
    QCOMPARE(result->you.wealthCents, qint64(46000)); // two units at 230
    QCOMPARE(result->lines.first().gainCents, result->you.gainCents);
    // The regular investor: the value of the start at once, then 24 equal parts
    // on the first day of each month, 12 of them before the index doubles.
    QCOMPARE(result->regularParts, 24);
    QCOMPARE(result->regularPartCents, qint64(958));
    QCOMPARE(result->points.first().regularCents, qint64(30000));
    QCOMPARE(result->regular.gainCents, qint64(30000 + (23000 / 2)));
    QVERIFY(std::abs(result->regularAgeDays - result->ageDays) <= 10);
    // Only the buy of the period is judged.
    QCOMPARE(result->buys.size(), qsizetype(1));
    QCOMPARE(result->years.size(), qsizetype(2));
    QCOMPARE(result->years.last().from, QDate(2025, 1, 1));

    // Before the first buy, or with nothing held: from the first buy after it.
    const auto before = Retrospective::compare({asset}, index, end, QDate(2021, 1, 1));
    QCOMPARE(before->from, QDate(2022, 1, 3));
    QCOMPARE(before->openingCents, qint64(0));
    const Data::InvestmentAsset sold = assetWith({trade(Kind::Buy, QDate(2022, 1, 3), 100),
                                                  trade(Kind::Sell, QDate(2023, 1, 3), 100)});
    QVERIFY(!Retrospective::compare({sold}, index, end, start));
}

void CalcTest::returnsOverTimeEndOnTheResult()
{
    using Kind = Data::AssetOperationKind;
    const QDate first(2024, 1, 10);
    const QDate end(2026, 1, 10);
    // Ahead, then behind for half a year, then ahead again.
    const Data::InvestmentAsset asset = assetWith({trade(Kind::Buy, first, 1000), trade(Kind::Price, QDate(2024, 7, 10), 1300),
                                                   trade(Kind::Price, QDate(2025, 6, 10), 1050),
                                                   trade(Kind::Price, QDate(2025, 12, 10), 1500)});
    const auto result = Retrospective::compare({asset}, indexOf(first, QDate(2025, 1, 10), 120), end);
    QVERIFY(result.has_value());
    const Retrospective::Point& last = result->points.last();
    QCOMPARE(last.you.annualPercent, result->you.annualPercent);
    QCOMPARE(last.index.annualPercent, result->index.annualPercent);
    QCOMPARE(last.regular.annualPercent, result->regular.annualPercent);
    QCOMPARE(last.you.gainPercent, 50.0);
    QCOMPARE(last.index.gainPercent, 20.0);
    // No return a year in the first year.
    QVERIFY(std::isnan(result->points.at(20).you.annualPercent));
    QVERIFY(result->leadIsBack);
    QVERIFY(result->leadDays <= 31);
    QVERIFY(result->leadPercent > 45 && result->leadPercent < 60);
    // 20 % in two years, and 20 % for the second year alone.
    QVERIFY(std::abs(last.market.annualPercent - 9.54) < 0.05);
    QCOMPARE(result->years.last().from, first);
    QCOMPARE(result->years.last().marketPercent, 0.0);
    QVERIFY(std::abs(result->years.at(1).marketPercent - 20.0) < 1e-9);
}

void CalcTest::regularInvestorGetsTheNewMoneyOfTheYear()
{
    using Kind = Data::AssetOperationKind;
    const QDate start(2025, 12, 31);
    const QDate end(2026, 12, 26);
    // 5000 € at the start of the year. 2000 € move from a line to another, and a
    // bonus of 3000 € comes in March: 250 € a month, not 5000 € ÷ 12.
    Data::InvestmentAsset old = assetWith({trade(Kind::Buy, QDate(2025, 3, 3), 4000), trade(Kind::Price, QDate(2025, 9, 1), 5000)});
    Data::AssetOperation sell = trade(Kind::Sell, QDate(2026, 2, 2), 5000);
    sell.quantity = 0.4;
    old.operations.append(sell);
    old.id = 1;
    Data::InvestmentAsset moved = assetWith({trade(Kind::Buy, QDate(2026, 2, 3), 2000)});
    moved.id = 2;
    Data::InvestmentAsset bonus = assetWith({trade(Kind::Buy, QDate(2026, 3, 10), 3000)});
    bonus.id = 3;
    // The market does +20 % in July.
    const QVector<Data::DatedPrice> index = {{QDate(2025, 3, 3), 100}, {QDate(2026, 7, 15), 120}};
    const auto result = Retrospective::compare({old, moved, bonus}, index, end, start);
    QVERIFY(result.has_value());
    QCOMPARE(result->regularParts, 12);
    QCOMPARE(result->regularPartCents, qint64(25000));
    // The two start from the same point and put in the same money.
    QCOMPARE(result->openingCents, qint64(500000));
    QCOMPARE(result->points.last().regularInvestedCents, qint64(800000));
    QCOMPARE(result->investedCents, qint64(800000));
    // The start and 7 parts get the 20 %, the user gets nothing.
    QCOMPARE(result->regular.gainCents, qint64(135000));
    QCOMPARE(result->you.gainCents, qint64(0));
    QVERIFY(std::abs(result->gapPoints + 16.875) < 1e-9);
    QCOMPARE(result->verdict, Retrospective::Verdict::MuchWorse);
    QVERIFY(std::abs(result->points.last().market.gainPercent - 20.0) < 1e-9);
    // The same figures as the row of the year, also in the whole history.
    QCOMPARE(result->years.first().gapCents, qint64(-135000));
    QVERIFY(std::abs(result->years.first().gapPoints() + 16.875) < 1e-9);
    const auto whole = Retrospective::compare({old, moved, bonus}, index, end);
    QCOMPARE(whole->years.first().gapCents, qint64(-135000));
    // A period of less than 6 months has no verdict.
    QCOMPARE(Retrospective::compare({old, moved, bonus}, index, end, QDate(2026, 9, 1))->verdict,
             Retrospective::Verdict::TooEarly);
}

void CalcTest::youngMoneyHasNoVerdict()
{
    using Kind = Data::AssetOperationKind;
    using Retrospective::Verdict;
    const QDate end(2026, 12, 22);
    const auto young = Retrospective::compare({assetWith({trade(Kind::Buy, QDate(2026, 12, 16), 100)})},
                                              indexOf(QDate(2026, 12, 16), QDate(2026, 12, 20), 101), end);
    QVERIFY(young.has_value());
    QCOMPARE(young->verdict, Verdict::TooEarly);
    QCOMPARE(young->ageDays, 6);
    QCOMPARE(young->regularParts, 1);
    QCOMPARE(young->index.gainCents, qint64(100));

    // A buy of today: one point, and no crash.
    const auto today = Retrospective::compare({assetWith({trade(Kind::Buy, end, 100)})}, {{end, 100}}, end);
    QVERIFY(today.has_value());
    QCOMPARE(today->points.size(), qsizetype(1));

    // No buy, a buy after the end, or an index with no price on the first buy.
    QVERIFY(!Retrospective::compare({}, {{end, 100}}, end));
    QVERIFY(!Retrospective::compare({assetWith({trade(Kind::Buy, end.addDays(1), 100)})}, {{end, 100}}, end));
    QVERIFY(!Retrospective::compare({assetWith({trade(Kind::Buy, end.addDays(-9), 100)})}, {{end, 100}}, end));

    QCOMPARE(Retrospective::verdictOf(-5), Verdict::MuchWorse);
    QCOMPARE(Retrospective::verdictOf(-1), Verdict::Worse);
    QCOMPARE(Retrospective::verdictOf(0.9), Verdict::SameAsIndex);
    QCOMPARE(Retrospective::verdictOf(1), Verdict::Better);
    QCOMPARE(Retrospective::verdictOf(5), Verdict::MuchBetter);
}

void CalcTest::pricePaidIsComparedWithTheDaysAround()
{
    using Kind = Data::AssetOperationKind;
    const QDate buy(2026, 6, 15);
    Data::InvestmentAsset asset = assetWith({trade(Kind::Buy, buy, 90)});
    // Far from the buy: not in the average.
    asset.onlinePrices.append({buy.addDays(-31), 900});
    for (int day = -5; day < 4; ++day) {
        asset.onlinePrices.append({buy.addDays(day), 100});
    }
    const QVector<Data::DatedPrice> index = {{buy, 100}};
    QVERIFY(!Retrospective::compare({asset}, index, buy.addDays(60))->buys.first().aroundPercent); // 9 prices
    asset.onlinePrices.append({buy.addDays(30), 100});
    const auto around = Retrospective::compare({asset}, index, buy.addDays(60))->buys.first().aroundPercent;
    QVERIFY(around.has_value());
    QVERIFY(std::abs(*around + 10.0) < 1e-9);
}

void CalcTest::allocationGroupsAndConcentration()
{
    const QDate day(2026, 12, 1);
    const auto asset = [&day](int id, const QString& name, double price, const Data::AssetProfile& profile,
                              const Data::MarketLink& link = {}) {
        Data::InvestmentAsset result;
        result.id = id;
        result.accountId = 1;
        result.name = name;
        result.category = id == 3 ? QStringLiteral("etf") : QStringLiteral("ETF");
        result.profile = profile;
        result.market = link;
        result.operations = {{id, id, day, Data::AssetOperationKind::Buy, 1, price, 0}};
        return result;
    };
    QVector<Data::InvestmentAsset> assets = {
        asset(1, QStringLiteral("Gold"), 500, {Data::kProfileNone, Data::kProfileNone, Data::kProfileNone}),
        asset(2, QStringLiteral("Unknown"), 300, {}),
        asset(3, QStringLiteral("BP"), 200, {QStringLiteral("europe"), QStringLiteral("energy"), QStringLiteral("GBP")},
              {QStringLiteral("BP.L"), QStringLiteral("BP"), QStringLiteral("GBp")}),
        asset(4, QStringLiteral("Not bought yet"), 900, {}),
    };
    assets.last().operations.first().date = day.addDays(10);

    const QVector<Allocation::Line> lines = Allocation::lines(assets, {{1, QStringLiteral("EUR")}}, day);
    QCOMPARE(lines.size(), 3);
    QCOMPARE(lines.first().name, QStringLiteral("Gold"));
    QCOMPARE(Allocation::totalCents(lines), 100000);
    // The currency of the account with no link, and no pence.
    QCOMPARE(lines.at(1).quoteCurrency, QStringLiteral("EUR"));
    QCOMPARE(lines.at(2).quoteCurrency, QStringLiteral("GBP"));

    // "None" and "not set" come last, although they are larger.
    const QVector<Allocation::Group> regions = Allocation::groups(lines, Allocation::Dimension::Region);
    QCOMPARE(regions.size(), 3);
    QCOMPARE(regions.at(0).key, QStringLiteral("europe"));
    QCOMPARE(regions.at(1).key, Data::kProfileNone);
    QVERIFY(regions.at(2).key.isEmpty());
    // The case of a category does not count.
    const QVector<Allocation::Group> types = Allocation::groups(lines, Allocation::Dimension::Category);
    QCOMPARE(types.size(), 1);
    QCOMPARE(types.first().count, 3);
    QCOMPARE(types.first().valueCents, 100000);

    // 1 ÷ (0.25 + 0.09 + 0.04)
    QCOMPARE(Allocation::equalLines(lines), 1.0 / 0.38);
    QCOMPARE(Allocation::equalLines({}), 0.0);
}

void CalcTest::allocationFollowsTheEuro()
{
    // 1 100 € of dollars: at 10 % more for the euro, they are worth 1 000 €.
    QCOMPARE(std::round(Allocation::currencyEffect(110000, 10)), -10000.0);
    QCOMPARE(std::round(Allocation::currencyEffect(90000, -10)), 10000.0);
    QCOMPARE(Allocation::currencyEffect(90000, 0), 0.0);
    // The euro went from 1.10 to 0.99 dollars: a tenth of the value of today
    // comes from the rate.
    QCOMPARE(std::round(Allocation::pastCurrencyEffect(100000, 1.10, 0.99)), 10000.0);
    QCOMPARE(std::round(Allocation::pastCurrencyEffect(100000, 1.0, 1.1)), -10000.0);
    QCOMPARE(Allocation::pastCurrencyEffect(100000, 0, 1.1), 0.0);
}

QTEST_GUILESS_MAIN(CalcTest)
#include "calc_test.moc"
