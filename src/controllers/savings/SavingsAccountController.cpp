#include "SavingsAccountController.h"

#include "calc/InvestmentCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/investments/InvestmentsController.h"
#include "controllers/savings/SavingsText.h"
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
const QString kStarting = QStringLiteral("starting");

const QString kLegalCeiling = QStringLiteral("legal");
const QString kOwnCeiling = QStringLiteral("own");
const QString kNoCeiling = QStringLiteral("none");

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
    if (Data::isStartingBalance(row)) {
        return kStarting;
    }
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
    m_rates.clear();
    Database& db = Database::instance();
    for (const Data::Account& account : db.loadAccounts()) {
        if (account.id == m_accountId
            && (Data::isSavings(account)
                || (Data::isInvestment(account) && db.loadInvestmentAssets(account.id).isEmpty()))) {
            m_account = account;
            break;
        }
    }
    if (exists()) {
        m_history.accountId = m_account.id;
        m_history.rows = db.transactionsForAccount(m_account.id);
        m_history.checkpoints = db.loadBalanceCheckpoints(m_account.id);
        m_rates = db.loadSavingsRates(m_account.id);
    }
    compute();
    emit changed();
}

void SavingsAccountController::compute()
{
    computeRows();
    computeKpis();
    computeChart();
    computeYears();
}

void SavingsAccountController::computeKpis()
{
    m_kpis.clear();
    m_gainNote.clear();
    if (!exists()) {
        return;
    }
    const QDate today = QDate::currentDate();
    const QDate yearStart(today.year(), 1, 1);
    const qint64 value = NetWorthCalc::valueCentsAt(m_history, today);
    const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(m_history);
    const qint64 paidCents = paid.centsAt(today);
    const qint64 gain = SavingsCalc::gainCents(m_history, paid, QDate(), today);
    const qint64 gainThisYear = SavingsCalc::gainCents(m_history, paid, yearStart, today);
    const double gainPct = InvestmentCalc::gainPercent(gain, paidCents);
    const double annualPct = InvestmentCalc::annualizedReturnPercent(paid.flows(today), today, value);

    m_kpis.append(explained(kpi(tr("Valuation"), money(value),
                      m_lastValuationText.isEmpty() ? tr("from the operations")
                                                    : tr("last valuation: %1").arg(m_lastValuationText),
                      0),
                  tr("What the account holds today, with what it earned."),
                  tr("the last valuation, plus the operations after it. With no valuation: the balance before the first operation, plus every operation.")));
    m_kpis.append(explained(kpi(tr("Money Paid In"), money(paidCents),
                      tr("%1 this year").arg(money(paid.addedCents(yearStart, today), true)), 0),
                  tr("The money that you put in the account and that is still there, without what it earned."),
                  tr("deposits − withdrawals, without the interest. The money already there when the data of the account begins counts as paid in.")));
    const QString gainThisYearText = tr("%1 this year").arg(money(gainThisYear, gainThisYear != 0));
    m_kpis.append(explained(kpi(tr("Gains"), money(gain, gain != 0),
                      std::isfinite(gainPct) ? tr("%1 · %2").arg(SavingsText::percent(gainPct), gainThisYearText)
                                             : gainThisYearText,
                      toneOf(gain)),
                  tr("What the account earned (or lost) since its first data: the interest, and the part of the valuations that no operation explains."),
                  tr("valuation − money paid in. In %: gains ÷ money paid in.")));
    const bool longEnough = paid.firstDate.isValid()
                            && paid.firstDate.daysTo(today) >= InvestmentCalc::kMinAnnualizedDays;
    m_kpis.append(explained(kpi(tr("Return per Year"), SavingsText::percent(annualPct),
                      longEnough ? tr("since %1").arg(Fmt::dateOrDash(paid.firstDate))
                                 : tr("after %1 days of data").arg(InvestmentCalc::kMinAnnualizedDays),
                      std::isfinite(annualPct) ? toneOf(gain) : 0),
                  tr("The rate of a year that gives the same result, to compare with the rate that your bank announces. Interest that is not paid yet and not in a valuation does not count."),
                  tr("the yearly rate at which each deposit, from its date to today, grows to the valuation (money-weighted return).")));
    const qint64 fromValuations = gain - SavingsCalc::interestCents(m_history.rows, QDate(), today);
    if (fromValuations != 0) {
        const QString source = gain == fromValuations
            ? tr("The gains come from the valuations: the part that no operation explains.")
            : tr("Of the gains, %1 come from the operations of interest and %2 from the valuations: the part that no "
                 "operation explains.").arg(money(gain - fromValuations, true), money(fromValuations, true));
        m_gainNote = source + QLatin1Char(' ')
                     + tr("If a deposit or a withdrawal is missing, add it: it then counts as money paid in, not as a gain.");
    }
    addTermsKpis();
}

