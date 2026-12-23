#include "EuroRateController.h"

#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "market/SavedRates.h"
#include "utils/Formatter.h"

#include <QDate>
#include <QDesktopServices>

namespace {
const QString kCurrency = QStringLiteral("USD");
} // namespace

EuroRateController::EuroRateController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPriceReady, this, &EuroRateController::onDayPrice);
}

QString EuroRateController::sourceName() const
{
    return Market::provider().sourceName();
}

void EuroRateController::refresh()
{
    m_requestId = Market::provider().requestDayPrice(Market::provider().rateSymbol(kCurrency), QDate::currentDate());
}

void EuroRateController::openPage() const
{
    QDesktopServices::openUrl(Market::provider().assetPageUrl(Market::provider().rateSymbol(kCurrency)));
}

void EuroRateController::onDayPrice(int requestId, const Market::DayPrice& price, const QString& error)
{
    if (requestId != m_requestId) {
        return;
    }
    m_requestId = 0;
    m_failed = !error.isEmpty() || !Market::hasValue(price.price);
    if (!m_failed) {
        m_rateText = MarketFormat::euroRate(price.price, kCurrency);
        m_dateText = Fmt::dateOrDash(price.date);
        SavedRates::save(kCurrency, price.price, price.date);
    }
    emit changed();
}
