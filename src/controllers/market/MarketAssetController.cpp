#include "MarketAssetController.h"

#include "calc/Periods.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "market/MarketStats.h"
#include "market/Watchlist.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>

using KpiHelp::explained;

namespace {

constexpr double kAxisMargin = 0.06; // 6% of the span above and under the values
constexpr double kPercent = 100.0;

QString dateText(qint64 ms, const QString& format)
{
    return QLocale().toString(QDateTime::fromMSecsSinceEpoch(ms).date(), format);
}

} // namespace

MarketAssetController::MarketAssetController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::historyReady, this, &MarketAssetController::onHistory);
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this, &MarketAssetController::onDayPrices);
}

void MarketAssetController::setSymbol(const QString& symbol)
{
    if (symbol == m_symbol) {
        return;
    }
    m_symbol = symbol.trimmed();
    m_history = Market::History{};
    m_compared.clear();
    emit symbolChanged();
    reload();
}

void MarketAssetController::setName(const QString& name)
{
    if (name == m_name) {
        return;
    }
    m_name = name;
    emit changed();
}

void MarketAssetController::setRange(const QString& key)
{
    Market::Range range = m_range;
    if (!Market::rangeFromKey(key, range) || range == m_range) {
        return;
    }
    m_range = range;
    m_compared.clear();
    reload();
}

void MarketAssetController::setShowPercent(bool value)
{
    if (value == m_showPercent) {
        return;
    }
    m_showPercent = value;
    compute();
}

void MarketAssetController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        compute();
    }
}

int MarketAssetController::comparedMonths() const
{
    constexpr int kQuarter = 3;
    constexpr int kHalfYear = 6;
    constexpr int kYear = 12;
    switch (m_range) {
    case Market::Range::YearToDate: return Periods::kThisYear;
    case Market::Range::Month1: return 1;
    case Market::Range::Month3: return kQuarter;
    case Market::Range::Month6: return kHalfYear;
    case Market::Range::Year1: return kYear;
    case Market::Range::Year5:
    case Market::Range::Max: break;
    }
    return Periods::kAll;
}

QString MarketAssetController::comparedText() const
{
    return m_compared.size() < 2 ? QString() : PeriodText::before(comparedMonths(), QDate::currentDate());
}

QVariantList MarketAssetController::comparedPoints() const
{
    QVariantList points;
    if (!m_compare || m_compared.size() < 2 || m_history.times.isEmpty()) {
        return points;
    }
    const double first = m_compared.first().price;
    const auto from = static_cast<double>(m_history.times.first());
    const auto to = static_cast<double>(m_history.times.last());
    for (const Data::DatedPrice& day : m_compared) {
        const auto shownAt = static_cast<double>(Periods::after(comparedMonths(), day.date).startOfDay().toMSecsSinceEpoch());
        points.append(QVariantMap{{"t", std::clamp(shownAt, from, to)},
                                  {"realT", static_cast<double>(day.date.startOfDay().toMSecsSinceEpoch())},
                                  {"value", m_showPercent ? (day.price / first - 1.0) * kPercent : day.price}});
    }
    return points;
}

QVariantList MarketAssetController::ranges() const
{
    return {
        QVariantMap{{"key", QStringLiteral("ytd")}, {"label", tr("This year")}},
        QVariantMap{{"key", QStringLiteral("1mo")}, {"label", tr("1 M")}},
        QVariantMap{{"key", QStringLiteral("3mo")}, {"label", tr("3 M")}},
        QVariantMap{{"key", QStringLiteral("6mo")}, {"label", tr("6 M")}},
        QVariantMap{{"key", QStringLiteral("1y")}, {"label", tr("1 Y")}},
        QVariantMap{{"key", QStringLiteral("5y")}, {"label", tr("5 Y")}},
        QVariantMap{{"key", QStringLiteral("max")}, {"label", tr("Max")}},
    };
}

QString MarketAssetController::kindLabel() const
{
    return m_history.symbol.isEmpty() ? QString() : MarketFormat::assetClassLabel(m_history.assetClass);
}

QString MarketAssetController::priceText() const
{
    return MarketFormat::price(m_history.price, m_history.currency);
}

QString MarketAssetController::changeText() const
{
    if (m_history.closes.isEmpty()) {
        return QString();
    }
    return MarketFormat::percent(MarketStats::changePercent(m_history.closes.first(), m_history.closes.last()));
}

int MarketAssetController::changeTone() const
{
    if (m_history.closes.isEmpty()) {
        return 0;
    }
    return MarketFormat::tone(MarketStats::changePercent(m_history.closes.first(), m_history.closes.last()));
}

