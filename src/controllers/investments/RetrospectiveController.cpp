#include "RetrospectiveController.h"

#include "calc/InvestmentCalc.h"
#include "controllers/common/PeriodText.h"
#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDateTime>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace {

// The indices, each as an accumulating ETF in euros (its dividends stay in its
// price). Names and codes read on Yahoo Finance on 2026-12-22. First prices:
// 2009, 2010 and 2018.
struct Index {
    const char* name;
    const char* symbol;
};
constexpr std::array<Index, 3> kIndices = {{
    {"MSCI World", "EUNL.DE"}, // iShares Core MSCI World UCITS ETF USD (Acc)
    {"S&P 500", "SXR8.DE"},    // iShares Core S&P 500 UCITS ETF USD (Acc)
    {"CAC 40", "CACC.PA"},     // Amundi CAC 40 UCITS ETF Acc
}};

constexpr double kPercent = 100.0;
constexpr int kDaysPerMonth = 30;
constexpr int kDaysPerYear = 366;
constexpr int kOldPriceDays = 7;
constexpr int kMinAxisDays = 7;
constexpr double kReturnMargin = 0.08; // of the height of the chart
constexpr double kFlatReturn = 1.0;    // percent, for a chart with one value
constexpr double kValueAxisHeadroom = 1.12;
constexpr double kScaleParts = 5.0;
constexpr double kInnerPoints = 1.0;  // the middle part of the scale: -1 to 1
constexpr double kOuterPoints = 5.0;  // the next parts: to 5 points
constexpr double kScalePoints = 15.0; // the ends of the scale

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

int toneOf(double value)
{
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString signedNumber(double value)
{
    return (value >= 0 ? QStringLiteral("+") : QString()) + QLocale().toString(value, 'f', 1);
}

QString percentText(double pct)
{
    return std::isfinite(pct) ? QStringLiteral("%1 %").arg(signedNumber(pct)) : QStringLiteral("—");
}

// The part of the time in which the gain of the user is above the one of a
// reference (its value, its money put in), in percent.
int aheadPercentOf(const QVector<Retrospective::Point>& points, qint64 Retrospective::Point::* value,
                   qint64 Retrospective::Point::* putIn)
{
    qint64 ahead = 0;
    for (qsizetype i = 1; i < points.size(); ++i) {
        const Retrospective::Point& point = points.at(i);
        if (point.yourCents - point.investedCents > point.*value - point.*putIn) {
            ahead += points.at(i - 1).date.daysTo(points.at(i).date);
        }
    }
    const qint64 all = std::max<qint64>(1, points.first().date.daysTo(points.last().date));
    return static_cast<int>(std::lround(kPercent * static_cast<double>(ahead) / static_cast<double>(all)));
}

} // namespace

RetrospectiveController::RetrospectiveController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this,
            &RetrospectiveController::onDayPrices);
}

QString RetrospectiveController::accountCurrency() const
{
    const bool known = m_accountIndex >= 0 && m_accountIndex < m_accountCurrencies.size();
    return known && Fmt::currencyFromCode(m_accountCurrencies.at(m_accountIndex)) == Fmt::Currency::USD
        ? QStringLiteral("USD") : QStringLiteral("EUR");
}

QString RetrospectiveController::currencySymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(accountCurrency()));
}

QString RetrospectiveController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(accountCurrency()), plus);
}

QVariantList RetrospectiveController::indexOptions() const
{
    QVariantList options;
    for (std::size_t i = 0; i < kIndices.size(); ++i) {
        options.append(QVariantMap{{"value", static_cast<int>(i)}, {"label", QString::fromLatin1(kIndices.at(i).name)}});
    }
    return options;
}

QString RetrospectiveController::indexName() const
{
    return QString::fromLatin1(kIndices.at(static_cast<std::size_t>(m_indexIndex)).name);
}

void RetrospectiveController::setAccountIndex(int index)
{
    if (index == m_accountIndex || index < 0 || index >= m_accountIds.size()) {
        return;
    }
    m_accountIndex = index;
    loadAssets();
    refresh();
}

void RetrospectiveController::setIndexIndex(int index)
{
    if (index == m_indexIndex || index < 0 || index >= static_cast<int>(kIndices.size())) {
        return;
    }
    m_indexIndex = index;
    refresh();
}

QVariantList RetrospectiveController::periodOptions() const
{
    return PeriodText::choices(LookBackPeriod::choices(m_firstDate, QDate::currentDate()));
}

