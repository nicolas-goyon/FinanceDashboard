#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_TRADEAMOUNTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_TRADEAMOUNTCONTROLLER_H

#include "market/MarketTypes.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqml.h>

// ── TradeAmountController ─────────────────────────────────────────────────────
//
// The amounts of the form of a buy or a sell (qml/components/TradeFields.qml).
// The price and the fees can be in the currency of the account or in one other
// currency (the dollar for an account in euros, the euro for the others). In
// the other currency, the controller reads the exchange rate of the date of
// the operation (Market::provider(), the last day with a rate on or before it)
// and converts the price and the fees to the currency of the account. The
// database keeps the amounts in the currency of the account.
//
// With no rate (no network, no rate for the date), `canSave` is false: the
// form does not save an amount in dollars as an amount in euros.
//
// The total of the operation: units × price + fees for a buy, units × price −
// fees for a sell, in the currency of the account.
class TradeAmountController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The code of the currency of the account ("EUR").
    Q_PROPERTY(QString accountCurrency READ accountCurrency WRITE setAccountCurrency NOTIFY changed)
    // The currency of the price and of the fees: accountCurrency or otherCurrency.
    Q_PROPERTY(QString priceCurrency READ priceCurrency WRITE setPriceCurrency NOTIFY changed)
    // The date of the operation, "yyyy-MM-dd".
    Q_PROPERTY(QString date READ date WRITE setDate NOTIFY changed)
    // "USD" for an account in euros, else "EUR".
    Q_PROPERTY(QString otherCurrency READ otherCurrency NOTIFY changed)
    // The symbols of the two currencies, for the button of the form ("€", "$").
    Q_PROPERTY(QString accountSymbol READ accountSymbol NOTIFY changed)
    Q_PROPERTY(QString otherSymbol READ otherSymbol NOTIFY changed)
    Q_PROPERTY(QString priceSymbol READ priceSymbol NOTIFY changed)
    // True when the price is not in the currency of the account.
    Q_PROPERTY(bool converts READ converts NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // A conversion with no rate: the form cannot save.
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    Q_PROPERTY(bool canSave READ canSave NOTIFY changed)
    // "1 USD = 0,9234 EUR · rate of 19/12/2026", or a message while the rate is read or is missing.
    Q_PROPERTY(QString rateText READ rateText NOTIFY changed)

public:
    explicit TradeAmountController(QObject* parent = nullptr);

    [[nodiscard]] QString accountCurrency() const { return m_accountCurrency; }
    void setAccountCurrency(const QString& currency);
    [[nodiscard]] QString priceCurrency() const { return m_priceCurrency; }
    void setPriceCurrency(const QString& currency);
    [[nodiscard]] QString date() const { return m_date; }
    void setDate(const QString& date);
    [[nodiscard]] QString otherCurrency() const;
    [[nodiscard]] QString accountSymbol() const;
    [[nodiscard]] QString otherSymbol() const;
    [[nodiscard]] QString priceSymbol() const;
    [[nodiscard]] bool converts() const { return m_priceCurrency != m_accountCurrency; }
    [[nodiscard]] bool running() const { return !m_requests.isEmpty(); }
    [[nodiscard]] bool failed() const;
    [[nodiscard]] bool canSave() const { return !converts() || hasRate(); }
    [[nodiscard]] QString rateText() const;

    // An amount typed in the currency of the price, in the currency of the
    // account, as a plain number ("123.456789") for InvestmentsController.
    // The text as it is when there is no conversion or no text, and "" when
    // the text is not a number or the rate is missing.
    Q_INVOKABLE [[nodiscard]] QString inAccount(const QString& text) const;
    // The total of the operation in the currency of the account ("1 234,56 €"),
    // then in the currency of the price when it converts ("804,00 € (1 005,00 $)").
    // "" when the units or the price are missing or the rate is missing.
    Q_INVOKABLE [[nodiscard]] QString totalText(const QString& units, const QString& price, const QString& fees,
                                                bool sell) const;

signals:
    void changed();

private:
    void onDayPrice(int requestId, const Market::DayPrice& price, const QString& error);
    void requestRates();
    [[nodiscard]] bool hasRate() const;
    // `value` in the currency of the price, in the currency of the account (NaN with no rate).
    [[nodiscard]] double convert(double value) const;
    [[nodiscard]] QDate rateDate() const;

    QString m_accountCurrency = QStringLiteral("EUR");
    QString m_priceCurrency = QStringLiteral("EUR");
    QString m_date;
    QHash<int, QString> m_requests;     // request → currency
    QHash<QString, double> m_perEuro;   // currency → units for 1 EUR, on rateDate()
    QHash<QString, QDate> m_rateDays;   // currency → the day of its rate
    QStringList m_failedCurrencies;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_TRADEAMOUNTCONTROLLER_H
