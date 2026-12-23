#include "RetrospectiveController.h"

#include "calc/InvestmentCalc.h"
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

constexpr int kDaysPerMonth = 30;
constexpr int kOldPriceDays = 7;
constexpr int kMinAxisDays = 7;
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
    m_result = Retrospective::compare(m_assets, converted, QDate::currentDate());
    if (!m_result) {
        m_errorText = converted.isEmpty()
            ? tr("The prices of the index are not available in the currency of the account.")
            : tr("This index has no price on your first buy (%1). Its first price is of %2. Choose another index.")
                  .arg(Fmt::dateOrDash(m_firstDate), Fmt::dateOrDash(converted.first().date));
    }
}

bool RetrospectiveController::tooEarly() const
{
    return m_result && m_result->verdict == Retrospective::Verdict::TooEarly;
}

QString RetrospectiveController::headline() const
{
    if (!m_result) {
        return {};
    }
    // Ahead or behind, but not a habit: no "clearly", whatever the gap.
    const bool judged = m_result->verdict != Retrospective::Verdict::TooEarly
        && m_result->verdict != Retrospective::Verdict::SameAsIndex;
    if (judged && m_result->isFragile()) {
        const bool ahead = m_result->gapPoints() > 0;
        if (m_result->decisiveLine >= 0) {
            return ahead ? tr("You are ahead of the market, thanks to one line only")
                         : tr("You are behind the market, because of one line only");
        }
        return ahead ? tr("You are ahead of the market, but not for long yet")
                     : tr("You are behind the market, but not for long yet");
    }
    switch (m_result->verdict) {
    case Retrospective::Verdict::TooEarly: return tr("Too early to judge you");
    case Retrospective::Verdict::MuchWorse: return tr("You do clearly worse than the market, for now");
    case Retrospective::Verdict::Worse: return tr("You do a little worse than the market, for now");
    case Retrospective::Verdict::SameAsIndex: return tr("You do as well as the market");
    case Retrospective::Verdict::Better: return tr("You do a little better than the market, for now");
    case Retrospective::Verdict::MuchBetter: return tr("You do clearly better than the market, for now");
    }
    return {};
}

QString RetrospectiveController::summary() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Result& result = *m_result;
    if (tooEarly()) {
        return tr("Your money has been invested for %1 on average. Over so short a time, a gap with the market is "
                  "mostly luck. The verdict comes from 12 months on average. Until then, here is what the app can "
                  "already measure.").arg(ageText());
    }
    QString text = result.pocketCents > 0
        ? tr("The %1 that you invested gave %2, with the money that you took out.").arg(money(result.investedCents), money(result.you.wealthCents))
        : tr("The %1 that you invested are worth %2.").arg(money(result.investedCents), money(result.you.wealthCents));
    text += QLatin1Char(' ')
        + tr("On the same dates in an ETF %1, they would have given %2.").arg(indexName(), money(result.index.wealthCents));
    // The line that explains the most of the gap, in the direction of the gap.
    const qint64 gap = result.lineEffectCents();
    if (result.lines.size() >= 2 && gap != 0) {
        const Retrospective::Line& line = gap > 0 ? result.lines.first() : result.lines.last();
        text += QLatin1Char(' ') + tr("The line that weighs the most in this gap: %1.").arg(line.name);
    }
    if (result.dateEffectCents() != 0) {
        text += QLatin1Char(' ')
            + (result.dateEffectCents() > 0
                   ? tr("Your dates helped you: %1 against an equal amount each month.")
                   : tr("Your dates did not help you: %1 against an equal amount each month."))
                  .arg(money(result.dateEffectCents(), true));
    }
    return text;
}

QString RetrospectiveController::gapText() const
{
    return m_result && std::isfinite(m_result->gapPoints())
        ? tr("%1 points a year").arg(signedNumber(m_result->gapPoints())) : QString();
}

double RetrospectiveController::gapPosition() const
{
    if (!m_result || !std::isfinite(m_result->gapPoints())) {
        return 0.5;
    }
    // Five equal parts, with their limits at -5, -1, 1 and 5 points, as
    // Retrospective::verdictOf().
    const double gap = m_result->gapPoints();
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
    const int days = m_result->ageDays;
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
    const bool ahead = m_result->lineEffectCents() > 0;
    QStringList reasons;
    if (m_result->decisiveLine >= 0) {
        const QString name = m_result->lines.at(m_result->decisiveLine).name;
        reasons.append((ahead ? tr("Without %1, you would not be ahead of the index.")
                              : tr("Without %1, you would not be behind the index.")).arg(name));
    }
    if (m_result->leadDays < Retrospective::kSteadyLeadDays) {
        const QString since = Fmt::dateOrDash(m_result->points.last().date.addDays(-m_result->leadDays));
        reasons.append((ahead ? tr("You are ahead of the index only since %1.")
                              : tr("You are behind the index only since %1.")).arg(since));
    }
    return reasons.join(QLatin1Char(' '));
}

QString RetrospectiveController::firstBuyText() const
{
    return Fmt::dateOrDash(m_firstDate);
}

QString RetrospectiveController::oldPricesText() const
{
    QStringList names;
    const QDate today = QDate::currentDate();
    for (const Data::InvestmentAsset& asset : m_assets) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
        if (position.units > 0 && position.priceDate.isValid() && position.priceDate.daysTo(today) > kOldPriceDays) {
            names.append(asset.name);
        }
    }
    return names.isEmpty() ? QString()
                           : tr("Prices older than a week make the comparison wrong: %1. Update them, or link these "
                                "lines to an online price.").arg(names.join(QStringLiteral(", ")));
}

QVariantList RetrospectiveController::ways() const
{
    if (!m_result) {
        return {};
    }
    const Retrospective::Result& result = *m_result;
    const auto way = [this](const QString& name, const Retrospective::Outcome& outcome, const QString& detail,
                            const QString& info, const QString& method) {
        return QVariantMap{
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
    };
    return {
        way(tr("You"), result.you, tr("your lines, at your dates"),
            tr("What your money became: the value of today, and the money of your sells that you did not invest again."),
            tr("value today + money of the sells not invested again. Gain: this amount − new money. A buy uses the money "
               "of your earlier sells first, only the rest is new money. A year: the rate that gives this result from "
               "the date of each buy and sell.")),
        way(tr("Index at your dates"), result.index, tr("each buy replaced by %1").arg(indexName()),
            tr("What you would have with the same money, on the same days, in one ETF of the index."),
            tr("each buy, with its fees, buys the ETF at its price of the day, and each sell sells the ETF for the same "
               "amount. So both have the same money at work on each day.")),
        way(tr("Regular investor"), result.regular,
            tr("%1 of %2 each month, same new money").arg(money(result.regularPartCents), indexName()),
            tr("A simple reference for an average investor: no choice of a line, no choice of a date. It is computed, "
               "not a statistic on real people."),
            tr("your new money ÷ %n month(s), in the ETF on the same day of each month. Money moved from a line to "
               "another counts once. The money that you took out for good goes out of it too.", nullptr, result.regularParts)),
    };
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
            period = tr("%1 (to today)").arg(period);
        } else if (year.from == m_result->firstBuy) {
            period = tr("%1 (from %2)").arg(period, Fmt::dateOrDash(year.from));
        }
        rows.append(QVariantMap{{"periodText", period},
                                {"yourText", percentText(year.yourPercent)},
                                {"indexText", percentText(year.indexPercent)},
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
    return tr("Years in which you did better than the index: %1 out of %2.").arg(better).arg(m_result->years.size());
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
                                    {"regular", Money::fromCents(point.regularCents)}});
        }
    }
    return list;
}