void RetrospectiveController::setPeriod(int period)
{
    if (period < LookBackPeriod::kLastYear || period > LookBackPeriod::kLongest) {
        return;
    }
    if (period == m_period) {
        m_periodChosen = true;
        return;
    }
    if (period == kOwnPeriod) {
        // The dates on the page do not move until the user writes other ones.
        m_own = {startDate().isValid() ? startDate() : m_firstDate, endDate()};
    }
    m_period = period;
    m_periodChosen = true;
    compareAgain();
}

// The first day is not valid for the whole history.
LookBackPeriod::Range RetrospectiveController::range() const
{
    return LookBackPeriod::rangeOf(m_period, m_own, QDate::currentDate());
}

QString RetrospectiveController::startText() const
{
    const QDate start = startDate();
    return (start.isValid() ? start : m_firstDate).toString(Qt::ISODate);
}

void RetrospectiveController::setStartText(const QString& text)
{
    setOwnRange({QDate::fromString(text.trimmed(), Qt::ISODate), endDate()});
}

void RetrospectiveController::setEndText(const QString& text)
{
    setOwnRange({startDate().isValid() ? startDate() : m_firstDate, QDate::fromString(text.trimmed(), Qt::ISODate)});
}

// A date that is not complete yet changes nothing. Dates in the wrong order are
// kept: the user may write the other one next (compare() gives a message).
void RetrospectiveController::setOwnRange(const LookBackPeriod::Range& own)
{
    if (!own.from.isValid() || !own.to.isValid() || (m_period == kOwnPeriod && own == range())) {
        return;
    }
    m_period = kOwnPeriod;
    m_periodChosen = true;
    m_own = own;
    compareAgain();
}

QString RetrospectiveController::periodText() const
{
    if (!hasBuys()) {
        return {};
    }
    const QDate start = startDate();
    if (!start.isValid() || start <= m_firstDate) {
        return ended() ? tr("From the first buy, on %1, to %2").arg(Fmt::dateOrDash(m_firstDate), Fmt::dateOrDash(endDate()))
                       : tr("Since the first buy, on %1").arg(Fmt::dateOrDash(m_firstDate));
    }
    const QString when = ended() ? tr("From %1 to %2").arg(Fmt::dateOrDash(start), Fmt::dateOrDash(endDate()))
                                 : tr("Since %1").arg(Fmt::dateOrDash(start));
    if (!m_result) {
        return when;
    }
    return m_result->openingCents > 0
        ? tr("%1. What you already held on the first day (%2) counts as money invested on that day, for you, for the "
             "index and for the regular investor.").arg(when, money(m_result->openingCents))
        : tr("%1. You held nothing on the first day: the comparison starts at the buy of %2.")
              .arg(when, Fmt::dateOrDash(m_result->from));
}

// Another period needs no new price: the request goes back to the first buy.
void RetrospectiveController::compareAgain()
{
    if (!running() && !m_indexPrices.prices.isEmpty()) {
        m_errorText.clear();
        compare();
    }
    emit changed();
}

void RetrospectiveController::reload()
{
    const int selectedId = m_accountIndex >= 0 && m_accountIndex < m_accountIds.size()
        ? m_accountIds.at(m_accountIndex) : -1;
    m_accountIds.clear();
    m_accountCurrencies.clear();
    m_accountNames.clear();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (Data::isInvestment(account)) {
            m_accountIds.append(account.id);
            m_accountCurrencies.append(account.currency);
            m_accountNames.append(account.name);
        }
    }
    const bool oneCurrency = std::all_of(m_accountCurrencies.cbegin(), m_accountCurrencies.cend(),
        [this](const QString& code) {
            return Fmt::currencyFromCode(code) == Fmt::currencyFromCode(m_accountCurrencies.first());
        });
    if (m_accountIds.size() >= 2 && oneCurrency) {
        const QString currency = m_accountCurrencies.first();
        m_accountIds.prepend(-1);
        m_accountCurrencies.prepend(currency);
        m_accountNames.prepend(tr("All accounts"));
    }
    m_accountIndex = static_cast<int>(m_accountIds.indexOf(selectedId));
    if (m_accountIndex < 0 && !m_accountIds.isEmpty()) {
        m_accountIndex = 0;
    }
    loadAssets();
    refresh();
}

void RetrospectiveController::loadAssets()
{
    m_assets.clear();
    m_firstDate = QDate();
    if (m_accountIndex < 0) {
        return;
    }
    const int selected = m_accountIds.at(m_accountIndex);
    for (const int id : std::as_const(m_accountIds)) {
        if (id >= 0 && (selected < 0 || id == selected)) {
            m_assets += Database::instance().loadInvestmentAssets(id);
        }
    }
    for (const InvestmentCalc::CashFlow& flow : InvestmentCalc::cashFlows(m_assets)) {
        if (flow.cents > 0 && flow.date <= QDate::currentDate()) {
            m_firstDate = flow.date; // the flows are in the order of their dates
            break;
        }
    }
    if (!m_periodChosen) {
        m_period = LookBackPeriod::usual(m_firstDate, QDate::currentDate(), Retrospective::kMinPeriodDays);
    }
}

