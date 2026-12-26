#include "RegularOperationsController.h"

#include "calc/CashFlowCalc.h"
#include "calc/TransferMatcher.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/NetWorthScope.h"
#include "db/Database.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QSet>

#include <algorithm>

namespace {

constexpr int kStatusClearDelayMs = 4000;
constexpr int kMonthsPerYear = 12;
constexpr double kPercent = 100.0;

// True when `category` is the default category `englishName`, in one of the
// languages of the app (as Data::isDefaultAccountCategory()).
bool isCategory(const QString& category, const char* englishName, QStringView frenchName)
{
    return category.compare(QLatin1String(englishName), Qt::CaseInsensitive) == 0
           || category.compare(frenchName, Qt::CaseInsensitive) == 0
           || category.compare(QCoreApplication::translate("DefaultCategories", englishName), Qt::CaseInsensitive) == 0;
}

} // namespace

RegularOperationsController::RegularOperationsController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{
}

QString RegularOperationsController::rhythmText(int periodMonths)
{
    switch (periodMonths) {
    case 1: return tr("Every month");
    case kMonthsPerYear: return tr("Every year");
    default: return tr("Every %1 months").arg(periodMonths);
    }
}

QVariantList RegularOperationsController::rhythms() const
{
    QVariantList result;
    for (const int months : Data::kRegularPeriods) {
        result.append(QVariantMap{{"value", months}, {"label", rhythmText(months)}});
    }
    return result;
}

Data::RegularKind RegularOperationsController::guessKind(const Data::Transaction& row, bool transfer) const
{
    if (row.credit > 0.0) {
        return Data::RegularKind::Income;
    }
    if (transfer || Data::isInternalTransfer(row) || isCategory(row.category, "Transfers", u"Virements")
        || isCategory(row.category, "Investments", u"Investissements")
        || isCategory(row.category, "Savings and investments", u"\u00c9pargne et investissements")) {
        return Data::RegularKind::Transfer;
    }
    if (isCategory(row.category, "Housing", u"Logement") || isCategory(row.category, "Utilities", u"Factures")
        || isCategory(row.category, "Taxes and fees", u"Imp\u00f4ts et frais")) {
        return Data::RegularKind::Bill;
    }
    return Data::RegularKind::Subscription;
}

