#include "SavingsAccountController.h"

#include "calc/SavingsCalc.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/investments/InvestmentsController.h"
#include "db/Database.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <optional>

using KpiHelp::explained;

namespace {

constexpr double kPercent = 100.0;
constexpr double kValueAxisHeadroom = 1.1; // 10 % above the highest balance
constexpr int kMaxMonths = 240;
constexpr int kMoneyDecimals = 2;

const QString kDeposit = QStringLiteral("deposit");
const QString kWithdrawal = QStringLiteral("withdrawal");
const QString kInterest = QStringLiteral("interest");

int toneOf(qint64 cents)
{
    if (cents > 0) {
        return 1;
    }
    return cents < 0 ? -1 : 0;
}

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

// An amount as the text of a form field: no group separator, the decimal
// separator of the language.
QString fieldText(qint64 cents)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(Money::fromCents(cents), 'f', kMoneyDecimals);
}

qint64 netCents(const Data::Transaction& row)
{
    return Money::toCents(row.credit) - Money::toCents(row.debit);
}

QString kindOf(const Data::Transaction& row)
{
    if (SavingsCalc::isInterest(row)) {
        return kInterest;
    }
    return netCents(row) < 0 ? kWithdrawal : kDeposit;
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

// The category and subcategory of the list whose name says "interest".
void useInterestCategory(Data::Transaction& row)
{
    for (const Data::Category& category : Database::instance().loadCategories()) {
        Data::Transaction probe;
        probe.credit = 1.0;
        probe.category = category.name;
        if (SavingsCalc::isInterest(probe)) {
            row.category = category.name;
            row.subcategory.clear();
            return;
        }
        for (const Data::Subcategory& subcategory : category.subcategories) {
            probe.subcategory = subcategory.name;
            if (SavingsCalc::isInterest(probe)) {
                row.category = category.name;
                row.subcategory = subcategory.name;
                return;
            }
        }
    }
}

} // namespace

SavingsAccountController::SavingsAccountController(QObject* parent)
    : QObject(parent)
{}

void SavingsAccountController::setAccountId(int accountId)
{
    if (accountId == m_accountId) {
        return;
    }
    m_accountId = accountId;
    setError({});
    reload();
}

void SavingsAccountController::setMonths(int months)
{
    const int bounded = std::clamp(months, 0, kMaxMonths);
    if (bounded == m_months) {
        return;
    }
    m_months = bounded;
    computeChart();
    emit changed();
}

QString SavingsAccountController::details() const
{
    QStringList parts;
    for (const QString& part : {m_account.type, m_account.category}) {
        if (!part.isEmpty()) {
            parts.append(part);
        }
    }
    return parts.join(QStringLiteral(" · "));
}

QString SavingsAccountController::currencySymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(m_account.currency));
}

QString SavingsAccountController::todayIso() const
{
    return QDate::currentDate().toString(Qt::ISODate);
}

QString SavingsAccountController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(m_account.currency), plus);
}

void SavingsAccountController::setError(const QString& message)
{
    if (m_error != message) {
        m_error = message;
        emit errorChanged();
    }
}

void SavingsAccountController::reload()
{
    m_account = {};
    m_history = {};
    Database& db = Database::instance();
    for (const Data::Account& account : db.loadAccounts()) {
        if (account.id == m_accountId && Data::isSavings(account)) {
            m_account = account;
            break;
        }
    }
    if (exists()) {
        m_history.accountId = m_account.id;
        m_history.rows = db.transactionsForAccount(m_account.id);
        m_history.checkpoints = db.loadBalanceCheckpoints(m_account.id);
    }
    compute();
    emit changed();
}

void SavingsAccountController::compute()
{
    computeRows();
    computeKpis();
    computeChart();
}

