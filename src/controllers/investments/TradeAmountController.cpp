#include "TradeAmountController.h"

#include "controllers/investments/InvestmentsController.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "utils/Formatter.h"

#include <QLocale>

#include <cmath>
#include <limits>

namespace {
constexpr int kRateDecimals = 4;
constexpr int kAmountDecimals = 6; // a unit price keeps 6 decimals (AssetOperationsTable)
} // namespace

TradeAmountController::TradeAmountController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPriceReady, this, &TradeAmountController::onDayPrice);
}

void TradeAmountController::setAccountCurrency(const QString& currency)
{
    const QString value = currency.isEmpty() ? QStringLiteral("EUR") : currency;
    if (value == m_accountCurrency) {
        return;
    }
    // A new account: the price starts in its currency.
    m_accountCurrency = value;
    m_priceCurrency = value;
    requestRates();
    emit changed();
}

void TradeAmountController::setPriceCurrency(const QString& currency)
{
    const QString value = currency == otherCurrency() ? currency : m_accountCurrency;
    if (value == m_priceCurrency) {
        return;
    }
    m_priceCurrency = value;
    requestRates();
    emit changed();
}

void TradeAmountController::setDate(const QString& date)
{
    if (date == m_date) {
        return;
    }
    const QDate before = rateDate();
    m_date = date;
    if (rateDate() != before) {
        m_perEuro.clear();
        m_rateDays.clear();
        m_failedCurrencies.clear();
        requestRates();
    }
    emit changed();
}

QString TradeAmountController::otherCurrency() const
{
    return m_accountCurrency == QLatin1String("USD") ? QStringLiteral("EUR") : QStringLiteral("USD");
}

QString TradeAmountController::accountSymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(m_accountCurrency));
}

QString TradeAmountController::otherSymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(otherCurrency()));
}

QString TradeAmountController::priceSymbol() const
{
    return Fmt::currencySymbol(Fmt::currencyFromCode(m_priceCurrency));
}

QDate TradeAmountController::rateDate() const
{
    // A date to come has no rate yet: the rate of today.
    const QDate date = QDate::fromString(m_date.trimmed(), Qt::ISODate);
    const QDate today = QDate::currentDate();
    return date.isValid() && date < today ? date : today;
}

void TradeAmountController::requestRates()
{
    m_requests.clear();
    if (!converts()) {
        return;
    }
    for (const QString& currency : CurrencyConversion::ratesNeeded(m_priceCurrency, m_accountCurrency)) {
        if (m_perEuro.contains(currency)) {
            continue;
        }
        m_failedCurrencies.removeAll(currency);
        const int id = Market::provider().requestDayPrice(Market::provider().rateSymbol(currency), rateDate());
        m_requests.insert(id, currency);
    }
}

void TradeAmountController::onDayPrice(int requestId, const Market::DayPrice& price, const QString& error)
{
    const auto found = m_requests.constFind(requestId);
    if (found == m_requests.cend()) {
        return;
    }
    const QString currency = found.value();
    m_requests.erase(found);
    if (error.isEmpty() && Market::hasValue(price.price) && price.price > 0) {
        m_perEuro.insert(currency, price.price);
        m_rateDays.insert(currency, price.date);
    } else if (!m_failedCurrencies.contains(currency)) {
        m_failedCurrencies.append(currency);
    }
    emit changed();
}

bool TradeAmountController::hasRate() const
{
    return converts() && std::isfinite(convert(1.0));
}

bool TradeAmountController::failed() const
{
    return converts() && !running() && !hasRate();
}

double TradeAmountController::convert(double value) const
{
    if (!converts()) {
        return value;
    }
    for (const QString& currency : CurrencyConversion::ratesNeeded(m_priceCurrency, m_accountCurrency)) {
        if (!m_perEuro.contains(currency)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
    }
    return CurrencyConversion::convert(value, m_priceCurrency, m_accountCurrency, m_perEuro);
}

QString TradeAmountController::rateText() const
{
    if (!converts()) {
        return {};
    }
    if (running()) {
        return tr("Reading the rate of %1…").arg(Fmt::dateOrDash(rateDate()));
    }
    if (!hasRate()) {
        return tr("No exchange rate for this date (no connection?). Type the amounts in %1, or try again later.")
            .arg(m_accountCurrency);
    }
    QDate day;
    for (auto it = m_rateDays.cbegin(); it != m_rateDays.cend(); ++it) {
        if (!day.isValid() || it.value() < day) {
            day = it.value();
        }
    }
    return tr("1 %1 = %2 %3 · rate of %4")
        .arg(m_priceCurrency, QLocale().toString(convert(1.0), 'f', kRateDecimals), m_accountCurrency,
             Fmt::dateOrDash(day));
}

QString TradeAmountController::inAccount(const QString& text) const
{
    if (!converts() || text.trimmed().isEmpty()) {
        return text;
    }
    double value = 0.0;
    if (!InvestmentsController::parseNumber(text, value)) {
        return {};
    }
    const double result = convert(value);
    return std::isfinite(result) ? QString::number(result, 'f', kAmountDecimals) : QString();
}

QString TradeAmountController::totalText(const QString& units, const QString& price, const QString& fees,
                                         bool sell) const
{
    double unitCount = 0.0;
    double unitPrice = 0.0;
    double feeAmount = 0.0;
    if (units.trimmed().isEmpty() || price.trimmed().isEmpty()
        || !InvestmentsController::parseNumber(units, unitCount) || !InvestmentsController::parseNumber(price, unitPrice)
        || !InvestmentsController::parseNumber(fees, feeAmount) || unitCount <= 0 || unitPrice < 0) {
        return {};
    }
    const double typed = unitCount * unitPrice + (sell ? -feeAmount : feeAmount);
    const double total = convert(typed);
    if (!std::isfinite(total)) {
        return {};
    }
    const QString text = Fmt::money(total, Fmt::currencyFromCode(m_accountCurrency));
    // Converted: the typed total after it ("139,20 € (149,00 $)").
    return converts() ? tr("%1 (%2)").arg(text, Fmt::money(typed, Fmt::currencyFromCode(m_priceCurrency))) : text;
}
