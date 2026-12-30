#include "ForecastController.h"
#include "InvestmentsController.h"

#include "calc/InvestmentCalc.h"
#include "controllers/common/PeriodText.h"
#include "db/Database.h"
#include "market/MarketDataProvider.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace {

// The MSCI World in dollars, prices only: the longest history of the source for
// this index (each day since January 1985, read on 2026-12-23).
constexpr auto kIndexSymbol = "^990100-USD-STRD";

constexpr auto kWorse = "worse";
constexpr auto kSame = "same";
constexpr auto kBetter = "better";

constexpr int kDefaultYears = 5;
constexpr int kDaysPerMonth = 30;
constexpr int kPastMonths = 24; // in the chart
constexpr int kPastYears = 3;   // in the table
constexpr double kMonthlyStep = 25.0;
constexpr double kMonthlyMax = 1500.0;
constexpr double kMonthlyMaxStep = 500.0;
constexpr double kValueAxisHeadroom = 1.08;
constexpr double kRareMargin = 0.05; // points, for the rounding of the slider
constexpr double kPercent = 100.0;
constexpr double kLikelyShare = 0.7;   // of the past periods, for a goal "on track"
constexpr double kMaxShownRate = 30.0; // a higher return a year is no advice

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

// The text of an amount in the field of the form: "6000" or "6000.50".
QString amountField(qint64 cents)
{
    constexpr qint64 kUnit = 100;
    return cents > 0 ? QString::number(Money::fromCents(cents), 'f', cents % kUnit == 0 ? 0 : 2) : QString();
}

} // namespace

ForecastController::ForecastController(QObject* parent)
    : QObject(parent)
    , m_today(QDate::currentDate())
    , m_scenario(QLatin1String(kSame))
{
    // Not the usual period of the Look back page: "the same" uses the lead and
    // the age of the money since the first buy.
    m_lookBack.setPeriod(RetrospectiveController::kWholePeriod);
    connect(&m_lookBack, &RetrospectiveController::changed, this, [this]() {
        compute();
        emit changed();
    });
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this, &ForecastController::onDayPrices);
}

QString ForecastController::money(double cents, bool plus) const
{
    // Whole units: a forecast has no cents. No "-0".
    const double units = std::round(Money::fromCents(std::llround(cents)));
    const QString number = QLocale().toString(std::abs(units), 'f', 0);
    const QString sign = units < 0 ? QStringLiteral("-") : (plus && units > 0 ? QStringLiteral("+") : QString());
    // A space that does not break: the currency stays with the amount.
    return sign + number + QChar(QChar::Nbsp) + currencySymbol();
}

// ── The settings ─────────────────────────────────────────────────────────────

void ForecastController::setAccountIndex(int index)
{
    if (index == accountIndex() || index < 0 || index >= accountNames().size()) {
        return;
    }
    m_monthlyChosen = false;
    m_scenario = QLatin1String(kSame);
    m_lookBack.setAccountIndex(index); // changed() computes again
}

void ForecastController::setPeriod(int period)
{
    if (period != this->period() && period >= kThisYear) {
        m_period = period;
        emit changed();
    }
}

void ForecastController::setScenario(const QString& key)
{
    if (key != m_scenario && (key == QLatin1String(kWorse) || key == QLatin1String(kSame) || key == QLatin1String(kBetter))) {
        m_scenario = key;
        compute();
        emit changed();
    }
}

void ForecastController::setMonthly(double amount)
{
    if (!std::isfinite(amount) || amount < 0 || qFuzzyCompare(1.0 + amount, 1.0 + m_monthly)) {
        return;
    }
    m_monthly = amount;
    m_monthlyChosen = true;
    compute();
    emit changed();
}

void ForecastController::setAnnualPercent(double percent)
{
    if (!std::isfinite(percent) || percent <= Forecast::kMinRate || percent >= Forecast::kMaxRate
        || qFuzzyCompare(1.0 + percent, 1.0 + m_annualPercent)) {
        return;
    }
    m_annualPercent = percent;
    m_scenario.clear();
    emit changed();
}

void ForecastController::setYears(int years)
{
    if (years != m_years && years >= 1 && years <= kMaxYears) {
        m_years = years;
        compute();
        emit changed();
    }
}

void ForecastController::setInflation(bool on)
{
    if (on != m_inflation) {
        m_inflation = on;
        emit changed();
    }
}

void ForecastController::reset()
{
    m_monthlyChosen = false;
    m_scenario = QLatin1String(kSame);
    m_years = kDefaultYears;
    compute();
    emit changed();
}

// ── The data ─────────────────────────────────────────────────────────────────