void SavingsAccountController::computeKpis()
{
    m_kpis.clear();
    if (!exists()) {
        return;
    }
    const QDate today = QDate::currentDate();
    const QDate yearStart(today.year(), 1, 1);
    const qint64 value = NetWorthCalc::valueCentsAt(m_history, today);
    const qint64 atYearStart = NetWorthCalc::startCents(m_history, yearStart, today);
    const qint64 interest = SavingsCalc::interestCents(m_history.rows, yearStart, today);
    const qint64 added = value - atYearStart - interest;

    m_kpis.append(explained(kpi(tr("Balance"), money(value),
                      m_lastValuationText.isEmpty() ? tr("from the operations")
                                                    : tr("last valuation: %1").arg(m_lastValuationText),
                      0),
                  tr("What the account holds today."),
                  tr("the last valuation, plus the operations after it. With no valuation: the balance before the first operation, plus every operation.")));
    m_kpis.append(explained(kpi(tr("Added This Year"), money(added, true), tr("change since 1 January, without the interest"),
                      toneOf(added)),
                  tr("How much the account grew this year without the interest. The money already there when its data begins does not count; the gap between a valuation and your operations does."),
                  tr("balance today − balance on 1 January (or the first balance, when it starts later) − interest of the year.")));
    m_kpis.append(explained(kpi(tr("Interest This Year"), money(interest),
                      tr("%1 last year").arg(money(SavingsCalc::interestCents(
                          m_history.rows, yearStart.addYears(-1), yearStart.addDays(-1)))),
                      toneOf(interest)),
                  tr("The interest that the account received this year."),
                  tr("the sum of the credits since 1 January whose category, name or description says \"interest\".")));
    const qint64 ceiling = SavingsCalc::ceilingCents(m_account.type);
    if (ceiling > 0) {
        const qint64 room = std::max<qint64>(0, ceiling - value);
        const double pct = std::max(0.0, static_cast<double>(value) / static_cast<double>(ceiling) * kPercent);
        m_kpis.append(explained(kpi(tr("Room Under the Ceiling"), money(room),
                          tr("%1 % of %2").arg(QLocale().toString(std::floor(pct), 'f', 0), money(ceiling)), 0),
                  tr("What you can still put in this regulated account before its legal ceiling."),
                  tr("ceiling − balance, never below 0. In %: balance ÷ ceiling.")));
    }
}

void SavingsAccountController::computeChart()
{
    m_timestamps.clear();
    m_values.clear();
    m_valuationPoints.clear();
    m_valueMin = 0;
    m_valueMax = 1;
    const QDate today = QDate::currentDate();
    const QDate from = m_months > 0 ? today.addMonths(-m_months) : QDate();
    const QVector<SavingsCalc::BalancePoint> points = SavingsCalc::balancePoints(m_history, from, today);

    QDate start = m_months > 0 ? from : (points.isEmpty() ? today : points.first().date);
    if (start >= today) {
        start = today.addDays(-1); // an axis needs a width
    }
    m_minTimeMs = msOf(start);
    m_maxTimeMs = msOf(today);

    double highest = 0;
    double lowest = 0;
    for (const SavingsCalc::BalancePoint& point : points) {
        const double value = Money::fromCents(point.cents);
        m_timestamps.append(msOf(point.date));
        m_values.append(value);
        highest = std::max(highest, value);
        lowest = std::min(lowest, value);
    }
    for (const Data::AccountBalanceCheckpoint& valuation : m_history.checkpoints) {
        if (!valuation.date.isValid() || valuation.date < start || valuation.date > today) {
            continue;
        }
        m_valuationPoints.append(QVariantMap{
            {"t", msOf(valuation.date)},
            {"value", valuation.balance},
            {"dateText", Fmt::dateOrDash(valuation.date)},
            {"valueText", money(Money::toCents(valuation.balance))},
        });
        highest = std::max(highest, valuation.balance);
        lowest = std::min(lowest, valuation.balance);
    }
    m_valueMin = lowest * kValueAxisHeadroom;
    m_valueMax = highest > 0 ? highest * kValueAxisHeadroom : 1.0;
}

