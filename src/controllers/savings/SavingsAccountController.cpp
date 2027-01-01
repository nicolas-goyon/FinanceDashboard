#include "SavingsAccountController.h"

#include "calc/InvestmentCalc.h"
#include "calc/SavingsCalc.h"
#include "calc/SavingsForecast.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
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

// The category that marks a row as interest. Data, not a text of the UI.
const QString kInterestCategory = QStringLiteral("Interest");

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
    const int bounded = Periods::bounded(months, kMaxMonths);
    if (bounded == m_months) {
        return;
    }
    m_months = bounded;
    computeKpis();
    computeChart();
    emit changed();
}

void SavingsAccountController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        computeChart();
        emit changed();
    }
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
    const qint64 value = NetWorthCalc::valueCentsAt(m_history, today);
    const SavingsCalc::PaidIn paid = SavingsCalc::paidIn(m_history);
    const qint64 paidCents = paid.centsAt(today);
    const qint64 gain = SavingsCalc::gainCents(m_history, paid, QDate(), today);
    // The period. It can hold all the data: the figures are then those since
    // the first data, with the money that was already there.
    const QDate eve = Periods::eve(m_months, today);
    const bool whole = !eve.isValid() || (paid.firstDate.isValid() && eve < paid.firstDate);
    const QDate from = whole ? QDate() : eve.addDays(1);
    const qint64 added = whole ? paidCents : paid.addedCents(from, today);
    const qint64 periodGain = whole ? gain : SavingsCalc::gainCents(m_history, paid, from, today);
    const double periodPct = SavingsCalc::returnPercent(value, periodGain, added);
    const double annualPct = InvestmentCalc::annualizedReturnPercent(paid.flows(today), today, value);
    const auto sub = [&](const QString& total) {
        return whole ? PeriodText::since(paid.firstDate) : PeriodText::withTotal(PeriodText::during(m_months), total);
    };
    const qint64 opening = paidCents - paid.addedCents(QDate(), today);
    const QString paidSub = whole ? PeriodText::sinceWithOpening(paid.firstDate, opening != 0 ? money(opening) : QString())
                                  : sub(money(paidCents));
    // The same dates of the period before.
    const QDate todayBefore = Periods::before(m_months, today);
    const bool compared = !whole && paid.firstDate.isValid() && paid.firstDate < todayBefore;
    const QString before = compared ? PeriodText::before(m_months, today) : QString();
    const QDate fromBefore = compared ? Periods::eve(m_months, todayBefore).addDays(1) : QDate();
    const qint64 addedBefore = compared ? paid.addedCents(fromBefore, todayBefore) : 0;
    const qint64 gainBefore = compared ? SavingsCalc::gainCents(m_history, paid, fromBefore, todayBefore) : 0;
    const double pctBefore = compared
        ? SavingsCalc::returnPercent(NetWorthCalc::valueCentsAt(m_history, todayBefore), gainBefore, addedBefore) : 0.0;

    m_kpis.append(explained(kpi(tr("Valuation"), money(value),
                      m_lastValuationText.isEmpty() ? tr("from the operations")
                                                    : tr("last valuation: %1").arg(m_lastValuationText),
                      0),
                  tr("What the account holds today, with what it earned."),
                  tr("the last valuation, plus the operations after it. With no valuation: the balance before the first operation, plus every operation.")));
    m_kpis.append(explained(kpi(tr("Money Paid In"), money(added, !whole && added != 0),
                      PeriodText::withFigure(paidSub, before, money(addedBefore, addedBefore != 0)), 0),
                  tr("The money that you put in the account during the period chosen under these figures, and below it the money that is still there since the first data."),
                  tr("deposits − withdrawals, without the interest. The money already there when the data of the account begins counts only in the figure since the first data.")));
    m_kpis.append(explained(kpi(tr("Gains"), money(periodGain, periodGain != 0),
                      PeriodText::withFigure(sub(money(gain, gain != 0)), before, money(gainBefore, gainBefore != 0)),
                      toneOf(periodGain)),
                  tr("What the account earned (or lost) during the period: the interest, and the part of the valuations that no operation explains."),
                  tr("change of the valuation over the period − money paid in during the period.")));
    const QString annual = std::isfinite(annualPct)
        ? tr("%1 a year since %2").arg(SavingsText::percent(annualPct), Fmt::dateOrDash(paid.firstDate))
        : tr("a year: after %1 days of data").arg(InvestmentCalc::kMinAnnualizedDays);
    m_kpis.append(explained(kpi(tr("Return"), SavingsText::percent(periodPct),
                      PeriodText::withFigure(whole ? annual : tr("%1 · %2").arg(PeriodText::during(m_months), annual), before,
                                             SavingsText::percent(pctBefore)),
                      std::isfinite(periodPct) ? toneOf(periodGain) : 0),
                  tr("What the account earned during the period, in percent. Below it, the rate of a year since the first data, to compare with the rate that your bank announces. Interest that is not paid yet and not in a valuation does not count."),
                  tr("gains of the period ÷ (valuation at its start + money paid in during it, when it is above 0). A year: the yearly rate at which each deposit, from its date to today, grows to the valuation (money-weighted return).")));
    const qint64 fromValuations = periodGain
        - SavingsCalc::interestCents(m_history.rows, whole ? QDate() : from, today);
    if (fromValuations != 0) {
        const QString source = periodGain == fromValuations
            ? tr("The gains come from the valuations: the part that no operation explains.")
            : tr("Of the gains, %1 come from the operations of interest and %2 from the valuations: the part that no "
                 "operation explains.").arg(money(periodGain - fromValuations, true), money(fromValuations, true));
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
    m_comparedPoints.clear();
    m_comparedText.clear();
    m_valueMin = 0;
    m_valueMax = 1;
    const QDate today = QDate::currentDate();
    // From the evening before the period: its last point less its first one is
    // the change of the period.
    const QDate from = Periods::eve(m_months, today);
    const QVector<SavingsCalc::BalancePoint> points = SavingsCalc::balancePoints(m_history, from, today);

    // The axis starts with the data: no empty months before it.
    QDate start = points.isEmpty() ? (from.isValid() ? from : today) : points.first().date;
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
    const QDate comparedToday = Periods::before(m_months, today);
    if (comparedToday.isValid() && paid.firstDate.isValid() && paid.firstDate < comparedToday) {
        m_comparedText = PeriodText::before(m_months, today);
        const QVector<SavingsCalc::BalancePoint> earlier = m_compare
            ? SavingsCalc::balancePoints(m_history, Periods::eve(m_months, comparedToday), comparedToday)
            : QVector<SavingsCalc::BalancePoint>();
        for (const SavingsCalc::BalancePoint& point : earlier) {
            // The last point is the day that today is compared with: 28 February for 31 March.
            const QDate shownAt = point.date == comparedToday ? today : std::min(Periods::after(m_months, point.date), today);
            const double value = Money::fromCents(point.cents);
            m_comparedPoints.append(QVariantMap{{"t", msOf(shownAt)}, {"realT", msOf(point.date)}, {"value", value}});
            // The account can be younger than the start of the period: the axis goes back to it.
            m_minTimeMs = std::min(m_minTimeMs, msOf(shownAt));
            highest = std::max(highest, value);
            lowest = std::min(lowest, value);
        }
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
                                             const QString& amount, const QString& name)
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

    if (kind == kInterest) {
        if (row.name.isEmpty()) {
            row.name = tr("Interest");
        }
        // The app finds the interest by this word (SavingsCalc::isInterest()):
        // the category keeps it when the name does not have it.
        if (!SavingsCalc::isInterest(row)) {
            row.category = kInterestCategory;
            row.subcategory.clear();
        }
    } else {
        if (SavingsCalc::isInterest(row)) { // it was interest before
            row.category.clear();
            row.subcategory.clear();
        }
        if (SavingsCalc::isInterest(row)) {
            setError(tr("The name of this operation says \"interest\": change it, or choose Interest."));
            return false;
        }
        if (row.name.isEmpty()) {
            row.name = starting ? tr("Starting balance") : kind == kWithdrawal ? tr("Withdrawal") : tr("Deposit");
        }
    }

    Database& db = Database::instance();
    bool done = false;
    if (id < 0) {
        row.transferId = starting ? Data::kStartingBalance : 0;
        done = db.addTransaction(m_accountId, row) >= 0;
    } else {
        done = db.changeTransaction(row)
               && (starting == wasStarting || db.setStartingBalance(id, starting));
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