QString MarketAssetController::axisDateFormat() const
{
    switch (m_range) {
    case Market::Range::Month1:
    case Market::Range::Month3: return QStringLiteral("dd MMM");
    case Market::Range::YearToDate:
    case Market::Range::Month6:
    case Market::Range::Year1: return QStringLiteral("MMM yy");
    case Market::Range::Year5:
    case Market::Range::Max: return QStringLiteral("yyyy");
    }
    return QStringLiteral("MMM yy");
}

QString MarketAssetController::tipDateFormat() const
{
    return m_range == Market::Range::Max ? QStringLiteral("MMM yyyy") : QStringLiteral("dd MMM yyyy");
}

bool MarketAssetController::watched() const
{
    return !m_symbol.isEmpty() && Watchlist::contains(m_symbol);
}

QString MarketAssetController::sourceName() const
{
    return Market::provider().sourceName();
}

QVariantList MarketAssetController::times() const
{
    QVariantList result;
    result.reserve(m_history.times.size());
    for (const qint64 time : m_history.times) {
        result.append(static_cast<double>(time));
    }
    return result;
}

QVariantList MarketAssetController::values() const
{
    QVariantList result;
    result.reserve(m_history.closes.size());
    const double first = m_history.closes.isEmpty() ? 0.0 : m_history.closes.first();
    for (const double close : m_history.closes) {
        result.append(m_showPercent && first != 0.0 ? (close / first - 1.0) * kPercent : close);
    }
    return result;
}

void MarketAssetController::reload()
{
    if (m_symbol.isEmpty()) {
        return;
    }
    m_error.clear();
    m_comparedRequestId = 0; // a late answer is ignored
    m_requestId = Market::provider().requestHistory(m_symbol, m_range);
    emit changed();
}

// The daily prices of the range before. No message when they do not come: the
// chart shows the range alone.
void MarketAssetController::requestCompared()
{
    m_compared.clear();
    const int months = comparedMonths();
    if (months == Periods::kAll || m_history.closes.isEmpty()) {
        return;
    }
    const QDate today = QDate::currentDate();
    m_comparedRequestId = Market::provider().requestDayPrices(
        m_symbol, Periods::before(months, Periods::firstDay(months, today)), Periods::before(months, today));
}

void MarketAssetController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (m_comparedRequestId == 0 || requestId != m_comparedRequestId) {
        return;
    }
    m_comparedRequestId = 0;
    // The same currency, or the two lines have no common scale.
    if (error.isEmpty() && prices.currency == m_history.currency) {
        for (const Data::DatedPrice& day : prices.prices) {
            if (Market::hasValue(day.price) && day.price > 0) {
                m_compared.append(day);
            }
        }
    }
    compute();
}

void MarketAssetController::onHistory(int requestId, const Market::History& history, const QString& error)
{
    if (requestId != m_requestId) {
        return;
    }
    m_requestId = 0;
    m_error = error;
    if (error.isEmpty()) {
        m_history = history;
        if (m_name.isEmpty() || m_name == m_symbol) {
            m_name = history.name;
        }
        if (m_history.closes.isEmpty()) {
            m_error = tr("The source has no price for this range.");
        }
        requestCompared();
    }
    compute();
}