// The rate and the room under the ceiling.
void SavingsAccountController::addTermsKpis()
{
    if (!isSavings()) {
        return;
    }
    const QDate today = QDate::currentDate();
    const std::optional<double> percent = SavingsForecast::percentAt(m_rates, today);
    QString sub = tr("not set");
    if (percent) {
        // The interest of the year up to today, that the bank pays in December.
        const double pending = SavingsForecast::pendingInterestCents(m_history, m_rates, today);
        sub = tr("about %1 to come for this year").arg(money(qRound64(pending)));
    }
    m_kpis.append(explained(kpi(tr("Rate"), percent ? SavingsText::rate(*percent) : QStringLiteral("—"), sub, 0),
                      tr("The rate that your bank pays today, and the interest already earned this year that it has not paid yet."),
                      tr("the interest counts by fortnight, with the rate of each period, on the money that stays for all of the fortnight. The bank pays it on 31 December.")));

    const qint64 ceiling = SavingsCalc::ceilingCents(m_account);
    if (ceiling > 0) {
        const qint64 value = NetWorthCalc::valueCentsAt(m_history, today);
        const qint64 room = std::max<qint64>(0, ceiling - value);
        const double pct = std::max(0.0, static_cast<double>(value) / static_cast<double>(ceiling) * kPercent);
        m_kpis.append(explained(kpi(tr("Room Under the Ceiling"), money(room),
                          tr("%1 % of %2").arg(QLocale().toString(std::floor(pct), 'f', 0), money(ceiling)), 0),
                  tr("What you can still put in this account before its ceiling: yours, or else the legal one of its type."),
                  tr("ceiling − balance, never below 0. In %: balance ÷ ceiling.")));
    }
}