void SavingsAccountController::computeRows()
{
    m_operations.clear();
    m_valuations.clear();
    m_lastValuationIso.clear();
    m_lastValuationText.clear();

    const auto kindText = [](const QString& kind) {
        if (kind == kInterest) {
            return tr("Interest");
        }
        return kind == kWithdrawal ? tr("Withdrawal") : tr("Deposit");
    };

    const QHash<int, qint64> balances = SavingsCalc::balancesAfter(m_history);
    QVector<Data::Transaction> rows = m_history.rows;
    std::sort(rows.begin(), rows.end(), [](const Data::Transaction& a, const Data::Transaction& b) {
        const QDate dateA = Data::bookingDate(a);
        const QDate dateB = Data::bookingDate(b);
        return dateA != dateB ? dateA > dateB : a.id > b.id;
    });
    for (const Data::Transaction& row : rows) {
        const QDate booked = Data::bookingDate(row);
        const QString kind = kindOf(row);
        const auto balance = balances.constFind(row.id);
        m_operations.append(QVariantMap{
            {"id", row.id},
            {"kind", kind},
            {"kindText", kindText(kind)},
            {"dateIso", booked.isValid() ? booked.toString(Qt::ISODate) : QString()},
            {"dateText", Fmt::dateOrDash(booked)},
            {"name", row.name},
            {"category", row.category},
            {"subcategory", row.subcategory},
            {"internalTransfer", Data::isInternalTransfer(row)},
            {"imported", !row.sourceTemplate.isEmpty()},
            {"amountText", money(netCents(row), true)},
            {"balanceText", balance == balances.cend() ? QStringLiteral("—") : money(*balance)},
            {"amountField", fieldText(std::abs(netCents(row)))},
        });
    }

    QVector<Data::AccountBalanceCheckpoint> valuations = m_history.checkpoints;
    std::sort(valuations.begin(), valuations.end(),
              [](const Data::AccountBalanceCheckpoint& a, const Data::AccountBalanceCheckpoint& b) {
                  return a.date != b.date ? a.date > b.date : a.id > b.id;
              });
    const QDate today = QDate::currentDate();
    for (const Data::AccountBalanceCheckpoint& valuation : valuations) {
        const std::optional<qint64> expected = SavingsCalc::expectedCents(m_history, valuation);
        const qint64 gap = expected ? Money::toCents(valuation.balance) - *expected : 0;
        m_valuations.append(QVariantMap{
            {"id", valuation.id},
            {"dateIso", valuation.date.isValid() ? valuation.date.toString(Qt::ISODate) : QString()},
            {"dateText", Fmt::dateOrDash(valuation.date)},
            {"valueText", money(Money::toCents(valuation.balance))},
            {"expectedText", expected ? money(*expected) : QString()},
            {"gapText", expected ? money(gap, gap != 0) : QString()},
            {"gapTone", toneOf(gap)},
            {"note", valuation.note},
            {"valueField", fieldText(Money::toCents(valuation.balance))},
        });
        if (m_lastValuationIso.isEmpty() && valuation.date.isValid() && valuation.date <= today) {
            m_lastValuationIso = valuation.date.toString(Qt::ISODate);
            m_lastValuationText = Fmt::dateOrDash(valuation.date);
        }
    }
}