void RetrospectiveController::refresh()
{
    // A late answer to an older request is ignored.
    m_priceRequest = 0;
    m_rateRequests.clear();
    m_rates.clear();
    m_indexPrices = {};
    m_errorText.clear();
    m_result.reset();
    if (hasBuys()) {
        const QString symbol = QString::fromLatin1(kIndices.at(static_cast<std::size_t>(m_indexIndex)).symbol);
        m_priceRequest = Market::provider().requestDayPrices(symbol, m_firstDate, QDate::currentDate());
    }
    emit changed();
}

void RetrospectiveController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (requestId == 0) {
        return;
    }
    if (requestId == m_priceRequest) {
        m_priceRequest = 0;
        if (!error.isEmpty()) {
            m_errorText = tr("The prices of the index are not available: %1").arg(error);
            emit changed();
            return;
        }
        m_indexPrices = prices;
        for (const QString& currency : CurrencyConversion::ratesNeeded(prices.currency, accountCurrency())) {
            m_rateRequests.insert(Market::provider().requestDayPrices(Market::provider().rateSymbol(currency), m_firstDate,
                                                                      QDate::currentDate()),
                                  currency);
        }
        if (m_rateRequests.isEmpty()) {
            compare();
        }
        emit changed();
        return;
    }
    if (m_rateRequests.contains(requestId)) {
        const QString currency = m_rateRequests.take(requestId);
        if (error.isEmpty()) {
            m_rates.insert(currency, prices);
        }
        if (m_rateRequests.isEmpty()) {
            compare();
        }
        emit changed();
    }
}

void RetrospectiveController::compare()
{
    const QString currency = accountCurrency();
    const QStringList needed = CurrencyConversion::ratesNeeded(m_indexPrices.currency, currency);
    QVector<Data::DatedPrice> converted;
    for (const Data::DatedPrice& day : std::as_const(m_indexPrices.prices)) {
        QHash<QString, double> perEuro;
        for (const QString& code : needed) {
            if (const auto rate = InvestmentCalc::priceOn(m_rates.value(code).prices, day.date)) {
                perEuro.insert(code, rate->price);
            }
        }
        const double price = CurrencyConversion::convert(day.price, m_indexPrices.currency, currency, perEuro);
        if (Market::hasValue(price) && price > 0) {
            converted.append({day.date, price});
        }
    }
    m_result.reset();
    const auto [start, end] = range();
    if (start.isValid() && start > end) {
        m_errorText = tr("The first date must be before the last date.");
        return;
    }
    // The value of the evening before: the buys of the first day are in the period.
    const QDate from = start.isValid() ? start.addDays(-1) : QDate();
    m_result = Retrospective::compare(m_assets, converted, end, from);
    if (m_result) {
        return;
    }
    if (converted.isEmpty()) {
        m_errorText = tr("The prices of the index are not available in the currency of the account.");
    } else if (end < m_firstDate) {
        m_errorText = tr("Your first buy is on %1, after this period. Choose a later last date.").arg(Fmt::dateOrDash(m_firstDate));
    } else if (from.isValid() && converted.first().date <= std::max(from, m_firstDate)) {
        m_errorText = ended()
            ? tr("No money invested from %1 to %2. Choose a longer period.").arg(Fmt::dateOrDash(start), Fmt::dateOrDash(end))
            : tr("No money invested since %1. Choose a longer period.").arg(Fmt::dateOrDash(start));
    } else {
        m_errorText = tr("This index has no price on your first buy (%1). Its first price is of %2. Choose another index.")
                          .arg(Fmt::dateOrDash(m_firstDate), Fmt::dateOrDash(converted.first().date));
    }
}

bool RetrospectiveController::tooEarly() const
{
    return m_result && m_result->verdict == Retrospective::Verdict::TooEarly;
}

// The headline of a period that ended before today.
QString RetrospectiveController::pastHeadline() const
{
    const bool ahead = m_result->gapPoints > 0;
    const bool fragile = m_result->isFragile();
    switch (m_result->verdict) {
    case Retrospective::Verdict::TooEarly: return tr("This period is too short to judge you");
    case Retrospective::Verdict::SameAsIndex: return tr("You did as well as the regular investor");
    case Retrospective::Verdict::MuchWorse:
        if (!fragile) {
            return tr("You did clearly worse than the regular investor");
        }
        break;
    case Retrospective::Verdict::Worse:
        if (!fragile) {
            return tr("You did a little worse than the regular investor");
        }
        break;
    case Retrospective::Verdict::Better:
        if (!fragile) {
            return tr("You did a little better than the regular investor");
        }
        break;
    case Retrospective::Verdict::MuchBetter:
        if (!fragile) {
            return tr("You did clearly better than the regular investor");
        }
        break;
    }
    if (m_result->decisiveLine >= 0) {
        return ahead ? tr("You finished ahead of the regular investor, thanks to one line only")
                     : tr("You finished behind the regular investor, because of one line only");
    }
    return ahead ? tr("You finished ahead of the regular investor, but your lead was recent")
                 : tr("You finished behind the regular investor, but only recently");
}

