#include "AssetPriceController.h"

#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "models/Account.h"
#include "utils/Formatter.h"

#include <QDateTime>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <iterator>
#include <utility>

namespace {

constexpr double kPercent = 100.0;
constexpr double kPriceMargin = 0.1; // a tenth of the range, as AssetDetailController
constexpr double kFlatPriceMargin = 0.05;
constexpr int kMaxMonths = 240;

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

} // namespace

AssetPriceController::AssetPriceController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this, &AssetPriceController::onDayPrices);
}

void AssetPriceController::setAssetId(int assetId)
{
    if (assetId == m_assetId) {
        return;
    }
    m_assetId = assetId;
    show({}); // not the prices of another asset
    refresh();
}

void AssetPriceController::setMonths(int months)
{
    months = std::clamp(months, 0, kMaxMonths);
    if (months == m_months) {
        return;
    }
    m_months = months;
    refresh();
}

void AssetPriceController::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    refresh();
}

void AssetPriceController::refresh()
{
    // A late answer to an older request is ignored.
    m_priceRequest = 0;
    m_rateRequests.clear();
    m_rates.clear();
    m_source = {};
    m_note.clear();
    if (!m_active) {
        emit changed();
        return;
    }

    m_asset = Data::InvestmentAsset();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        for (const Data::InvestmentAsset& asset : Database::instance().loadInvestmentAssets(account.id)) {
            if (asset.id == m_assetId) {
                m_asset = asset;
                m_currency = Fmt::currencyFromCode(account.currency) == Fmt::Currency::USD ? QStringLiteral("USD")
                                                                                           : QStringLiteral("EUR");
            }
        }
    }
    const QDate today = QDate::currentDate();
    const QDate first = InvestmentCalc::firstDate({m_asset});
    m_start = m_months > 0 ? today.addMonths(-m_months) : first;
    if (!m_start.isValid() || m_start > today) {
        m_start = today;
    }
    if (m_asset.id < 0) {
        show({});
    } else if (!m_asset.market.isSet()) {
        showSavedPrices(tr("This line is not linked: the chart shows only the prices that you entered."));
    } else {
        m_priceRequest = Market::provider().requestDayPrices(m_asset.market.symbol, m_start, today);
    }
    emit changed();
}

void AssetPriceController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (m_priceRequest != 0 && requestId == m_priceRequest) {
        m_priceRequest = 0;
        if (!error.isEmpty()) {
            showSavedPrices(tr("The online prices are not available (%1). The chart shows the saved prices.").arg(error));
            emit changed();
            return;
        }
        m_source = prices;
        for (const QString& currency : CurrencyConversion::ratesNeeded(prices.currency, m_currency)) {
            m_rateRequests.insert(Market::provider().requestDayPrices(Market::provider().rateSymbol(currency), m_start,
                                                                      QDate::currentDate()),
                                  currency);
        }
    } else if (m_rateRequests.contains(requestId)) {
        const QString currency = m_rateRequests.take(requestId);
        if (error.isEmpty()) {
            m_rates.insert(currency, prices);
        }
    } else {
        return;
    }
    if (m_rateRequests.isEmpty()) {
        showOnlinePrices();
    }
    emit changed();
}

void AssetPriceController::showOnlinePrices()
{
    const QStringList currencies = CurrencyConversion::ratesNeeded(m_source.currency, m_currency);
    QVector<Data::DatedPrice> converted;
    for (const Data::DatedPrice& day : std::as_const(m_source.prices)) {
        QHash<QString, double> perEuro;
        for (const QString& currency : currencies) {
            // The last rate on or before the day, as OnlineHistoryController.
            if (const auto rate = InvestmentCalc::priceOn(m_rates.value(currency).prices, day.date)) {
                perEuro.insert(currency, rate->price);
            }
        }
        const double price = CurrencyConversion::convert(day.price, m_source.currency, m_currency, perEuro);
        if (Market::hasValue(price) && price > 0) {
            converted.append({day.date, price});
        }
    }
    // The price of the start is the last one on or before it (a weekend).
    QVector<Data::DatedPrice> period;
    if (const auto atStart = InvestmentCalc::priceOn(converted, m_start)) {
        period.append({m_start, atStart->price});
    }
    std::copy_if(converted.cbegin(), converted.cend(), std::back_inserter(period),
                 [this](const Data::DatedPrice& day) { return day.date > m_start; });
    if (period.isEmpty()) {
        showSavedPrices(tr("No online price in the currency of the account. The chart shows the saved prices."));
        return;
    }
    show(period);
}

void AssetPriceController::showSavedPrices(const QString& note)
{
    m_note = note;
    const QDate today = QDate::currentDate();
    QVector<QDate> days = {m_start, today};
    for (const Data::DatedPrice& price : std::as_const(m_asset.onlinePrices)) {
        days.append(price.date);
    }
    for (const Data::AssetOperation& operation : std::as_const(m_asset.operations)) {
        days.append(operation.date);
    }
    std::sort(days.begin(), days.end());
    days.erase(std::unique(days.begin(), days.end()), days.end());
    QVector<Data::DatedPrice> prices;
    for (const QDate& day : std::as_const(days)) {
        if (day < m_start || day > today) {
            continue;
        }
        const InvestmentCalc::Position at = InvestmentCalc::positionAt(m_asset, day);
        if (at.priceDate.isValid() && at.unitPrice > 0) {
            prices.append({day, at.unitPrice});
        }
    }
    show(prices);
}

void AssetPriceController::show(const QVector<Data::DatedPrice>& prices)
{
    m_points.clear();
    m_changeText.clear();
    m_changeTone = 0;
    m_priceMin = 0;
    m_priceMax = 1;
    const QDate today = QDate::currentDate();
    // The axis starts at the first price: an asset can be younger than the period.
    const QDate first = prices.isEmpty() ? today : prices.first().date;
    m_minTimeMs = msOf(std::min(first, today.addDays(-1))); // Qt Graphs divides by the length
    m_maxTimeMs = msOf(today);
    if (prices.isEmpty()) {
        return;
    }

    // One price out of `step`, counted from the end: the last price is always
    // there, and the first one is added.
    const qsizetype step = ((prices.size() - 1) / (kMaxPoints - 1)) + 1;
    double lowest = prices.first().price;
    double highest = lowest;
    for (qsizetype i = 0; i < prices.size(); ++i) {
        if (i != 0 && (prices.size() - 1 - i) % step != 0) {
            continue;
        }
        const Data::DatedPrice& day = prices.at(i);
        m_points.append(QVariantMap{{"t", msOf(day.date)}, {"price", day.price}});
        lowest = std::min(lowest, day.price);
        highest = std::max(highest, day.price);
    }
    const double margin = highest > lowest ? (highest - lowest) * kPriceMargin : highest * kFlatPriceMargin;
    m_priceMin = std::max(0.0, lowest - margin);
    m_priceMax = highest + margin;

    if (prices.size() > 1) {
        const double change = (prices.last().price / prices.first().price - 1.0) * kPercent;
        m_changeTone = change > 0 ? 1 : (change < 0 ? -1 : 0);
        m_changeText = QStringLiteral("%1%2 %").arg(change >= 0 ? QStringLiteral("+") : QString(),
                                                    QLocale().toString(change, 'f', 1));
    }
}
