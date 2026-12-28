#include "ProjectCase.h"

#include "calc/CashFlowCalc.h"
#include "calc/NetWorthCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/NetWorthScope.h"
#include "db/Database.h"
#include "utils/Money.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace {

constexpr double kHalfCent = 0.005;
constexpr double kPercent = 100.0;

int monthsBetween(const QDate& from, const QDate& to)
{
    return ((to.year() - from.year()) * LoanCalc::kMonthsPerYear) + to.month() - from.month();
}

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

ProjectCase::ProjectCase(const Data::Project& project, const ProjectContext& context, bool returns)
    : m_project(project)
    , m_context(context)
    , m_months(std::clamp(monthsBetween(context.today, project.date), 0, kMaxMonths))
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
    m_sheet.setOutside(outside());
}

void ProjectCase::setMonths(int months)
{
    m_months = std::clamp(months, 0, kMaxMonths);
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

double ProjectCase::savingsAt(int month) const
{
    double sum = 0;
    for (const Series& series : m_series) {
        sum += series.points.at(std::clamp(month, 0, kMaxMonths)).value;
    }
    return sum;
}

double ProjectCase::monthlyPayments() const
{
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
    const ProjectSheet::Value needed = m_sheet.ownMoney();
    if (!needed.ok()) {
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
    outside.savingsToday = Money::roundToCents(savingsAt(0));
    const double atDate = savingsAt(m_months);
    outside.savingsAtDate = Money::roundToCents(atDate);
    for (const Series& series : m_series) {
        outside.averageReturn += atDate > 0 ? series.points.at(m_months).value / atDate * series.percent / kPercent : 0;
    }
    for (const ProjectContext::Account& account : m_context.accounts) {
        outside.accounts.insert(ProjectSheet::normalized(ProjectSheet::cleanName(account.name)), account.balance);
    }
    return outside;
}