QString RetrospectiveController::headline() const
{
    if (!m_result) {
        return {};
    }
    if (ended()) {
        return pastHeadline();
    }
    // Ahead or behind, but not a habit: no "clearly", whatever the gap.
    const bool judged = m_result->verdict != Retrospective::Verdict::TooEarly
        && m_result->verdict != Retrospective::Verdict::SameAsIndex;
    if (judged && m_result->isFragile()) {
        const bool ahead = m_result->gapPoints > 0;
        if (m_result->decisiveLine >= 0) {
            return ahead ? tr("You are ahead of the regular investor, thanks to one line only")
                         : tr("You are behind the regular investor, because of one line only");
        }
        return ahead ? tr("You are ahead of the regular investor, but your lead is not steady")
                     : tr("You are behind the regular investor, but it is not settled");
    }
    switch (m_result->verdict) {
    case Retrospective::Verdict::TooEarly: return tr("Too early to judge you");
    case Retrospective::Verdict::MuchWorse: return tr("You do clearly worse than the regular investor");
    case Retrospective::Verdict::Worse: return tr("You do a little worse than the regular investor");
    case Retrospective::Verdict::SameAsIndex: return tr("You do as well as the regular investor");
    case Retrospective::Verdict::Better: return tr("You do a little better than the regular investor");
    case Retrospective::Verdict::MuchBetter: return tr("You do clearly better than the regular investor");
    }
    return {};
}

QString RetrospectiveController::summary() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Result& result = *m_result;
    if (tooEarly() && m_period != kWholePeriod) {
        return tr("This period is only %1 long. Over so short a time, a gap is mostly luck. For a verdict, choose a "
                  "period of 6 months or more.").arg(durationText(static_cast<int>(result.from.daysTo(result.points.last().date))));
    }
    if (tooEarly()) {
        return tr("Your money has been invested for %1 on average. Over so short a time, a gap with the market is "
                  "mostly luck. The verdict comes from 12 months on average. Until then, here is what the app can "
                  "already measure.").arg(ageText());
    }
    const QString added = money(result.investedCents - result.openingCents);
    QString text;
    if (result.openingCents > 0) {
        text = result.pocketCents > 0
            ? tr("The %1 that you held at the start and the %2 that you added gave %3, with the money that you took out.")
            : ended() ? tr("The %1 that you held at the start and the %2 that you added were worth %3 on the last day.")
                      : tr("The %1 that you held at the start and the %2 that you added are worth %3.");
        text = text.arg(money(result.openingCents), added, money(result.you.wealthCents));
    } else {
        text = result.pocketCents > 0
            ? tr("The %1 that you invested gave %2, with the money that you took out.").arg(money(result.investedCents), money(result.you.wealthCents))
            : (ended() ? tr("The %1 that you invested were worth %2 on the last day.")
                       : tr("The %1 that you invested are worth %2."))
                  .arg(money(result.investedCents), money(result.you.wealthCents));
    }
    text += QLatin1Char(' ')
        + (ended() ? tr("With the same money in equal parts each month in an ETF %1, a regular investor would have had %2.")
                   : tr("With the same money in equal parts each month in an ETF %1, a regular investor would have %2."))
              .arg(indexName(), money(result.regular.wealthCents));
    // The line that explains the most of the gap, in the direction of the gap.
    const qint64 gap = result.you.gainCents - result.regular.gainCents;
    if (result.lines.size() >= 2 && gap != 0) {
        const Retrospective::Line& line = gap > 0 ? result.lines.first() : result.lines.last();
        text += QLatin1Char(' ') + tr("The line that weighs the most: %1.").arg(line.name);
    }
    return text;
}

QString RetrospectiveController::gapText() const
{
    if (!m_result) {
        return {};
    }
    const QString gap = signedNumber(m_result->gapPoints);
    return m_result->from.daysTo(m_result->points.last().date) > kDaysPerYear
        ? tr("%1 %2 a year for 100 %2 invested").arg(gap, currencySymbol())
        : tr("%1 %2 for 100 %2 invested").arg(gap, currencySymbol());
}