void MarketAssetController::compute()
{
    m_stats.clear();
    m_historyRows.clear();
    const QVector<qint64>& times = m_history.times;
    const QVector<double>& closes = m_history.closes;
    if (closes.isEmpty()) {
        m_minTimeMs = 0;
        m_maxTimeMs = 1;
        m_minValue = 0;
        m_maxValue = 1;
        emit changed();
        return;
    }

    const QVariantList points = values();
    double low = points.first().toDouble();
    double high = low;
    for (const QVariant& point : points) {
        low = std::min(low, point.toDouble());
        high = std::max(high, point.toDouble());
    }
    for (const QVariant& point : comparedPoints()) {
        const double value = point.toMap().value(QStringLiteral("value")).toDouble();
        low = std::min(low, value);
        high = std::max(high, value);
    }
    const double span = std::max(high - low, std::abs(high) * 0.01 + 0.01); // NOLINT(readability-magic-numbers) — a flat line still has a span
    m_minValue = low - span * kAxisMargin;
    m_maxValue = high + span * kAxisMargin;
    if (!m_showPercent && low >= 0 && m_minValue < 0) {
        m_minValue = 0;
    }
    m_minTimeMs = static_cast<double>(times.first());
    m_maxTimeMs = static_cast<double>(std::max(times.last(), times.first() + 1));

    const MarketStats::Summary summary =
        MarketStats::summarize(times, closes, MarketStats::pointsPerYear(m_history.interval));
    const QString currency = m_history.currency;
    const QString dayFormat = tipDateFormat();
    const QString comparedChange = m_compared.size() < 2 ? QString()
        : MarketFormat::percent(MarketStats::changePercent(m_compared.first().price, m_compared.last().price));
    m_stats = {
        explained(QVariantMap{{"label", tr("Change over the range")}, {"value", MarketFormat::percent(summary.changePercent)},
                    {"sub", PeriodText::withFigure(tr("from %1 to %2").arg(MarketFormat::price(summary.first, currency),
                                                                           MarketFormat::price(summary.last, currency)),
                                                   comparedText(), comparedChange)},
                    {"tone", MarketFormat::tone(summary.changePercent)}},
                  tr("How much the price changed between the start and the end of the range."),
                  tr("(last close − first close) ÷ first close.")),
        explained(QVariantMap{{"label", tr("Highest close")}, {"value", MarketFormat::price(summary.high, currency)},
                    {"sub", dateText(summary.highTime, dayFormat)}, {"tone", 0}},
                  tr("The highest closing price of the range, and its date."),
                  QString()),
        explained(QVariantMap{{"label", tr("Lowest close")}, {"value", MarketFormat::price(summary.low, currency)},
                    {"sub", dateText(summary.lowTime, dayFormat)}, {"tone", 0}},
                  tr("The lowest closing price of the range, and its date."),
                  QString()),
        explained(QVariantMap{{"label", tr("Largest fall")}, {"value", MarketFormat::percent(summary.maxDrawdownPercent)},
                    {"sub", tr("from a peak to a later low")},
                    {"tone", summary.maxDrawdownPercent < 0 ? -1 : 0}},
                  tr("The worst loss of the range: for someone who bought at a peak and sold at the lowest point after it."),
                  tr("(low − highest close before it) ÷ that highest close.")),
        explained(QVariantMap{{"label", tr("Volatility")}, {"value", MarketFormat::plainPercent(summary.volatilityPercent)},
                    {"sub", tr("yearly, from the points of the range")}, {"tone", 0}},
                  tr("How much the price moves up and down. The higher it is, the more the price can change in a short time."),
                  tr("the usual gap between the changes of the price and their average (standard deviation), scaled to one year.")),
        explained(QVariantMap{{"label", tr("52 weeks")},
                    {"value", QStringLiteral("%1 – %2").arg(MarketFormat::price(m_history.fiftyTwoWeekLow, QString()),
                                                            MarketFormat::price(m_history.fiftyTwoWeekHigh, QString()))},
                    {"sub", tr("lowest and highest price")}, {"tone", 0}},
                  tr("The lowest and the highest price of the last 52 weeks, whatever the range of the chart. Given by the source of the prices."),
                  QString()),
    };

    for (qsizetype i = closes.size() - 1; i >= 0; --i) {
        const double change = i > 0 ? MarketStats::changePercent(closes.at(i - 1), closes.at(i))
                                    : MarketStats::changePercent(m_history.previousClose, closes.at(i));
        m_historyRows.append(QVariantMap{
            {"dateText", dateText(times.at(i), dayFormat)},
            {"closeText", MarketFormat::price(closes.at(i), currency)},
            {"changeText", MarketFormat::percent(change)},
            {"tone", MarketFormat::tone(change)},
        });
    }
    emit changed();
}

void MarketAssetController::toggleWatched()
{
    if (m_symbol.isEmpty()) {
        return;
    }
    if (Watchlist::contains(m_symbol)) {
        Watchlist::remove(m_symbol);
    } else {
        Market::Quote quote;
        quote.symbol = m_symbol;
        quote.name = m_name.isEmpty() ? m_history.name : m_name;
        quote.assetClass = m_history.assetClass;
        quote.exchange = m_history.exchange;
        quote.currency = m_history.currency;
        Watchlist::add(quote);
    }
    emit changed();
}

void MarketAssetController::openAssetPage() const
{
    if (!m_symbol.isEmpty()) {
        QDesktopServices::openUrl(Market::provider().assetPageUrl(m_symbol));
    }
}

void MarketAssetController::openHistoryPage() const
{
    if (!m_symbol.isEmpty()) {
        QDesktopServices::openUrl(Market::provider().historyPageUrl(m_symbol));
    }
}