void RegularOperationsController::reload()
{
    const QVector<NetWorthScope::ScopeAccount> all = NetWorthScope::load(true);
    QHash<int, const NetWorthScope::ScopeAccount*> accounts;
    QVector<Data::Transaction> rows;       // of the current accounts
    QVector<Data::Transaction> everyRow;
    QVector<Data::Transaction> incomeRows; // of the net worth, in the main currency
    QVector<NetWorthScope::ScopeAccount> inTotals;
    QSet<int> netWorth;
    m_rows.clear();
    for (const NetWorthScope::ScopeAccount& account : all) {
        everyRow += account.history.rows;
        if (account.account.inNetWorth) {
            netWorth.insert(account.account.id);
        }
        if (account.group != NetWorthScope::Group::DayToDay) {
            continue;
        }
        accounts.insert(account.account.id, &account);
        rows += account.history.rows;
        if (account.account.inNetWorth) {
            inTotals.append(account);
            if (account.hasRate) {
                incomeRows += NetWorthScope::convertedRows(account);
            }
        }
    }
    for (const Data::Transaction& row : std::as_const(rows)) {
        m_rows.insert(row.id, row);
    }
    m_rateNote = NetWorthScope::note(inTotals);

    const QVector<RegularCalc::Payment> payments = RegularCalc::paymentsOf(rows);
    m_known = Database::instance().loadRegularOperations();
    m_confirmed.clear();
    for (const Data::RegularOperation& operation : std::as_const(m_known)) {
        if (!operation.refused && accounts.contains(operation.accountId)) {
            m_confirmed.append(RegularCalc::follow(operation, payments));
        }
    }
    m_found = RegularCalc::detect(payments, m_known);

    // A transfer that the user has not confirmed yet is still a transfer here.
    QSet<int> transferDebits;
    QSet<int> transferCredits;
    const Database& db = Database::instance();
    for (const TransferMatcher::Pair& pair :
         TransferMatcher::find(everyRow, db.allAssetTrades(), netWorth, db.loadTransferRefusals())) {
        if (pair.from.isTransaction()) {
            transferDebits.insert(pair.from.id);
        }
        if (pair.to.isTransaction()) {
            transferCredits.insert(pair.to.id);
        }
    }
    m_found.removeIf([&](const RegularCalc::Series& series) {
        return transferCredits.contains(series.payments.constLast().id);
    });

    m_suggestions.clear();
    for (RegularCalc::Series& series : m_found) {
        const RegularCalc::Payment& last = series.payments.constLast();
        const Data::Transaction row = m_rows.value(last.id);
        Data::RegularOperation& operation = series.operation;
        operation.name = row.name.trimmed().isEmpty() ? operation.pattern : row.name.trimmed();
        operation.kind = guessKind(row, transferDebits.contains(last.id));
        const Data::Account& account = accounts.value(operation.accountId)->account;
        m_suggestions.append(QVariantMap{
            {"name", operation.name},
            {"account", account.name},
            {"rhythm", rhythmText(operation.periodMonths)},
            {"detail", tr("%1 payments since %2")
                           .arg(series.payments.size())
                           .arg(Fmt::dateOrDash(series.payments.constFirst().date))},
            {"amountText", Fmt::money(Money::fromCents(operation.credit ? last.cents : -last.cents),
                                      Fmt::currencyFromCode(account.currency), operation.credit)},
            {"kind", Data::regularKindToDb(operation.kind)},
            {"credit", operation.credit},
        });
    }

    // The confirmed operations, by kind, the largest amount a month first.
    QHash<Data::RegularKind, qint64> totals;
    const QHash<Data::RegularKind, QString> titles = {
        {Data::RegularKind::Subscription, tr("Subscriptions")},
        {Data::RegularKind::Bill, tr("Bills and rent")},
        {Data::RegularKind::Income, tr("Income")},
        {Data::RegularKind::Transfer, tr("Automatic transfers")},
    };
    m_groups.clear();
    for (const Data::RegularKind kind : Data::kRegularKinds) {
        QVector<std::pair<qint64, QVariantMap>> lines;
        for (const RegularCalc::Series& series : std::as_const(m_confirmed)) {
            const Data::RegularOperation& operation = series.operation;
            if (operation.kind != kind) {
                continue;
            }
            const NetWorthScope::ScopeAccount& account = *accounts.value(operation.accountId);
            const Fmt::Currency unit = Fmt::currencyFromCode(account.account.currency);
            const qint64 cents = series.payments.isEmpty() ? operation.amountCents : series.payments.constLast().cents;
            const qint64 month = RegularCalc::monthlyCents(cents, operation.periodMonths);
            const qint64 converted = Money::toCents(Money::fromCents(month) * account.history.rate);
            const bool counted = series.active && account.account.inNetWorth && account.hasRate;
            if (counted) {
                totals[kind] += converted;
            }
            lines.append({series.active ? converted : -1, QVariantMap{
                {"id", operation.id},
                {"name", operation.name},
                {"account", account.account.name},
                {"kind", Data::regularKindToDb(kind)},
                {"credit", operation.credit},
                {"periodMonths", operation.periodMonths},
                {"rhythm", rhythmText(operation.periodMonths)},
                {"lastText", series.payments.isEmpty() ? Fmt::dateOrDash({}) : Fmt::dateOrDash(series.payments.constLast().date)},
                {"nextText", series.active ? Fmt::dateOrDash(series.nextDate) : Fmt::dateOrDash({})},
                {"amountText", Fmt::money(Money::fromCents(cents), unit)},
                {"monthText", Fmt::money(Money::fromCents(month), unit)},
                {"active", series.active},
                {"counted", counted},
            }});
        }
        if (lines.isEmpty()) {
            continue;
        }
        std::stable_sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        QVariantList groupRows;
        for (const auto& line : std::as_const(lines)) {
            groupRows.append(line.second);
        }
        m_groups.append(QVariantMap{
            {"kind", Data::regularKindToDb(kind)},
            {"title", titles.value(kind)},
            {"totalText", Fmt::money(Money::fromCents(totals.value(kind)))},
            {"rows", groupRows},
        });
    }

    // The usual income: the average of the last 12 months that have some.
    const CashFlowCalc::Result flow = CashFlowCalc::compute(incomeRows, QDate::currentDate());
    qint64 income = 0;
    int incomeMonths = 0;
    // Without the current month, which is not complete.
    for (int month = 0; month < CashFlowCalc::kMonths - 1; ++month) {
        if (flow.incomeCents.at(month) > 0) {
            income += flow.incomeCents.at(month);
            ++incomeMonths;
        }
    }
    const qint64 usualIncome = incomeMonths > 0 ? income / incomeMonths : 0;
    const qint64 subscriptions = totals.value(Data::RegularKind::Subscription);
    const qint64 expenses = subscriptions + totals.value(Data::RegularKind::Bill);
    const auto share = [usualIncome](qint64 cents) {
        return usualIncome > 0
            ? tr("%1 % of your usual income")
                  .arg(QLocale().toString(kPercent * static_cast<double>(cents) / static_cast<double>(usualIncome), 'f', 1))
            : tr("no income yet to compare with");
    };
    const auto kpi = [](const QString& label, qint64 cents, const QString& sub) {
        return QVariantMap{{"label", label}, {"value", Fmt::money(Money::fromCents(cents))}, {"sub", sub}, {"tone", 0}};
    };
    QVariantMap left = kpi(tr("Left after the regular expenses"), usualIncome - expenses, tr("a month, for everything else"));
    if (usualIncome == 0) {
        left[QStringLiteral("value")] = QStringLiteral("—");
        left[QStringLiteral("sub")] = tr("no income yet to compare with");
    }
    m_kpis = {
        KpiHelp::explained(kpi(tr("Subscriptions a month"), subscriptions, share(subscriptions)),
                           tr("What your subscriptions cost for one month, with the yearly ones spread over the year."),
                           tr("the sum of the last payment of each subscription ÷ its number of months. An operation that has stopped does not count.")),
        KpiHelp::explained(kpi(tr("Subscriptions a year"), subscriptions * kMonthsPerYear, tr("at the prices of today")),
                           tr("What your subscriptions cost for one year if nothing changes."),
                           tr("subscriptions a month × 12.")),
        KpiHelp::explained(kpi(tr("Regular expenses a month"), expenses, share(expenses)),
                           tr("The money that goes out each month before any other spending: the subscriptions, the bills and the rent."),
                           tr("subscriptions + bills and rent, for one month. The automatic transfers are not in it.")),
        KpiHelp::explained(left,
                           tr("What is left of your usual income after the regular expenses."),
                           tr("usual income − regular expenses. Usual income = the average income of the last 11 full months that have some.")),
    };
    emit changed();
}

