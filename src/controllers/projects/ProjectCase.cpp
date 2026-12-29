#include "ProjectCase.h"

#include "calc/CashFlowCalc.h"
#include "calc/NetWorthCalc.h"
#include "calc/ProjectScript.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/NetWorthScope.h"
#include "db/Database.h"
#include "utils/Money.h"
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace {

constexpr double kHalfCent = 0.005;
constexpr double kPercent = 100.0;

// The average income and spending of the full months since the first row.
std::pair<double, double> monthlyFlows(const QVector<Data::Transaction>& rows, const QDate& today)
{
    const CashFlowCalc::Result result = CashFlowCalc::compute(rows, today);
    qint64 income = 0;
    qint64 spending = 0;
    int count = 0;
    // The last month is the current one: it is not complete.
    for (qsizetype month = 0; month + 1 < result.months.size(); ++month) {
        if (count == 0 && result.incomeCents.at(month) == 0 && result.spendingCents.at(month) == 0) {
            continue;
        }
        ++count;
        income += result.incomeCents.at(month);
        spending += result.spendingCents.at(month);
    }
    const double months = std::max(1, count);
    return {Money::roundToCents(Money::fromCents(income) / months), Money::roundToCents(Money::fromCents(spending) / months)};
}

} // namespace

ProjectContext ProjectContext::load()
{
    ProjectContext context;
    context.today = QDate::currentDate();
    Database& db = Database::instance();
    QVector<Data::Transaction> rows;
    for (const NetWorthScope::ScopeAccount& scoped : NetWorthScope::load(true)) {
        if (!scoped.hasRate) {
            continue;
        }
        Account account;
        account.id = scoped.account.id;
        account.name = scoped.account.name;
        account.balance = Money::fromCents(NetWorthCalc::valueCentsAt(scoped.history, context.today));
        if (Data::isSavings(scoped.account)) {
            const double rate = scoped.history.rate;
            account.ceiling = Money::fromCents(SavingsCalc::ceilingCents(scoped.account)) * rate;
            account.percent = SavingsForecast::percentAt(db.loadSavingsRates(account.id), context.today).value_or(0.0);
            account.usualMonthly = std::round(SavingsForecast::usualMonthlyCents(scoped.ownHistory(), context.today)
                                              * rate / Money::kCentsPerUnit);
        }
        context.accounts.append(account);
        if (scoped.account.inNetWorth) {
            context.netWorth += account.balance;
            rows += NetWorthScope::convertedRows(scoped);
        }
    }
    std::tie(context.monthlyIncome, context.monthlySpending) = monthlyFlows(rows, context.today);
    return context;
}

const ProjectContext::Account* ProjectContext::account(int id) const
{
    const auto found = std::find_if(accounts.cbegin(), accounts.cend(), [id](const Account& account) { return account.id == id; });
    return found == accounts.cend() ? nullptr : &*found;
}

Data::Project ProjectCase::inSituation(const Data::Project& project, int index)
{
    return project.situations.isEmpty()
        ? project : ProjectScript::inSituation(project, project.situations.at(std::clamp<qsizetype>(index, 0, project.situations.size() - 1)));
}

ProjectCase::ProjectCase(const Data::Project& project, const ProjectContext& context, bool returns)
    : m_project(project)
    , m_context(context)
    , m_sheet(project, {})
{
    for (const Data::ProjectAccount& used : m_project.accounts) {
        const ProjectContext::Account* account = m_context.account(used.accountId);
        if (account == nullptr) {
            continue;
        }
        const double keep = Money::fromCents(used.keepCents);
        ProjectSavings::Plan plan;
        plan.start = std::max(0.0, account->balance - keep);
        plan.percent = returns ? used.percent : 0.0;
        plan.monthly = Money::fromCents(used.monthlyCents);
        if (account->ceiling > 0) {
            plan.ceiling = std::max(0.0, account->ceiling - std::min(keep, std::max(0.0, account->balance)));
        }
        m_series.append({used.accountId, plan.percent, ProjectSavings::project(plan, kMaxMonths)});
    }
    for (qsizetype i = 0; i < m_project.events.size() && m_first == 0; ++i) {
        m_first = m_project.events.at(i).sale || m_project.events.at(i).skipped ? 0 : static_cast<int>(i) + 1;
    }
    // The date of the first purchase, then the average return at this date.
    m_sheet.setOutside(outside());
    m_months = static_cast<int>(m_sheet.month(m_first).number);
    m_sheet.setOutside(outside());
}

void ProjectCase::setMonths(int months)
{
    m_months = std::clamp(months, 0, kMaxMonths);
    m_sheet.setMonth(m_first, m_months);
    m_planned.reset();
    m_sheet.setOutside(outside());
}

const ProjectCase::Series* ProjectCase::seriesOf(int accountId) const
{
    const auto found = std::find_if(m_series.cbegin(), m_series.cend(),
                                    [accountId](const Series& series) { return series.accountId == accountId; });
    return found == m_series.cend() ? nullptr : &*found;
}

double ProjectCase::accountAt(int accountId, int month) const
{
    const Series* series = seriesOf(accountId);
    return series == nullptr ? 0 : series->points.at(std::clamp(month, 0, kMaxMonths)).value;
}

double ProjectCase::outsideAt(int accountId, int month) const
{
    const Series* series = seriesOf(accountId);
    return series == nullptr ? 0 : series->points.at(std::clamp(month, 0, kMaxMonths)).outside;
}

double ProjectCase::extraAt(int month) const { return m_sheet.savingsAt(month).number - accountsAt(month); }

