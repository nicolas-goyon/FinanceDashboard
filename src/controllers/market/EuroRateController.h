#ifndef FINANCEDASHBOARD_CONTROLLERS_MARKET_EURORATECONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_MARKET_EURORATECONTROLLER_H

#include "market/MarketTypes.h"

#include <QObject>
#include <QString>
#include <QtQml/qqml.h>

// ── EuroRateController ────────────────────────────────────────────────────────
//
// The last EUR/USD rate of the market data source, for the header of
// qml/pages/InvestmentsPage.qml. The page calls refresh() when it is shown;
// the source keeps an answer for some minutes. The request has no data of the
// user. When a request fails, the last rate stays, with its date.
class EuroRateController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // "1 EUR = 1,0842 USD"; empty before the first answer.
    Q_PROPERTY(QString rateText READ rateText NOTIFY changed)
    // The day of the rate (it can be the last working day).
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)

public:
    explicit EuroRateController(QObject* parent = nullptr);

    [[nodiscard]] QString rateText() const { return m_rateText; }
    [[nodiscard]] QString dateText() const { return m_dateText; }
    [[nodiscard]] bool failed() const { return m_failed; }
    [[nodiscard]] QString sourceName() const;

    Q_INVOKABLE void refresh();
    // The page of the rate on the source, in the browser of the user.
    Q_INVOKABLE void openPage() const;

signals:
    void changed();

private:
    void onDayPrice(int requestId, const Market::DayPrice& price, const QString& error);

    int m_requestId = 0;
    QString m_rateText;
    QString m_dateText;
    bool m_failed = false;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_MARKET_EURORATECONTROLLER_H
