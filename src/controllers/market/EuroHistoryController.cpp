#include "EuroHistoryController.h"

#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "market/SavedRates.h"
#include "utils/Formatter.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QLocale>

#include <algorithm>

namespace {
const QString kCurrency = QStringLiteral("USD");
constexpr int kMinDays = 7;
constexpr int kMaxDays = 3660; // ten years
constexpr int kRateDecimals = 4;
constexpr double kAxisMargin = 0.15; // of the range, above and under the line
constexpr double kMinAxisSpan = 0.002;
constexpr double kPercent = 100.0;

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}
} // namespace

EuroHistoryController::EuroHistoryController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this,
            &EuroHistoryController::onDayPrices);
}

void EuroHistoryController::setDays(int days)
{
    days = std::clamp(days, kMinDays, kMaxDays);
    if (days == m_days) {
        return;
    }
    m_days = days;
    emit daysChanged();
    refresh();
}

QString EuroHistoryController::sourceName() const
{
    return Market::provider().sourceName();
}

void EuroHistoryController::refresh()
{
    const QDate today = QDate::currentDate();
    m_from = today.addDays(-m_days);
    m_requestId = Market::provider().requestDayPrices(Market::provider().rateSymbol(kCurrency), m_from, today);
    emit changed();
}

void EuroHistoryController::openPage() const
{
    QDesktopServices::openUrl(Market::provider().assetPageUrl(Market::provider().rateSymbol(kCurrency)));
}

QVector<Data::DatedPrice> EuroHistoryController::pricesFrom(const QVector<Data::DatedPrice>& prices, const QDate& from)
{
    QVector<Data::DatedPrice> kept;
    for (const Data::DatedPrice& price : prices) {
        if (price.date.isValid() && price.date >= from && Market::hasValue(price.price) && price.price > 0) {
            kept.append(price);
        }
    }
    std::sort(kept.begin(), kept.end(), [](const Data::DatedPrice& a, const Data::DatedPrice& b) {
        return a.date < b.date;
    });
    return kept;
}

void EuroHistoryController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (requestId != m_requestId) {
        return; // the answer of another controller, or of an older period
    }
    m_requestId = 0;
    const QVector<Data::DatedPrice> kept = pricesFrom(prices.prices, m_from);
    m_failed = !error.isEmpty() || kept.isEmpty();
    if (!m_failed) {
        setPrices(kept);
        SavedRates::save(kCurrency, kept.last().price, kept.last().date);
    }
    emit changed(); // a failure keeps the last points
}

void EuroHistoryController::setPrices(const QVector<Data::DatedPrice>& prices)
{
    m_prices = prices;
    double low = prices.first().price;
    double high = low;
    for (const Data::DatedPrice& price : prices) {
        low = std::min(low, price.price);
        high = std::max(high, price.price);
    }
    const double margin = std::max((high - low) * kAxisMargin, kMinAxisSpan);
    m_minValue = low - margin;
    m_maxValue = high + margin;
    m_minTimeMs = msOf(prices.first().date);
    m_maxTimeMs = msOf(prices.last().date);
    if (m_maxTimeMs <= m_minTimeMs) {
        m_maxTimeMs = m_minTimeMs + msOf(QDate(1970, 1, 2)) - msOf(QDate(1970, 1, 1));
    }
}

QString EuroHistoryController::lastText() const
{
    return m_prices.isEmpty() ? QString() : MarketFormat::euroRate(m_prices.last().price, kCurrency);
}

QString EuroHistoryController::dateText() const
{
    return m_prices.isEmpty() ? QString() : Fmt::dateOrDash(m_prices.last().date);
}

QString EuroHistoryController::changeText() const
{
    if (m_prices.size() < 2) {
        return {};
    }
    return MarketFormat::percent((m_prices.last().price / m_prices.first().price - 1.0) * kPercent);
}

int EuroHistoryController::changeTone() const
{
    if (m_prices.size() < 2 || m_prices.last().price == m_prices.first().price) {
        return 0;
    }
    return m_prices.last().price > m_prices.first().price ? 1 : -1;
}

QString EuroHistoryController::rangeText() const
{
    if (m_prices.isEmpty()) {
        return {};
    }
    double low = m_prices.first().price;
    double high = low;
    for (const Data::DatedPrice& price : m_prices) {
        low = std::min(low, price.price);
        high = std::max(high, price.price);
    }
    return QStringLiteral("%1 – %2").arg(QLocale().toString(low, 'f', kRateDecimals),
                                         QLocale().toString(high, 'f', kRateDecimals));
}

QVariantList EuroHistoryController::timestamps() const
{
    QVariantList list;
    for (const Data::DatedPrice& price : m_prices) {
        list.append(msOf(price.date));
    }
    return list;
}

QVariantList EuroHistoryController::values() const
{
    QVariantList list;
    for (const Data::DatedPrice& price : m_prices) {
        list.append(price.price);
    }
    return list;
}