bool SavingsAccountController::saveOperation(int id, const QString& kind, const QString& dateIso,
                                             const QString& amount, const QString& name, const QString& category,
                                             const QString& subcategory, bool internalTransfer)
{
    const QDate date = QDate::fromString(dateIso.trimmed(), Qt::ISODate);
    if (!date.isValid()) {
        setError(tr("The date is not valid: use yyyy-MM-dd."));
        return false;
    }
    double value = 0.0;
    if (!InvestmentsController::parseNumber(amount, value) || !Money::isValid(value) || Money::toCents(value) <= 0) {
        setError(tr("The amount must be a number above 0."));
        return false;
    }

    Data::Transaction row;
    if (id >= 0) {
        const auto found = std::find_if(m_history.rows.cbegin(), m_history.rows.cend(),
                                        [id](const Data::Transaction& candidate) { return candidate.id == id; });
        if (found == m_history.rows.cend()) {
            setError(tr("This operation is not in the account any more."));
            return false;
        }
        row = *found;
    }
    const bool wasTransfer = Data::isInternalTransfer(row);

    // The day of the operation is its booking date. The operation date of the
    // bank stays when it was another day.
    if (date != Data::bookingDate(row)) {
        if (!row.operationDate.isValid() || row.operationDate == row.confirmationDate
            || !row.confirmationDate.isValid()) {
            row.operationDate = date;
        }
        row.confirmationDate = date;
    }
    const qint64 net = (kind == kWithdrawal ? -1 : 1) * Money::toCents(value);
    if (net != netCents(row)) {
        row.credit = net > 0 ? Money::fromCents(net) : 0.0;
        row.debit = net < 0 ? Money::fromCents(-net) : 0.0;
    }
    row.name = name.trimmed();
    row.category = category;
    row.subcategory = category.isEmpty() ? QString() : subcategory;

    if (kind == kInterest) {
        if (row.category.isEmpty()) {
            useInterestCategory(row);
        }
        if (row.name.isEmpty()) {
            row.name = tr("Interest");
        }
        if (!SavingsCalc::isInterest(row)) {
            setError(tr("Put the word \"interest\" in the name, or choose a category with that word: the app "
                        "finds the interest by it."));
            return false;
        }
    } else if (SavingsCalc::isInterest(row)) {
        setError(tr("The name or the category of this operation says \"interest\": change it, or choose Interest."));
        return false;
    } else if (row.name.isEmpty()) {
        row.name = kind == kWithdrawal ? tr("Withdrawal") : tr("Deposit");
    }

    Database& db = Database::instance();
    bool done = false;
    if (id < 0) {
        row.transferId = internalTransfer ? 1 : 0;
        done = db.addTransaction(m_accountId, row) >= 0;
    } else {
        done = db.changeTransaction(row)
               && (internalTransfer == wasTransfer || db.setInternalTransfer(id, internalTransfer));
    }
    // The first write can work and the second fail: show what is saved.
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}

bool SavingsAccountController::removeOperation(int id)
{
    Database& db = Database::instance();
    const bool done = db.removeTransaction(id);
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}

bool SavingsAccountController::saveValuation(int id, const QString& dateIso, const QString& value, const QString& note)
{
    const QDate date = QDate::fromString(dateIso.trimmed(), Qt::ISODate);
    if (!date.isValid()) {
        setError(tr("The date is not valid: use yyyy-MM-dd."));
        return false;
    }
    if (date > QDate::currentDate()) {
        setError(tr("A valuation is a balance that you read: its date cannot be after today."));
        return false;
    }
    double balance = 0.0;
    if (value.trimmed().isEmpty() || !InvestmentsController::parseNumber(value, balance) || !Money::isValid(balance)) {
        setError(tr("The balance must be a number."));
        return false;
    }
    const bool taken = std::any_of(m_history.checkpoints.cbegin(), m_history.checkpoints.cend(),
                                   [&](const Data::AccountBalanceCheckpoint& other) {
                                       return other.date == date && other.id != id;
                                   });
    if (taken) {
        setError(tr("There is already a valuation on that day: change it instead."));
        return false;
    }
    Database& db = Database::instance();
    const bool done = id < 0 ? db.addBalanceCheckpoint(m_accountId, date, balance, note.trimmed()) >= 0
                             : db.updateBalanceCheckpoint(id, date, balance, note.trimmed());
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}

bool SavingsAccountController::removeValuation(int id)
{
    Database& db = Database::instance();
    const bool done = db.removeBalanceCheckpoint(id);
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}