double RetrospectiveController::gapPosition() const
{
    if (!m_result) {
        return 0.5;
    }
    // Five equal parts, with their limits at -5, -1, 1 and 5 points, as
    // Retrospective::verdictOf().
    const double gap = m_result->gapPoints;
    const double size = std::min(std::abs(gap), kScalePoints);
    double parts = size / kInnerPoints / 2.0;
    if (size > kOuterPoints) {
        parts = 1.5 + ((size - kOuterPoints) / (kScalePoints - kOuterPoints));
    } else if (size > kInnerPoints) {
        parts = 0.5 + ((size - kInnerPoints) / (kOuterPoints - kInnerPoints));
    }
    return 0.5 + (gap < 0 ? -parts : parts) / kScaleParts;
}

QString RetrospectiveController::ageText() const
{
    if (!m_result) {
        return {};
    }
    return durationText(m_result->ageDays);
}

QString RetrospectiveController::durationText(int days)
{
    return days < 2 * kDaysPerMonth ? tr("%n day(s)", nullptr, days) : tr("%n month(s)", nullptr, days / kDaysPerMonth);
}

double RetrospectiveController::ageProgress() const
{
    return m_result ? std::min(1.0, static_cast<double>(m_result->ageDays) / Retrospective::kMinAgeDays) : 0.0;
}

bool RetrospectiveController::fragile() const
{
    return m_result && m_result->ageDays < Retrospective::kSolidAgeDays;
}

QString RetrospectiveController::cautionText() const
{
    if (!m_result || tooEarly() || m_result->verdict == Retrospective::Verdict::SameAsIndex) {
        return {};
    }
    const bool ahead = m_result->gapPoints > 0;
    QStringList reasons;
    if (m_result->decisiveLine >= 0) {
        const QString name = m_result->lines.at(m_result->decisiveLine).name;
        reasons.append((ahead ? tr("With the index in place of %1, you would not be ahead.")
                              : tr("With the index in place of %1, you would not be behind.")).arg(name));
    }
    if (m_result->leadDays < Retrospective::kSteadyLeadDays) {
        const QString since = Fmt::dateOrDash(m_result->points.last().date.addDays(-m_result->leadDays));
        if (m_result->leadIsBack) {
            reasons.append((ahead ? tr("You went ahead of the regular investor again on %1. You were ahead for %2 % of the period.")
                                  : tr("You went behind the regular investor again on %1. You were behind for %2 % of the period."))
                               .arg(since).arg(m_result->leadPercent));
        } else {
            reasons.append((ended() ? (ahead ? tr("You went ahead of the regular investor only on %1.")
                                             : tr("You went behind the regular investor only on %1."))
                                    : (ahead ? tr("You are ahead of the regular investor only since %1.")
                                             : tr("You are behind the regular investor only since %1."))).arg(since));
        }
    }
    return reasons.join(QLatin1Char(' '));
}

QString RetrospectiveController::gapNote() const
{
    if (!m_result || tooEarly()) {
        return {};
    }
    const Retrospective::Result& result = *m_result;
    return result.openingCents > 0
        ? tr("You and the regular investor start with the same %1. They then invest %2 a month: your new money of the "
             "period (%3) ÷ %n month(s).", nullptr, result.regularParts)
              .arg(money(result.openingCents), money(result.regularPartCents), money(result.investedCents - result.openingCents))
        : tr("The regular investor invests %1 a month: your new money (%2) ÷ %n month(s).", nullptr, result.regularParts)
              .arg(money(result.regularPartCents), money(result.investedCents));
}

bool RetrospectiveController::hasAnnualReturns() const
{
    // Two points at least: a line of one point is not drawn.
    return m_result && std::count_if(m_result->points.cbegin(), m_result->points.cend(), [](const Retrospective::Point& point) {
        return std::isfinite(point.you.annualPercent) && std::isfinite(point.regular.annualPercent);
    }) >= 2;
}

void RetrospectiveController::setAnnualReturns(bool annual)
{
    if (annual != m_annualReturns) {
        m_annualReturns = annual;
        emit changed();
    }
}

QString RetrospectiveController::returnText() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Point& last = m_result->points.last();
    const QString lastDay = ended() ? tr("On %1").arg(Fmt::dateOrDash(last.date)) : tr("Today");
    if (annualReturns()) {
        return tr("The return a year on each date, since the start. %1: %2 for you, %3 for the regular investor, %4 for "
                  "the market. The first year is not shown: over a few months, a return a year says nothing.")
            .arg(lastDay, percentText(last.you.annualPercent), percentText(last.regular.annualPercent),
                 percentText(last.market.annualPercent));
    }
    return tr("For 100 %1 put in, the gain on each date. %2: %3 for you, %4 for the regular investor. The market gave "
              "%5 to somebody who put in everything on the first day.")
        .arg(currencySymbol(), lastDay, signedNumber(last.you.gainPercent), signedNumber(last.regular.gainPercent),
             signedNumber(last.market.gainPercent));
}