void SavingsAccountController::computeChart()
{
    m_timestamps.clear();
    m_values.clear();
    m_paidIn.clear();
    m_valuationPoints.clear();
    m_valueMin = 0;
    m_valueMax = 1;
    const QDate today = QDate::currentDate();
    const QDate from = m_months > 0 ? today.addMonths(-m_months) : QDate();
    const QVector<SavingsCalc::BalancePoint> points = SavingsCalc::balancePoints(m_history, from, today);

    // The axis starts with the data: no empty months before it.
    QDate start = points.isEmpty() ? (m_months > 0 ? from : today) : points.first().date;
    if (start >= today) {
        start = today.addDays(-1); // an axis needs a width
    }
    m_minTimeMs = msOf(start);
    m_maxTimeMs = msOf(today);

    const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(m_history);
    double highest = 0;
    double lowest = 0;
    for (const SavingsCalc::BalancePoint& point : points) {
        const double value = Money::fromCents(point.cents);
        m_timestamps.append(msOf(point.date));
        const double paidIn = Money::fromCents(paid.centsAt(point.date));
        m_values.append(value);
        m_paidIn.append(paidIn);
        highest = std::max({highest, value, paidIn});
        lowest = std::min({lowest, value, paidIn});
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

void SavingsAccountController::computeYears()
{
    m_yearLabels.clear();
    m_yearAdded.clear();
    m_yearGains.clear();
    const QDate today = QDate::currentDate();
    const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(m_history);
    if (!paid.firstDate.isValid() || paid.firstDate > today) {
        return;
    }
    for (int year = std::max(paid.firstDate.year(), today.year() - kMaxYears + 1); year <= today.year(); ++year) {
        const QDate first(year, 1, 1);
        const QDate last = std::min(QDate(year, 12, 31), today);
        m_yearLabels.append(QString::number(year));
        m_yearAdded.append(Money::fromCents(paid.addedCents(first, last)));
        m_yearGains.append(Money::fromCents(SavingsCalc::gainCents(m_history, paid, first, last)));
    }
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
        if (kind == kStarting) {
            return tr("Starting balance");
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
            {"roundUp", Data::isRoundUp(row)},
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
    const bool wasStarting = Data::isStartingBalance(row);
    const bool starting = kind == kStarting;
    // The checks below read the text of the row, not its old kind.
    row.transferId = 0;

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
        row.name = starting ? tr("Starting balance") : kind == kWithdrawal ? tr("Withdrawal") : tr("Deposit");
    }

    Database& db = Database::instance();
    bool done = false;
    if (id < 0) {
        row.transferId = starting ? Data::kStartingBalance : internalTransfer ? 1 : 0;
        done = db.addTransaction(m_accountId, row) >= 0;
    } else {
        done = db.changeTransaction(row)
               && (starting == wasStarting || db.setStartingBalance(id, starting))
               && (starting || internalTransfer == wasTransfer || db.setInternalTransfer(id, internalTransfer));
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

// ── Rate and ceiling ─────────────────────────────────────────────────────────

QVariantList SavingsAccountController::rates() const
{
    const QDate today = QDate::currentDate();
    QVariantList rows;
    bool currentFound = false;
    for (auto rate = m_rates.crbegin(); rate != m_rates.crend(); ++rate) {
        const bool later = rate->since > today;
        const bool current = !later && !currentFound;
        currentFound = currentFound || current;
        QLocale locale;
        locale.setNumberOptions(QLocale::OmitGroupSeparator);
        rows.append(QVariantMap{
            {"id", rate->id},
            {"dateIso", rate->since.toString(Qt::ISODate)},
            {"dateText", Fmt::dateOrDash(rate->since)},
            {"percentText", SavingsText::rate(rate->percent)},
            {"percentField", locale.toString(rate->percent, 'f', 2)},
            {"state", later ? QStringLiteral("later") : current ? QStringLiteral("now") : QString()},
        });
    }
    return rows;
}

QString SavingsAccountController::ceilingMode() const
{
    if (!m_account.ceilingCents) {
        return kLegalCeiling;
    }
    return *m_account.ceilingCents > 0 ? kOwnCeiling : kNoCeiling;
}

QString SavingsAccountController::ceilingField() const
{
    return m_account.ceilingCents.value_or(0) > 0 ? fieldText(*m_account.ceilingCents) : QString();
}

QString SavingsAccountController::legalCeilingText() const
{
    const qint64 legal = SavingsCalc::ceilingCents(m_account.type);
    return legal > 0 ? money(legal) : QString();
}

bool SavingsAccountController::saveRate(int id, const QString& dateIso, const QString& percent)
{
    const QDate since = QDate::fromString(dateIso.trimmed(), Qt::ISODate);
    if (!since.isValid()) {
        setError(tr("The date is not valid: use yyyy-MM-dd."));
        return false;
    }
    double value = 0.0;
    if (percent.trimmed().isEmpty() || !InvestmentsController::parseNumber(percent, value) || value < 0.0
        || value > Data::kMaxSavingsPercent) {
        setError(tr("The rate must be a number from 0 to %1.").arg(QLocale().toString(Data::kMaxSavingsPercent, 'f', 0)));
        return false;
    }
    const bool taken = std::any_of(m_rates.cbegin(), m_rates.cend(), [&](const Data::SavingsRate& other) {
        return other.since == since && other.id != id;
    });
    if (taken) {
        setError(tr("There is already a rate from that day: change it instead."));
        return false;
    }
    Database& db = Database::instance();
    const Data::SavingsRate rate{id, m_accountId, since, value};
    const bool done = id < 0 ? db.addSavingsRate(rate) >= 0 : db.updateSavingsRate(rate);
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}

bool SavingsAccountController::removeRate(int id)
{
    Database& db = Database::instance();
    const bool done = db.removeSavingsRate(id);
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}

bool SavingsAccountController::saveCeiling(const QString& mode, const QString& amount)
{
    std::optional<qint64> cents;
    if (mode == kNoCeiling) {
        cents = 0;
    } else if (mode == kOwnCeiling) {
        double value = 0.0;
        if (!InvestmentsController::parseNumber(amount, value) || !Money::isValid(value) || Money::toCents(value) <= 0) {
            setError(tr("The ceiling must be a number above 0."));
            return false;
        }
        cents = Money::toCents(value);
    }
    Database& db = Database::instance();
    const bool done = db.setAccountCeiling(m_accountId, cents);
    setError(done ? QString() : db.lastError());
    reload();
    return done;
}