void ForecastController::reload()
{
    // About 1 MB: the prices of the page are read once.
    if (m_prices.isEmpty() && m_priceRequest == 0) {
        requestPrices();
    }
    m_goals = Database::instance().loadInvestmentGoals();
    m_lookBack.reload(); // changed() computes again
}

void ForecastController::refresh()
{
    requestPrices();
    m_lookBack.refresh();
}

void ForecastController::requestPrices()
{
    m_errorText.clear();
    m_prices.clear();
    // Not requestHistory(): over such a long time, the source answers with one
    // price each quarter, and the calculation needs one each month.
    m_priceRequest = Market::provider().requestDayPrices(QString::fromLatin1(kIndexSymbol), QDate(1985, 1, 1),
                                                         QDate::currentDate());
}

void ForecastController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (requestId == 0 || requestId != m_priceRequest) {
        return;
    }
    m_priceRequest = 0;
    if (error.isEmpty()) {
        // The last price of each month.
        m_prices.clear();
        int lastMonth = 0;
        for (const Data::DatedPrice& day : prices.prices) {
            if (!Market::hasValue(day.price) || day.price <= 0) {
                continue;
            }
            const int month = (day.date.year() * Forecast::kMonthsPerYear) + day.date.month();
            if (month == lastMonth) {
                m_prices.last() = day.price;
                continue;
            }
            // After a month without a price, only what follows it is used: each
            // step of the calculation is one month.
            if (month != lastMonth + 1) {
                m_prices.clear();
            }
            m_prices.append(day.price);
            lastMonth = month;
        }
    } else {
        m_errorText = tr("The past prices of the MSCI World are not available: %1").arg(error);
    }
    compute();
    emit changed();
}

bool ForecastController::running() const
{
    return hasBuys() && (m_priceRequest != 0 || m_lookBack.running());
}

QString ForecastController::errorText() const
{
    if (running() || !hasBuys()) {
        return {};
    }
    return m_errorText.isEmpty() && m_replay.periods == 0
        ? tr("The history of the MSCI World is too short for a forecast.") : m_errorText;
}

void ForecastController::compute()
{
    m_today = QDate::currentDate();
    const InvestmentCalc::Totals now = InvestmentCalc::totalsAt(m_lookBack.assets(), m_today);
    m_startCents = static_cast<double>(now.valueCents);
    m_investedCents = static_cast<double>(now.investedCents);
    if (!m_monthlyChosen) {
        m_monthly = usualMonthly();
    }
    m_replay = {};
    if (!hasBuys() || running() || m_prices.isEmpty()) {
        return;
    }
    const double market = Forecast::longTermPercent(m_prices);
    const double monthlyCents = m_monthly * Money::kCentsPerUnit;
    if (std::isfinite(market)) {
        m_replay = Forecast::replay(m_startCents, monthlyCents, months(), m_prices);
    }
    if (m_replay.periods == 0) {
        return;
    }
    // With no comparison (no answer, or a history too short), no lead.
    const auto& result = m_lookBack.result();
    constexpr double kNone = Market::kNoValue;
    m_same = Forecast::sameAsNow(market, result ? result->you.annualPercent : kNone,
                                 result ? result->index.annualPercent : kNone, result ? result->ageDays : 0);
    // With nothing held and nothing paid, no rate: the one of the market.
    const auto rate = [&](double endCents) {
        const double found = Forecast::rateFor(m_startCents, monthlyCents, months(), endCents);
        return std::isfinite(found) ? found : market;
    };
    m_worsePercent = rate(m_replay.worse.last());
    m_betterPercent = rate(m_replay.better.last());
    if (m_scenario == QLatin1String(kWorse)) {
        m_annualPercent = m_worsePercent;
    } else if (m_scenario == QLatin1String(kBetter)) {
        m_annualPercent = m_betterPercent;
    } else if (m_scenario == QLatin1String(kSame)) {
        m_annualPercent = m_same.annualPercent();
    }
}

// The new money of the last 12 months, a month. Always over 12 months: one
// large first buy is not a payment of each month.
double ForecastController::usualMonthly() const
{
    const qint64 before = InvestmentCalc::totalsAt(m_lookBack.assets(), m_today.addYears(-1)).investedCents;
    const double year = Money::fromCents(std::llround(m_investedCents) - before);
    return std::max(0.0, std::round(year / Forecast::kMonthsPerYear / kMonthlyStep) * kMonthlyStep);
}

int ForecastController::monthsLeftThisYear() const
{
    return Forecast::kMonthsPerYear - m_today.month();
}

int ForecastController::months() const
{
    return monthsLeftThisYear() + (m_years * Forecast::kMonthsPerYear);
}