QVariantList RetrospectiveController::returnPoints() const
{
    QVariantList list;
    if (!m_result) {
        return list;
    }
    const bool annual = annualReturns();
    const auto value = [annual](const Retrospective::Return& one) { return annual ? one.annualPercent : one.gainPercent; };
    for (const Retrospective::Point& point : m_result->points) {
        const double you = value(point.you);
        const double market = value(point.market);
        const double regular = value(point.regular);
        if (std::isfinite(you) && std::isfinite(market) && std::isfinite(regular)) {
            list.append(QVariantMap{{"time", msOf(point.date)}, {"you", you}, {"market", market}, {"regular", regular}});
        }
    }
    return list;
}

QPair<double, double> RetrospectiveController::returnLimits() const
{
    double low = 0;
    double high = 0;
    for (const QVariant& point : returnPoints()) {
        const QVariantMap map = point.toMap();
        for (const char* role : {"you", "market", "regular"}) {
            const double value = map.value(QLatin1String(role)).toDouble();
            low = std::min(low, value);
            high = std::max(high, value);
        }
    }
    const double margin = std::max(kFlatReturn, (high - low) * kReturnMargin);
    return {low < 0 ? low - margin : 0.0, high + margin};
}

double RetrospectiveController::returnMinTimeMs() const
{
    // At least kMinAxisDays before the end, as in maxTimeMs().
    const QVariantList list = returnPoints();
    const double latest = msOf(QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(maxTimeMs())).date().addDays(-kMinAxisDays));
    return list.isEmpty() ? minTimeMs() : std::min(latest, list.first().toMap().value(QStringLiteral("time")).toDouble());
}

QString RetrospectiveController::oldPricesText() const
{
    QStringList names;
    const QDate end = endDate();
    for (const Data::InvestmentAsset& asset : m_assets) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, end);
        if (position.units > 0 && position.priceDate.isValid() && position.priceDate.daysTo(end) > kOldPriceDays) {
            names.append(asset.name);
        }
    }
    return names.isEmpty() ? QString()
                           : tr("Prices older than a week make the comparison wrong: %1. Update them, or link these "
                                "lines to an online price.").arg(names.join(QStringLiteral(", ")));
}

QVariantMap RetrospectiveController::referenceDetail(const Retrospective::Outcome& outcome,
                                                     const Retrospective::Return& last, int ageDays, int aheadPercent,
                                                     const QVector<Retrospective::Step>& steps) const
{
    const Retrospective::Result& result = *m_result;
    const Retrospective::Return& yours = result.points.last().you;
    const qint64 gap = outcome.wealthCents - result.you.wealthCents;
    QString gapText = tr("as much as you");
    if (gap != 0) {
        gapText = (gap < 0 ? tr("%1 less than you") : tr("%1 more than you")).arg(money(std::abs(gap)));
    }
    const auto kpi = [](const QString& label, const QString& value, const QString& sub, const QString& info = {},
                        const QString& method = {}) {
        return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", 0}, {"info", info}, {"method", method}};
    };
    // Your figure, and the gap of the other with it.
    const auto against = [](double theirs, double your) {
        const QString text = tr("you: %1").arg(percentText(your));
        return std::isfinite(theirs) && std::isfinite(your)
            ? text + QStringLiteral(" · ") + tr("gap: %1 pts").arg(signedNumber(theirs - your)) : text;
    };
    const QVariantList kpis{
        kpi(tr("Difference at the end"), gapText,
            tr("%1, and %2 for you").arg(money(outcome.wealthCents), money(result.you.wealthCents))),
        kpi(tr("Gain"), money(outcome.gainCents, true), tr("you: %1").arg(money(result.you.gainCents, true))),
        kpi(tr("Time when you were ahead"), tr("%1 %").arg(aheadPercent), tr("of the period, by the gain"),
            tr("The part of the period in which you had gained more than the other."),
            tr("days with your gain above the other ÷ days of the period.")),
        kpi(tr("Return a year"), percentText(outcome.annualPercent), against(outcome.annualPercent, result.you.annualPercent),
            tr("The rate that gives the result, with the date of each payment. Two ways with the same rate do not have the "
               "same gain when their money works for a different time.")),
        kpi(tr("Gain for 100 %1 put in").arg(currencySymbol()), percentText(last.gainPercent),
            against(last.gainPercent, yours.gainPercent)),
        kpi(tr("Average age of the money"), durationText(ageDays), tr("you: %1").arg(ageText()),
            tr("How long the money has been invested, on average. Older money has had more time to grow.")),
    };
    QVariantList stepRows;
    for (const Retrospective::Step& step : steps) {
        stepRows.append(QVariantMap{{"dateText", Fmt::dateOrDash(step.date)},
                                    {"amountText", money(step.cents, true)},
                                    {"priceText", money(Money::toCents(step.price))},
                                    {"todayText", money(step.todayCents, true)}});
    }
    return {{"gapText", gapText}, {"kpis", kpis}, {"stepRows", stepRows}};
}

