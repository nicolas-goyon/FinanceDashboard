#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ONLINEHISTORYCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ONLINEHISTORYCONTROLLER_H

#include "market/MarketTypes.h"
#include "models/Investment.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

// ── OnlineHistoryController ──────────────────────────────────────────────────
//
// Reads the daily prices of the linked investment assets (every account) since
// their first operation, converts them to the currency of the account with the
// exchange rate of each day, and saves them (Database::setAssetOnlinePrices()).
// InvestmentCalc then uses them for the value of the assets.
//
// refresh() reads the whole history again: a source can change its past prices
// (a split). A failure keeps the prices saved before.
//
// The prices of an asset are not used when a buy or a sell is far from the
// online price of its day (InvestmentCalc::farFromOnline()): `warnings` says it.
class OnlineHistoryController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool running READ running NOTIFY changed)
    // One text for each asset whose online prices are not used, or that the
    // source did not give.
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY changed)
    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)

public:
    explicit OnlineHistoryController(QObject* parent = nullptr);

    [[nodiscard]] bool running() const { return !m_priceRequests.isEmpty() || !m_rateRequests.isEmpty(); }
    [[nodiscard]] QStringList warnings() const { return m_warnings; }
    [[nodiscard]] QString sourceName() const;

    // Starts again when a refresh is running.
    Q_INVOKABLE void refresh();

signals:
    void changed();
    // The saved prices changed: read the assets again.
    void updated();

private:
    struct LinkedAsset {
        Data::InvestmentAsset asset;
        QString currency; // of the account
        QDate from;
    };

    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    // The rates that the prices need, then finish().
    void requestRates();
    void finish();
    // Saves the prices of one asset; true when they changed.
    bool save(const LinkedAsset& linked);

    QVector<LinkedAsset> m_assets;
    QHash<int, QString> m_priceRequests; // request → code
    QHash<int, QString> m_rateRequests;  // request → currency
    QHash<QString, Market::DayPrices> m_prices; // by code
    QHash<QString, QString> m_errors;           // by code
    QHash<QString, Market::DayPrices> m_rates;  // by currency
    QStringList m_warnings;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ONLINEHISTORYCONTROLLER_H