const RegularCalc::Series* RegularOperationsController::seriesOf(int operationId) const
{
    const auto found = std::find_if(m_confirmed.cbegin(), m_confirmed.cend(), [operationId](const RegularCalc::Series& series) {
        return series.operation.id == operationId;
    });
    return found == m_confirmed.cend() ? nullptr : &*found;
}

bool RegularOperationsController::save(const Data::RegularOperation& operation, const QString& success)
{
    Database& db = Database::instance();
    const bool ok = operation.id < 0 ? db.addRegularOperation(operation) >= 0 : db.updateRegularOperation(operation);
    if (!ok) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not save the regular operation"));
        return false;
    }
    reload();
    m_status.show(StatusMessage::Level::Success, success);
    return true;
}

bool RegularOperationsController::confirm(int index, const QString& kind)
{
    if (index < 0 || index >= m_found.size()) {
        return false;
    }
    Data::RegularOperation operation = m_found.at(index).operation;
    return Data::regularKindFromDb(kind, operation.kind) && save(operation, tr("✓  Regular operation added"));
}

bool RegularOperationsController::refuse(int index)
{
    if (index < 0 || index >= m_found.size()) {
        return false;
    }
    Data::RegularOperation operation = m_found.at(index).operation;
    operation.refused = true;
    return save(operation, tr("✓  Not a regular operation"));
}