QVariantList RetrospectiveController::ways() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Result& result = *m_result;
    const auto way = [this](const QString& name, const Retrospective::Outcome& outcome, const QString& detail,
                            const QString& info, const QString& method, const QVariantMap& more = {}) {
        QVariantMap entry{
            {"name", name},
            {"value", money(outcome.wealthCents)},
            {"gain", money(outcome.gainCents, true)},
            {"tone", toneOf(static_cast<double>(outcome.gainCents))},
            {"annual", std::isfinite(outcome.annualPercent) ? tr("%1 a year").arg(percentText(outcome.annualPercent))
                                                            : tr("no return a year before 3 months")},
            {"detail", detail},
            {"info", info},
            {"method", method},
        };
        entry.insert(more);
        return entry;
    };
    const Retrospective::Point& last = result.points.last();
    return {
        way(tr("You"), result.you, tr("your lines, at your dates"),
            tr("What your money became: the value at the end of the period, and the money of your sells that you did not invest again."),
            tr("value at the end + money of the sells not invested again. Gain: this amount − new money. A buy uses the money "
               "of your earlier sells first, only the rest is new money. A year: the rate that gives this result from "
               "the date of each buy and sell.")),
        way(tr("Index at your dates"), result.index, tr("each buy replaced by %1").arg(indexName()),
            tr("What you would have with the same money, on the same days, in one ETF of the index."),
            tr("each buy, with its fees, buys the ETF at its price of the day, and each sell sells the ETF for the same "
               "amount. So both have the same money at work on each day."),
            referenceDetail(result.index, last.index, result.ageDays,
                            aheadPercentOf(result.points, &Retrospective::Point::indexCents,
                                           &Retrospective::Point::investedCents), result.indexSteps)),
        way(tr("Regular investor"), result.regular,
            result.openingCents > 0
                ? tr("%1 at the start, then %2 of %3 each month").arg(money(result.openingCents), money(result.regularPartCents), indexName())
                : tr("%1 of %2 each month, same money as you").arg(money(result.regularPartCents), indexName()),
            tr("An investor who does not try to be clever: the same start as you, then the same amount each month in one "
               "ETF of the market. It is computed, not a statistic on real people."),
            tr("your new money of the period ÷ %n month(s), in the ETF on the same day of each month. Money moved from a line to "
               "another counts once. The money that you took out for good goes out of it too.", nullptr, result.regularParts),
            referenceDetail(result.regular, last.regular, result.regularAgeDays,
                            aheadPercentOf(result.points, &Retrospective::Point::regularCents,
                                           &Retrospective::Point::regularInvestedCents), result.regularSteps)),
    };
}

QVariantMap RetrospectiveController::market() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Return& last = m_result->points.last().market;
    return {{"name", tr("Average of the market")},
            {"value", percentText(last.gainPercent)},
            {"annual", std::isfinite(last.annualPercent) ? tr("%1 a year").arg(percentText(last.annualPercent)) : QString()},
            {"detail", tr("%1 alone, over the period").arg(indexName())},
            {"info", tr("What the market did, with no payment and no choice of a date.")},
            {"method", tr("price of the index at the end ÷ its price at the start − 1.")}};
}

QVariantList RetrospectiveController::effects() const
{
    if (!m_result) {
        return {};
    }
    const auto effect = [this](const QString& label, qint64 cents, const QString& sub, const QString& info,
                               const QString& method) {
        return QVariantMap{{"label", label},   {"value", money(cents, true)}, {"tone", toneOf(static_cast<double>(cents))},
                           {"sub", sub},       {"info", info},                {"method", method}};
    };
    return {
        effect(tr("The choice of the lines"), m_result->lineEffectCents(), tr("against the index at the same dates"),
               tr("What you gained or lost because you chose these lines and not the index."),
               tr("your gain − gain of the index at your dates.")),
        effect(tr("The choice of the dates"), m_result->dateEffectCents(), tr("against an equal amount each month"),
               tr("What your dates gave. An early buy in a market that goes up counts for a lot."),
               tr("gain of the index at your dates − gain of the regular investor.")),
    };
}