QDate ForecastController::dateOfMonth(int month) const
{
    if (month == 0) {
        return m_today;
    }
    const QDate date = m_today.addMonths(month);
    return {date.year(), date.month(), date.daysInMonth()};
}

double ForecastController::shown(double cents, int month) const
{
    return m_inflation
        ? cents / std::pow(1.0 + (kInflationPercent / kPercent), static_cast<double>(month) / Forecast::kMonthsPerYear)
        : cents;
}

double ForecastController::payments(int from, int to) const
{
    double sum = 0;
    for (int month = from + 1; month <= to; ++month) {
        sum += shown(m_monthly * Money::kCentsPerUnit, month);
    }
    return sum;
}

double ForecastController::valueAt(int month) const
{
    return shown(Forecast::valueAfter(m_startCents, m_monthly * Money::kCentsPerUnit, m_annualPercent, month), month);
}

// ── What was done ────────────────────────────────────────────────────────────

QVariantList ForecastController::periodOptions() const
{
    QVariantList options{QVariantMap{{"value", kThisYear}, {"label", tr("This year")}}};
    const QDate first = m_lookBack.firstDate();
    for (const int count : {3, 6, 12}) {
        if (first.isValid() && first <= m_today.addMonths(-count)) {
            options.append(QVariantMap{{"value", count}, {"label", tr("%n month(s)", nullptr, count)}});
        }
    }
    options.append(QVariantMap{{"value", kWholePeriod}, {"label", tr("Since the start")}});
    return options;
}

// A number of months is not offered when the history is shorter.
int ForecastController::period() const
{
    const QDate first = m_lookBack.firstDate();
    return m_period > 0 && first.isValid() && first > m_today.addMonths(-m_period) ? kWholePeriod : m_period;
}

// The evening before the period, or nothing for the whole history.
QDate ForecastController::periodStart() const
{
    const QDate first = m_lookBack.firstDate();
    QDate start;
    if (period() == kThisYear) {
        start = QDate(m_today.year() - 1, 12, 31);
    } else if (period() > 0) {
        start = m_today.addMonths(-period());
    }
    return start.isValid() && first.isValid() && start >= first ? start : QDate();
}

QString ForecastController::headline() const
{
    if (!hasBuys()) {
        return {};
    }
    const QDate start = periodStart();
    const InvestmentCalc::Totals before = start.isValid() ? InvestmentCalc::totalsAt(m_lookBack.assets(), start)
                                                          : InvestmentCalc::Totals{};
    const double put = m_investedCents - static_cast<double>(before.investedCents);
    const double gain = m_startCents - static_cast<double>(before.valueCents) - put;
    QString when = tr("Since the start");
    if (period() == kThisYear) {
        when = tr("This year");
    } else if (start.isValid()) {
        when = tr("In %n month(s)", nullptr, period());
    }
    QString text;
    if (put >= 0) {
        text = gain >= 0 ? tr("%1, you put in %2 and gained %3") : tr("%1, you put in %2 and lost %3");
    } else {
        text = gain >= 0 ? tr("%1, you took out %2 and gained %3") : tr("%1, you took out %2 and lost %3");
    }
    return text.arg(when, money(std::abs(put)), money(std::abs(gain)));
}

QString ForecastController::comparedText() const
{
    const QDate start = periodStart();
    const QDate last = Periods::before(period(), m_today);
    const QDate first = m_lookBack.firstDate();
    if (!start.isValid() || !last.isValid() || !first.isValid() || first >= last) {
        return {};
    }
    const InvestmentCalc::Totals from = InvestmentCalc::totalsAt(m_lookBack.assets(), Periods::before(period(), start));
    const InvestmentCalc::Totals to = InvestmentCalc::totalsAt(m_lookBack.assets(), last);
    const auto put = static_cast<double>(to.investedCents - from.investedCents);
    const auto gain = static_cast<double>(to.gainCents() - from.gainCents());
    QString text;
    if (put >= 0) {
        text = gain >= 0 ? tr("you had put in %1 and gained %2") : tr("you had put in %1 and lost %2");
    } else {
        text = gain >= 0 ? tr("you had taken out %1 and gained %2") : tr("you had taken out %1 and lost %2");
    }
    return PeriodText::figure(PeriodText::before(period(), m_today), text.arg(money(std::abs(put)), money(std::abs(gain))));
}