int RegularOperationsController::confirmAll()
{
    int added = 0;
    for (const RegularCalc::Series& series : std::as_const(m_found)) {
        if (Database::instance().addRegularOperation(series.operation) >= 0) {
            ++added;
        }
    }
    const bool complete = added == m_found.size();
    reload();
    m_status.show(complete ? StatusMessage::Level::Success : StatusMessage::Level::Danger,
                  complete ? tr("✓  %1 regular operation(s) added").arg(added)
                           : tr("⚠  Could not save every regular operation"));
    return added;
}

bool RegularOperationsController::change(int operationId, const QString& name, const QString& kind, int periodMonths)
{
    const RegularCalc::Series* series = seriesOf(operationId);
    if (series == nullptr) {
        return false;
    }
    Data::RegularOperation operation = series->operation;
    operation.name = name.trimmed();
    operation.periodMonths = periodMonths;
    return Data::regularKindFromDb(kind, operation.kind) && save(operation, tr("✓  Regular operation saved"));
}

bool RegularOperationsController::stop(int operationId)
{
    const RegularCalc::Series* series = seriesOf(operationId);
    if (series == nullptr) {
        return false;
    }
    Data::RegularOperation operation = series->operation;
    operation.refused = true;
    return save(operation, tr("✓  Not a regular operation any more"));
}

QVariantMap RegularOperationsController::periodsByRow() const
{
    QVariantMap periods;
    for (const RegularCalc::Series& series : m_confirmed) {
        for (const RegularCalc::Payment& payment : series.payments) {
            periods.insert(QString::number(payment.id), series.operation.periodMonths);
        }
    }
    return periods;
}

bool RegularOperationsController::setRhythmOfRow(int transactionId, int periodMonths)
{
    reload(); // the row can have changed
    for (const RegularCalc::Series& series : std::as_const(m_confirmed)) {
        const bool mine = std::any_of(series.payments.cbegin(), series.payments.cend(),
                                      [transactionId](const RegularCalc::Payment& payment) { return payment.id == transactionId; });
        if (mine) {
            Data::RegularOperation operation = series.operation;
            if (periodMonths == 0) {
                return stop(operation.id);
            }
            operation.periodMonths = periodMonths;
            return save(operation, tr("✓  Regular operation saved"));
        }
    }
    if (periodMonths == 0) {
        return true;
    }

    const QVector<Data::Transaction> row = {m_rows.value(transactionId)};
    const QVector<RegularCalc::Payment> payments = RegularCalc::paymentsOf(row);
    if (payments.isEmpty()) {
        m_status.show(StatusMessage::Level::Danger, tr("⚠  Could not find a name to recognize the next payments"));
        return false;
    }
    const RegularCalc::Payment& payment = payments.constFirst();
    // The answer "not regular" of before does not count any more.
    for (const Data::RegularOperation& operation : std::as_const(m_known)) {
        if (operation.refused && operation.accountId == payment.accountId && operation.credit == payment.credit
            && operation.pattern == payment.key && RegularCalc::similarAmounts(operation.amountCents, payment.cents)) {
            Database::instance().removeRegularOperation(operation.id);
        }
    }
    Data::RegularOperation operation;
    operation.accountId = payment.accountId;
    operation.name = row.constFirst().name.trimmed().isEmpty() ? payment.key : row.constFirst().name.trimmed();
    operation.pattern = payment.key;
    operation.credit = payment.credit;
    operation.amountCents = payment.cents;
    operation.date = payment.date;
    operation.periodMonths = periodMonths;
    operation.kind = guessKind(row.constFirst(), false);
    return save(operation, tr("✓  Regular operation added"));
}