QVariantList RetrospectiveController::lineRows() const
{
    QVariantList rows;
    if (m_result) {
        for (const Retrospective::Line& line : m_result->lines) {
            rows.append(QVariantMap{{"name", line.name},
                                    {"assetId", line.assetId},
                                    {"gap", Money::fromCents(line.gapCents())},
                                    {"gapText", money(line.gapCents(), true)},
                                    {"tone", toneOf(static_cast<double>(line.gapCents()))}});
        }
    }
    return rows;
}

QVariantList RetrospectiveController::yearRows() const
{
    QVariantList rows;
    if (!m_result) {
        return rows;
    }
    for (const Retrospective::Year& year : m_result->years) {
        QString period = QString::number(year.from.year());
        if (year.to < QDate(year.to.year(), 12, 31)) {
            period = ended() ? tr("%1 (to %2)").arg(period, Fmt::dateOrDash(year.to)) : tr("%1 (to today)").arg(period);
        } else if (year.from == m_result->from) {
            period = tr("%1 (from %2)").arg(period, Fmt::dateOrDash(m_result->openingCents > 0 ? startDate() : year.from));
        }
        rows.append(QVariantMap{{"periodText", period},
                                {"year", QString::number(year.from.year())},
                                {"yourPercent", std::isfinite(year.yourPercent) ? year.yourPercent : 0.0},
                                {"indexPercent", std::isfinite(year.indexPercent) ? year.indexPercent : 0.0},
                                {"regularPercent", year.regularPercent},
                                {"yourText", percentText(year.yourPercent)},
                                {"regularText", percentText(year.regularPercent)},
                                {"marketText", percentText(year.marketPercent)},
                                {"gapText", tr("%1 pts").arg(signedNumber(year.gapPoints()))},
                                {"gapMoneyText", money(year.gapCents, true)},
                                {"tone", toneOf(static_cast<double>(year.gapCents))}});
    }
    return rows;
}

QString RetrospectiveController::yearsText() const
{
    if (!m_result || m_result->years.size() < 2) {
        return {};
    }
    const auto better = std::count_if(m_result->years.cbegin(), m_result->years.cend(),
                                      [](const Retrospective::Year& year) { return year.gapCents > 0; });
    return tr("Years in which you did better than the regular investor: %1 out of %2.").arg(better).arg(m_result->years.size());
}

QVariantList RetrospectiveController::buyRows() const
{
    QVariantList rows;
    if (m_result) {
        for (const Retrospective::Buy& buy : m_result->buys) {
            rows.append(QVariantMap{{"name", buy.name},
                                    {"assetId", buy.assetId},
                                    {"dateText", Fmt::dateOrDash(buy.date)},
                                    {"paidText", money(buy.paidCents)},
                                    {"resultText", percentText(buy.resultPercent)},
                                    {"indexText", percentText(buy.indexPercent)},
                                    {"gapText", tr("%1 pts").arg(signedNumber(buy.gapPoints()))},
                                    {"tone", toneOf(buy.gapPoints())},
                                    {"aroundText", buy.aroundPercent ? percentText(*buy.aroundPercent)
                                                                     : QStringLiteral("—")}});
        }
    }
    return rows;
}

double RetrospectiveController::valueMax() const
{
    qint64 highest = 0;
    if (m_result) {
        for (const Retrospective::Point& point : m_result->points) {
            highest = std::max({highest, point.investedCents, point.yourCents, point.indexCents, point.regularCents});
        }
    }
    return highest > 0 ? Money::fromCents(highest) * kValueAxisHeadroom : 1.0;
}

double RetrospectiveController::minTimeMs() const
{
    return m_result ? msOf(m_result->points.first().date) : 0.0;
}

double RetrospectiveController::maxTimeMs() const
{
    // At least kMinAxisDays, also with no result: the date axis of Qt Graphs
    // stops the app (a division by zero) when its range is a few milliseconds.
    const QDate first = m_result ? m_result->points.first().date : QDateTime::fromMSecsSinceEpoch(0).date();
    return msOf(m_result ? std::max(m_result->points.last().date, first.addDays(kMinAxisDays)) : first.addDays(kMinAxisDays));
}

QVariantList RetrospectiveController::points() const
{
    QVariantList list;
    if (m_result) {
        for (const Retrospective::Point& point : m_result->points) {
            list.append(QVariantMap{{"time", msOf(point.date)},
                                    {"invested", Money::fromCents(point.investedCents)},
                                    {"you", Money::fromCents(point.yourCents)},
                                    {"index", Money::fromCents(point.indexCents)},
                                    {"regular", Money::fromCents(point.regularCents)},
                                    {"regularInvested", Money::fromCents(point.regularInvestedCents)}});
        }
    }
    return list;
}