QVariantList ForecastController::recap() const
{
    if (!hasBuys()) {
        return {};
    }
    const QDate start = periodStart();
    const InvestmentCalc::Totals before = start.isValid() ? InvestmentCalc::totalsAt(m_lookBack.assets(), start)
                                                          : InvestmentCalc::Totals{};
    const double put = m_investedCents - static_cast<double>(before.investedCents);
    const double gain = m_startCents - static_cast<double>(before.valueCents) - put;
    const QDate from = start.isValid() ? start : m_lookBack.firstDate();
    const double count = std::max(1.0, std::round(static_cast<double>(from.daysTo(m_today)) * Forecast::kMonthsPerYear / 365.0));
    const auto entry = [](const QString& sign, const QString& label, const QString& value, const QString& sub, int tone = 0) {
        return QVariantMap{{"sign", sign}, {"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
    };
    return {
        entry(QString(), tr("At the start"), money(static_cast<double>(before.valueCents)),
              start.isValid() ? tr("value on %1").arg(Fmt::dateOrDash(start)) : tr("before the first buy")),
        entry(put >= 0 ? QStringLiteral("+") : QStringLiteral("−"), put >= 0 ? tr("Put in") : tr("Taken out"), money(std::abs(put)),
              tr("%1 a month on average").arg(money(std::abs(put) / count))),
        entry(gain >= 0 ? QStringLiteral("+") : QStringLiteral("−"), gain >= 0 ? tr("Gained") : tr("Lost"), money(std::abs(gain)),
              tr("the change of the prices"), toneOf(gain)),
        entry(QStringLiteral("="), tr("Today"), money(m_startCents), tr("with %1 put in since the start").arg(money(m_investedCents))),
    };
}

// ── The forecast ─────────────────────────────────────────────────────────────

QVariantList ForecastController::scenarios() const
{
    if (!hasForecast()) {
        return {};
    }
    const auto entry = [this](const char* key, const QString& name, double percent) {
        const double end = Forecast::valueAfter(m_startCents, m_monthly * Money::kCentsPerUnit, percent, months());
        return QVariantMap{{"key", QLatin1String(key)},
                           {"name", name},
                           {"value", money(shown(end, months()))},
                           {"rate", tr("%1 a year").arg(percentText(percent))}};
    };
    return {entry(kWorse, tr("Worse"), m_worsePercent), entry(kSame, tr("The same"), m_same.annualPercent()),
            entry(kBetter, tr("Better"), m_betterPercent)};
}

double ForecastController::monthlyMax() const
{
    return std::max(kMonthlyMax, std::ceil(2 * std::max(usualMonthly(), m_monthly / 2) / kMonthlyMaxStep) * kMonthlyMaxStep);
}

QString ForecastController::monthlyText() const
{
    return money(m_monthly * Money::kCentsPerUnit);
}

QString ForecastController::yearlyText() const
{
    return tr("= %1 a year").arg(money(m_monthly * Money::kCentsPerUnit * Forecast::kMonthsPerYear));
}

QString ForecastController::usualMonthlyText() const
{
    return tr("your last 12 months: %1").arg(money(usualMonthly() * Money::kCentsPerUnit));
}

QString ForecastController::annualText() const
{
    return percentText(m_annualPercent);
}

QString ForecastController::rareText() const
{
    if (!hasForecast()) {
        return {};
    }
    if (m_annualPercent > m_betterPercent + kRareMargin) {
        return tr("Rare: less than 1 past period out of 10 did better than %1 a year.").arg(percentText(m_betterPercent));
    }
    if (m_annualPercent < m_worsePercent - kRareMargin) {
        return tr("Rare: less than 1 past period out of 10 did worse than %1 a year.").arg(percentText(m_worsePercent));
    }
    return {};
}

QString ForecastController::yearsText() const
{
    return tr("%n year(s)", nullptr, m_years);
}

QVariantList ForecastController::results() const
{
    if (!hasForecast()) {
        return {};
    }
    const int end = months();
    const double value = valueAt(end);
    const double put = payments(0, end);
    const double gain = value - m_startCents - put;
    // The value, in the money of the end, under which the plan loses money.
    const double level = (m_startCents + put) / shown(1.0, end);
    const auto entry = [](const QString& label, const QString& text, const QString& sub, int tone, const QString& info,
                          const QString& method) {
        return QVariantMap{{"label", label}, {"value", text}, {"sub", sub}, {"tone", tone}, {"info", info}, {"method", method}};
    };
    return {
        entry(tr("At the end of %1").arg(endYear()), money(value),
              m_inflation ? tr("in the money of today") : tr("with %1 a year").arg(percentText(m_annualPercent)), 0,
              tr("The value of today and your payments, with the return that you chose."),
              tr("each month: value × (1 + return a year)^(1/12) + payment.")),
        entry(tr("You add"), money(put), tr("%1 a month").arg(monthlyText()), 0,
              tr("Your payments from today to the end."), tr("payment a month × months.")),
        entry(tr("The market adds"), money(gain, true), tr("until the end of %1").arg(endYear()), toneOf(gain),
              tr("What the return gives, on top of your money."), tr("value at the end − value of today − payments.")),
        entry(tr("Likely range"),
              tr("%1 to %2").arg(money(shown(m_replay.worse.last(), end)), money(shown(m_replay.better.last(), end))),
              tr("a loss in %1 % of the past periods").arg(qRound(m_replay.shareUnder(level) * kPercent)), 0,
              tr("8 past periods of the MSCI World out of 10 end in this range, with your payments."),
              tr("your plan starts on each month since 1985. The lowest 10 % and the highest 10 % of the results are left out.")),
    };
}

QVariantList ForecastController::yearRows() const
{
    QVariantList rows;
    if (!hasBuys()) {
        return rows;
    }
    const auto row = [this](const QString& year, double put, double gain, double value, const QString& range, bool next) {
        return QVariantMap{{"yearText", year},         {"putText", money(put)},     {"gainText", money(gain, true)},
                           {"tone", toneOf(gain)},     {"valueText", money(value)}, {"rangeText", range},
                           {"next", next}};
    };
    const int firstYear = std::max(m_lookBack.firstDate().year(), m_today.year() - kPastYears + 1);
    for (int year = firstYear; year <= m_today.year(); ++year) {
        const InvestmentCalc::Totals before = InvestmentCalc::totalsAt(m_lookBack.assets(), QDate(year - 1, 12, 31));
        const InvestmentCalc::Totals after = InvestmentCalc::totalsAt(m_lookBack.assets(), std::min(m_today, QDate(year, 12, 31)));
        const auto put = static_cast<double>(after.investedCents - before.investedCents);
        const auto value = static_cast<double>(after.valueCents);
        rows.append(row(year == m_today.year() ? tr("%1, up to today").arg(year) : QString::number(year), put,
                        value - static_cast<double>(before.valueCents) - put, value, tr("already done"), false));
    }
    if (!hasForecast()) {
        return rows;
    }
    const auto forecast = [&](const QString& year, int from, int to, bool next) {
        const double put = payments(from, to);
        const double value = valueAt(to);
        rows.append(row(year, put, value - valueAt(from) - put, value,
                        tr("%1 to %2").arg(money(shown(m_replay.worse.at(to), to)), money(shown(m_replay.better.at(to), to))), next));
    };
    const int left = monthsLeftThisYear();
    if (left > 0) {
        forecast(tr("%1, from today").arg(m_today.year()), 0, left, false);
    }
    for (int i = 1; i <= m_years; ++i) {
        const int to = left + (i * Forecast::kMonthsPerYear);
        const int year = m_today.year() + i;
        forecast(i == 1 ? tr("%1, next year").arg(year) : QString::number(year), to - Forecast::kMonthsPerYear, to, i == 1);
    }
    return rows;
}

QString ForecastController::sameTitle() const
{
    if (!hasForecast()) {
        return {};
    }
    const auto& result = m_lookBack.result();
    return result && std::isfinite(result->you.annualPercent)
        ? tr("Why \"the same\" is %1 and not %2").arg(percentText(m_same.annualPercent()), percentText(result->you.annualPercent))
        : tr("Why \"the same\" is %1").arg(percentText(m_same.annualPercent()));
}

QVariantList ForecastController::sameRows() const
{
    if (!hasForecast()) {
        return {};
    }
    const auto entry = [](const QString& label, const QString& sub, const QString& value) {
        return QVariantMap{{"label", label}, {"sub", sub}, {"value", value}};
    };
    const auto points = [](double value) { return tr("%1 pts").arg(signedNumber(value)); };
    QVariantList rows;
    const auto& result = m_lookBack.result();
    const bool compared = m_same.leadShare > 0;
    if (compared) {
        const int age = result->ageDays / kDaysPerMonth;
        rows.append(entry(tr("Your return a year"), tr("your money has been invested for %n month(s) on average", nullptr, age),
                          percentText(result->you.annualPercent)));
        rows.append(entry(tr("The index on the same dates"), tr("an MSCI World ETF, bought and sold on your dates"),
                          percentText(result->index.annualPercent)));
        rows.append(entry(m_same.leadPoints >= 0 ? tr("Your lead on the index") : tr("Your delay on the index"),
                          tr("the only part that comes from you"), points(m_same.leadPoints)));
    }
    rows.append(entry(tr("The market over a long time"), tr("one period of 10 years out of two did better, since 1985"),
                      percentText(m_same.marketPercent)));
    if (compared) {
        const int share = qRound(m_same.leadShare * kPercent);
        rows.append(entry(m_same.leadPoints >= 0 ? tr("%1 % of your lead").arg(share) : tr("%1 % of your delay").arg(share),
                          tr("this part grows with time, and all of it counts after 10 years"), points(m_same.keptPoints())));
    } else {
        rows.append(entry(tr("Your lead on the index"),
                          m_lookBack.errorText().isEmpty() ? tr("too early: less than 3 months of history") : m_lookBack.errorText(),
                          points(0)));
    }
    return rows;
}

// The caution of the Look back page is about its regular investor, so not here.
QString ForecastController::indexCaution() const
{
    const auto& result = m_lookBack.result();
    if (!result || result->lines.size() < 2 || result->lineEffectCents() == 0) {
        return {};
    }
    // The best gap is the first line.
    const qint64 gap = result->lineEffectCents();
    const Retrospective::Line& line = gap > 0 ? result->lines.first() : result->lines.last();
    const qint64 without = gap - line.gapCents();
    if (gap > 0 ? without > 0 : without < 0) {
        return {};
    }
    return (gap > 0 ? tr("Without %1, you would not be ahead of the index.")
                    : tr("Without %1, you would not be behind the index.")).arg(line.name);
}

QString ForecastController::sameText() const
{
    const auto& result = m_lookBack.result();
    if (!hasForecast() || m_same.leadShare <= 0 || !std::isfinite(result->you.annualPercent)) {
        return {};
    }
    const double yours = result->you.annualPercent;
    if (yours <= m_same.annualPercent()) {
        return indexCaution();
    }
    const double end = Forecast::valueAfter(m_startCents, m_monthly * Money::kCentsPerUnit, yours, months());
    const auto above = m_replay.periods - qRound(m_replay.shareUnder(end) * m_replay.periods);
    QString text = tr("With %1 each year, you would have %2.").arg(percentText(yours), money(shown(end, months())));
    text += QLatin1Char(' ')
        + (above == 0 ? tr("The same plan in the index did not do it in any of the past periods (%1).").arg(periodsText())
                      : tr("The same plan in the index did it in %n past period(s) (%1).", nullptr, above).arg(periodsText()));
    if (!indexCaution().isEmpty()) {
        text += QLatin1Char(' ') + indexCaution();
    }
    return text;
}

// "444 periods of 5 years".
QString ForecastController::periodsText() const
{
    const int count = months();
    const QString length = count % Forecast::kMonthsPerYear == 0
        ? tr("%n year(s)", nullptr, count / Forecast::kMonthsPerYear) : tr("%n month(s)", nullptr, count);
    return tr("%1 periods of %2").arg(m_replay.periods).arg(length);
}

QString ForecastController::sourceText() const
{
    return hasForecast()
        ? tr("Your plan starts again on each month of the MSCI World since 1985, crashes included: %1. They overlap, so "
             "they are not as many separate proofs. \"Worse\" and \"better\" leave out the lowest 10 % and the highest "
             "10 %.").arg(periodsText())
        : QString();
}

// ── The goals ────────────────────────────────────────────────────────────────

QVariantMap ForecastController::paymentGoal(const Data::InvestmentGoal& goal) const
{
    const auto target = static_cast<double>(goal.amountCents);
    const QDate lastYear(m_today.year() - 1, 12, 31);
    const double put = m_investedCents - static_cast<double>(InvestmentCalc::totalsAt(m_lookBack.assets(), lastYear).investedCents);
    const double missing = target - put;
    const double nextYear = m_monthly * Money::kCentsPerUnit * Forecast::kMonthsPerYear;
    const QString next = tr("With %1 a month, %2 would end at %3.").arg(monthlyText()).arg(m_today.year() + 1).arg(money(nextYear));
    return {{"title", tr("Put in %1 each year").arg(money(target))},
            {"value", money(put)},
            {"sub", tr("put in during %1").arg(m_today.year())},
            {"share", std::clamp(put / target, 0.0, 1.0)},
            {"status", missing <= 0 ? tr("Reached") : tr("%1 to go").arg(money(missing))},
            {"variant", missing <= 0 ? "success" : "warning"},
            {"text", missing <= 0 ? next : tr("To put in before the end of the year: %1.").arg(money(missing)) + QLatin1Char(' ') + next}};
}

QVariantMap ForecastController::valueGoal(const Data::InvestmentGoal& goal) const
{
    const auto target = static_cast<double>(goal.amountCents);
    QVariantMap card{{"title", tr("Have %1 at the end of %2").arg(money(target)).arg(goal.year)}, {"share", -1}, {"variant", "neutral"}};
    const auto fill = [&](double value, const QString& sub) {
        card.insert("value", money(value));
        card.insert("sub", sub);
        card.insert("share", std::clamp(value / target, 0.0, 1.0));
    };
    if (goal.year < m_today.year()) {
        const auto value = static_cast<double>(InvestmentCalc::totalsAt(m_lookBack.assets(), QDate(goal.year, 12, 31)).valueCents);
        fill(value, tr("at the end of %1").arg(goal.year));
        card.insert("status", value >= target ? tr("Reached") : tr("Not reached"));
        card.insert("variant", value >= target ? "success" : "warning");
        return card;
    }
    if (!hasForecast()) {
        fill(m_startCents, tr("today"));
        return card;
    }
    // The goal and its figures are amounts of that year: no inflation here.
    const int count = monthsLeftThisYear() + ((goal.year - m_today.year()) * Forecast::kMonthsPerYear);
    const double monthlyCents = m_monthly * Money::kCentsPerUnit;
    const double value = Forecast::valueAfter(m_startCents, monthlyCents, m_annualPercent, count);
    const Forecast::Replay replay = Forecast::replay(m_startCents, monthlyCents, count, m_prices);
    const double success = replay.periods > 0 ? 1.0 - replay.shareUnder(target) : 0.0;
    fill(value, tr("with your settings"));
    QStringList text;
    if (value >= target) {
        const bool likely = success >= kLikelyShare;
        card.insert("status", likely ? tr("On track") : tr("Possible"));
        card.insert("variant", likely ? "success" : "warning");
    } else {
        card.insert("status", tr("%1 short").arg(money(target - value)));
        card.insert("variant", "warning");
        const double needed = Forecast::paymentFor(m_startCents, m_annualPercent, count, target);
        if (std::isfinite(needed)) {
            // Up to the next step of the slider: the goal is then reached.
            const double monthly = std::ceil(Money::fromCents(std::llround(needed)) / kMonthlyStep) * kMonthlyStep;
            const QString amount = money(monthly * Money::kCentsPerUnit);
            card.insert("monthly", monthly);
            card.insert("monthlyText", amount);
            const double rate = Forecast::rateFor(m_startCents, monthlyCents, count, target);
            text.append(std::isfinite(rate) && rate <= kMaxShownRate
                            ? tr("It would take %1 a month, or %2 a year with the same payment.").arg(amount, percentText(rate))
                            : tr("It would take %1 a month.").arg(amount));
        }
    }
    if (replay.periods > 0) {
        text.append(tr("This plan reached the goal in %1 % of the past periods.").arg(qRound(success * kPercent)));
    }
    card.insert("text", text.join(QLatin1Char(' ')));
    return card;
}

QVariantMap ForecastController::indexGoal() const
{
    QVariantMap card{{"title", tr("Do better than the MSCI World")}, {"share", -1}, {"variant", "neutral"}};
    if (!hasForecast() || m_same.leadShare <= 0) {
        card.insert("value", QStringLiteral("—"));
        card.insert("text", tr("The comparison with the index is not available yet."));
        return card;
    }
    const bool ahead = m_same.leadPoints >= 0;
    card.insert("value", tr("%1 pts").arg(signedNumber(m_same.leadPoints)));
    card.insert("sub", tr("a year, since the start"));
    card.insert("status", ahead ? tr("Ahead") : tr("Behind"));
    card.insert("variant", ahead ? "success" : "warning");
    const QString caution = indexCaution();
    card.insert("text", caution.isEmpty() ? tr("The Look back tab shows where this gap comes from.") : caution);
    return card;
}

QVariantList ForecastController::goals() const
{
    QVariantList list;
    if (!goalsShown()) {
        return list;
    }
    for (const Data::InvestmentGoal& goal : m_goals) {
        QVariantMap card;
        switch (goal.kind) {
        case Data::GoalKind::Payment: card = paymentGoal(goal); break;
        case Data::GoalKind::Value: card = valueGoal(goal); break;
        case Data::GoalKind::Index: card = indexGoal(); break;
        }
        card.insert("id", goal.id);
        card.insert("kind", Data::goalKindToDb(goal.kind));
        card.insert("amountField", amountField(goal.amountCents));
        card.insert("year", goal.year);
        list.append(card);
    }
    return list;
}

QVariantList ForecastController::goalPoints() const
{
    QVariantList list;
    if (!goalsShown() || !hasForecast()) {
        return list;
    }
    for (const Data::InvestmentGoal& goal : m_goals) {
        if (goal.kind == Data::GoalKind::Value && goal.year >= m_today.year() && goal.year <= endYear()) {
            const int month = monthsLeftThisYear() + ((goal.year - m_today.year()) * Forecast::kMonthsPerYear);
            list.append(QVariantMap{{"time", msOf(dateOfMonth(month))},
                                    {"value", shown(static_cast<double>(goal.amountCents), month) / Money::kCentsPerUnit}});
        }
    }
    return list;
}

bool ForecastController::setGoalError(const QString& text)
{
    m_goalError = text;
    m_goals = Database::instance().loadInvestmentGoals();
    emit changed();
    return text.isEmpty();
}

bool ForecastController::saveGoal(int id, const QString& kind, const QString& amount, const QString& year)
{
    Data::InvestmentGoal goal;
    goal.id = id;
    if (!Data::goalKindFromDb(kind, goal.kind)) {
        return setGoalError(tr("Choose a kind of goal."));
    }
    if (goal.kind != Data::GoalKind::Index) {
        double value = 0;
        if (!InvestmentsController::parseNumber(amount, value) || !Money::isValid(value) || Money::toCents(value) <= 0) {
            return setGoalError(tr("The amount must be a number above 0."));
        }
        goal.amountCents = Money::toCents(value);
    }
    if (goal.kind == Data::GoalKind::Value) {
        bool isNumber = false;
        goal.year = year.trimmed().toInt(&isNumber);
        const int now = QDate::currentDate().year();
        if (!isNumber || goal.year < now || goal.year > now + kMaxYears) {
            return setGoalError(tr("The year must be between %1 and %2.").arg(now).arg(now + kMaxYears));
        }
    }
    const bool taken = std::any_of(m_goals.cbegin(), m_goals.cend(), [&](const Data::InvestmentGoal& other) {
        return other.id != goal.id && other.kind == goal.kind && other.year == goal.year;
    });
    if (taken) {
        return setGoalError(goal.kind == Data::GoalKind::Value ? tr("There is already a goal for the end of %1: change it instead.").arg(goal.year)
                                                               : tr("You already have this goal: change it instead."));
    }
    Database& db = Database::instance();
    const bool done = goal.id < 0 ? db.addInvestmentGoal(goal) >= 0 : db.updateInvestmentGoal(goal);
    return setGoalError(done ? QString() : db.lastError());
}

bool ForecastController::removeGoal(int id)
{
    Database& db = Database::instance();
    const bool done = db.removeInvestmentGoal(id);
    return setGoalError(done ? QString() : db.lastError());
}

// ── The chart ────────────────────────────────────────────────────────────────

QVariantList ForecastController::pastPoints() const
{
    QVariantList list;
    if (!hasBuys()) {
        return list;
    }
    const auto append = [&](const QDate& date) {
        const InvestmentCalc::Totals totals = InvestmentCalc::totalsAt(m_lookBack.assets(), date);
        list.append(QVariantMap{{"time", msOf(date)},
                                {"value", Money::fromCents(totals.valueCents)},
                                {"invested", Money::fromCents(totals.investedCents)}});
    };
    const QDate first = std::max(m_lookBack.firstDate(), m_today.addMonths(-kPastMonths));
    append(first);
    for (int month = -kPastMonths; month < 0; ++month) {
        const QDate date = dateOfMonth(month);
        if (date > first && date < m_today) {
            append(date);
        }
    }
    if (first < m_today) {
        append(m_today);
    }
    return list;
}

QVariantList ForecastController::forecastPoints() const
{
    QVariantList list;
    if (!hasForecast()) {
        return list;
    }
    const auto units = [](double cents) { return cents / Money::kCentsPerUnit; };
    double invested = m_investedCents;
    for (int month = 0; month <= months(); ++month) {
        if (month > 0) {
            invested += payments(month - 1, month);
        }
        list.append(QVariantMap{{"time", msOf(dateOfMonth(month))},
                                {"value", units(valueAt(month))},
                                {"invested", units(invested)},
                                {"worse", units(shown(m_replay.worse.at(month), month))},
                                {"better", units(shown(m_replay.better.at(month), month))}});
    }
    return list;
}

double ForecastController::valueMax() const
{
    double highest = 1;
    for (const QVariantList& list : {pastPoints(), forecastPoints(), goalPoints()}) {
        for (const QVariant& point : list) {
            for (const char* role : {"value", "invested", "better"}) {
                highest = std::max(highest, point.toMap().value(QLatin1String(role)).toDouble());
            }
        }
    }
    return highest * kValueAxisHeadroom;
}

double ForecastController::minTimeMs() const
{
    const QVariantList past = pastPoints();
    return past.isEmpty() ? msOf(m_today) : past.first().toMap().value(QStringLiteral("time")).toDouble();
}

double ForecastController::maxTimeMs() const
{
    // A year or more after today, and a margin: the dot of a goal at the end of
    // the chart is not cut.
    constexpr double kMargin = 0.015;
    const double end = msOf(dateOfMonth(months()));
    return end + ((end - minTimeMs()) * kMargin);
}
