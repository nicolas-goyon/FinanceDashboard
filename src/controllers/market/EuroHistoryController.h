#ifndef FINANCEDASHBOARD_CONTROLLERS_MARKET_EUROHISTORYCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_MARKET_EUROHISTORYCONTROLLER_H

#include "market/MarketTypes.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── EuroHistoryController ─────────────────────────────────────────────────────
//
// The EUR/USD rate of each day of a period, for the small chart of the
// Investments overview (qml/pages/InvestmentOverviewPage.qml). One point a
// day, no point on the weekend, and today is the rate of the moment. The page
// sets `days` and calls refresh() when it is shown. The source keeps an
// answer for some minutes, so a change of the period costs little. The
// request has no data of the user (ARCHITECTURE.MD § Network rule).
class EuroHistoryController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The length of the period, in days (7 or more).
    Q_PROPERTY(int days READ days WRITE setDays NOTIFY daysChanged)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    // "1 EUR = 1,0842 USD", the last rate, and its day.
    Q_PROPERTY(QString lastText READ lastText NOTIFY changed)
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    // "+1,4 %": the change over the period. tone: 1 up, -1 down, 0 flat.
    Q_PROPERTY(QString changeText READ changeText NOTIFY changed)
    Q_PROPERTY(int changeTone READ changeTone NOTIFY changed)
    // "1,0612 – 1,0893": the lowest and the highest rate of the period.
    Q_PROPERTY(QString rangeText READ rangeText NOTIFY changed)
    // The axes of the chart.
    Q_PROPERTY(double minValue READ minValue NOTIFY changed)
    Q_PROPERTY(double maxValue READ maxValue NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)

public:
    explicit EuroHistoryController(QObject* parent = nullptr);

    [[nodiscard]] int days() const { return m_days; }
    void setDays(int days);
    [[nodiscard]] bool running() const { return m_requestId != 0; }
    [[nodiscard]] bool failed() const { return m_failed; }
    [[nodiscard]] bool hasData() const { return !m_prices.isEmpty(); }
    [[nodiscard]] QString lastText() const;
    [[nodiscard]] QString dateText() const;
    [[nodiscard]] QString changeText() const;
    [[nodiscard]] int changeTone() const;
    [[nodiscard]] QString rangeText() const;
    [[nodiscard]] double minValue() const { return m_minValue; }
    [[nodiscard]] double maxValue() const { return m_maxValue; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QString sourceName() const;

    // The points of the chart: the time of each day (ms) and its rate.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const;
    Q_INVOKABLE [[nodiscard]] QVariantList values() const;

    Q_INVOKABLE void refresh();
    // The page of the rate on the source, in the browser of the user.
    Q_INVOKABLE void openPage() const;

    // The prices from `from` on, with a value (the source sends some days
    // before `from`). Public for market_test.
    [[nodiscard]] static QVector<Data::DatedPrice> pricesFrom(const QVector<Data::DatedPrice>& prices,
                                                              const QDate& from);

signals:
    void daysChanged();
    void changed();

private:
    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    void setPrices(const QVector<Data::DatedPrice>& prices);

    int m_days = 7;
    int m_requestId = 0;
    QDate m_from;
    bool m_failed = false;
    QVector<Data::DatedPrice> m_prices;
    double m_minValue = 0;
    double m_maxValue = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_MARKET_EUROHISTORYCONTROLLER_H