const ProjectSheet::Wealth* ProjectCase::plannedAt(int month) const
{
    if (!m_sheet.fromToday()) {
        return nullptr;
    }
    if (!m_planned) {
        m_planned = m_sheet.savingsOnly(kMaxMonths);
    }
    return m_planned->months.isEmpty() ? nullptr : &m_planned->months.at(std::clamp<qsizetype>(month, 0, m_planned->months.size() - 1));
}

double ProjectCase::savingsAt(int month) const
{
    const ProjectSheet::Wealth* planned = plannedAt(month);
    return planned == nullptr ? m_sheet.savingsAt(month).number : planned->savings;
}

double ProjectCase::gainsAt(int month) const
{
    const ProjectSheet::Wealth* planned = plannedAt(month);
    return planned == nullptr ? 0 : planned->gains;
}

double ProjectCase::accountsAt(int month) const
{
    double sum = 0;
    for (const Series& series : m_series) {
        sum += series.points.at(std::clamp(month, 0, kMaxMonths)).value;
    }
    return sum;
}

double ProjectCase::monthlyPayments() const
{
    if (const ProjectSheet::Wealth* planned = plannedAt(1)) {
        return planned->saved;
    }
    double sum = 0;
    for (const Data::ProjectAccount& account : m_project.accounts) {
        if (seriesOf(account.accountId) != nullptr) {
            sum += Money::fromCents(account.monthlyCents);
        }
    }
    return sum;
}

std::optional<int> ProjectCase::readyMonth() const
{
    const ProjectSheet::Value needed = m_first == 0 ? ProjectSheet::Value{} : m_sheet.ownMoney(m_first);
    if (m_first == 0 || !needed.ok()) {
        return std::nullopt;
    }
    for (int month = 0; month <= kMaxMonths; ++month) {
        if (savingsAt(month) >= needed.number - kHalfCent) {
            return month;
        }
    }
    return std::nullopt;
}

double ProjectCase::monthlyIncome() const
{
    return m_project.incomeCents ? Money::fromCents(*m_project.incomeCents) : m_context.monthlyIncome;
}

ProjectSheet::Outside ProjectCase::outside() const
{
    ProjectSheet::Outside outside;
    outside.monthlyIncome = monthlyIncome();
    outside.monthlySpending = m_context.monthlySpending;
    outside.netWorth = m_context.netWorth;
    outside.today = m_context.today;
    outside.savings.reserve(kMaxMonths + 1);
    for (int month = 0; month <= kMaxMonths; ++month) {
        outside.savings.append(accountsAt(month));
    }
    const double atDate = accountsAt(m_months);
    for (const Series& series : m_series) {
        outside.averageReturn += atDate > 0 ? series.points.at(m_months).value / atDate * series.percent / kPercent : 0;
    }
    for (const ProjectContext::Account& account : m_context.accounts) {
        outside.accounts.insert(ProjectSheet::normalized(ProjectSheet::cleanName(account.name)), account.balance);
    }
    return outside;
}

QVector<Data::ProjectProblem> ProjectCase::problems() const
{
    QVector<Data::ProjectProblem> result = m_project.problems;
    QStringList known;
    const auto add = [&result, &known](int line, const QString& error) {
        if (!error.isEmpty() && !known.contains(error)) {
            known.append(error);
            result.append({line, error});
        }
    };
    for (const Data::ProjectLine& line : m_project.lines) {
        add(line.id, m_sheet.line(line.id).error);
    }
    for (const Data::ProjectLoan& loan : m_project.loans) {
        add(loan.id, m_sheet.loan(loan.id).error);
        add(loan.id, m_sheet.cell(loan.id, loan.maxPayment).error);
    }
    for (const Data::ProjectPeriod& period : m_project.periods) {
        add(period.id, m_sheet.periodError(period));
    }
    add(m_project.outlook.id, m_sheet.outlook().error);
    for (qsizetype i = 0; i < m_project.situations.size() && m_project.outlook.exists(); ++i) {
        add(m_project.situations.at(i).id, m_sheet.situation(static_cast<int>(i)).outlook().error);
    }
    if (m_project.problems.isEmpty()) {
        for (qsizetype i = 0; i < m_project.events.size(); ++i) {
            add(m_project.events.at(i).id, m_sheet.month(static_cast<int>(i) + 1).error);
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.line < b.line; });
    return result;
}

ProjectCase::Span ProjectCase::paidMonths(const Data::ProjectLoan& loan) const
{
    const ProjectSheet::LoanValue value = m_sheet.loan(loan.id);
    const int bought = static_cast<int>(m_sheet.month(loan.step).number);
    if (!value.ok() || value.loan.months <= 0) {
        return {bought + 1, bought};
    }
    int last = bought + value.loan.months;
    if (const int sale = m_sheet.otherSide(loan.step); sale > 0) {
        last = std::clamp(static_cast<int>(m_sheet.month(sale).number), bought, last);
    }
    return {bought + 1, last};
}

double ProjectCase::highestPayment() const
{
    double most = 0;
    for (const Data::ProjectLoan& start : m_project.loans) {
        if (m_sheet.isSkipped(start.step)) {
            continue;
        }
        const int month = paidMonths(start).first;
        double sum = 0;
        for (const Data::ProjectLoan& loan : m_project.loans) {
            if (m_sheet.isSkipped(loan.step)) {
                continue;
            }
            const Span span = paidMonths(loan);
            sum += span.first <= month && month <= span.last ? m_sheet.loan(loan.id).loan.payment : 0;
        }
        most = std::max(most, sum);
    }
    return most;
}
