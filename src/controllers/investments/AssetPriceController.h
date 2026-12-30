#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPRICECONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPRICECONTROLLER_H

#include "calc/Periods.h"
#include "market/MarketTypes.h"
#include "models/Investment.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

// ── AssetPriceController ──────────────────────────────────────────────────────
//
// The price of one unit of an investment asset over a period, with nothing of
// what the user holds: the "Price only" mode of the chart of a line
// (qml/pages/InvestmentAssetPage.qml).
//
// A linked asset: the prices come from the market data source for the whole
// period, also before the first buy, in the currency of the account (the rate
// of each day). They are not saved: OnlineHistoryController saves only the
// prices since the first operation, which the value of the line needs.
// An asset with no link, or a source that does not answer: the prices that the
// app has. `note` says it.
class AssetPriceController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // investment_assets.id. -1: none.
    Q_PROPERTY(int assetId READ assetId WRITE setAssetId NOTIFY changed)
    // The period in months; Periods::kThisYear by default. 0: since the first buy.
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // Shows the period before: comparedPoints.
    Q_PROPERTY(bool compare READ compare WRITE setCompare NOTIFY changed)
    // Nothing is read while it is false.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)

    // [{ t, price }], oldest first, kMaxPoints + 1 at most.
    Q_PROPERTY(QVariantList points READ points NOTIFY changed)
    // The prices of the period before, at their place on the axis: [{ t, realT,
    // price }]. Empty when there is none, or when `compare` is false.
    Q_PROPERTY(QVariantList comparedPoints READ comparedPoints NOTIFY changed)
    // The name of the period before, and its change ("2025, same dates: +8,1 %");
    // empty when there is none.
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    Q_PROPERTY(QString comparedChangeText READ comparedChangeText NOTIFY changed)
    // The axes: always max > min.
    Q_PROPERTY(double priceMin READ priceMin NOTIFY changed)
    Q_PROPERTY(double priceMax READ priceMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    // The change from the first point to the last one ("+12,3 %"), empty with
    // less than two points. Tone: 1 up, -1 down, 0 the same.
    Q_PROPERTY(QString changeText READ changeText NOTIFY changed)
    Q_PROPERTY(int changeTone READ changeTone NOTIFY changed)
    // Why the prices are not those of the source; empty when they are.
    Q_PROPERTY(QString note READ note NOTIFY changed)

public:
    explicit AssetPriceController(QObject* parent = nullptr);

    [[nodiscard]] int assetId() const { return m_assetId; }
    void setAssetId(int assetId);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] bool compare() const { return m_compare; }
    void setCompare(bool compare);
    [[nodiscard]] QVariantList comparedPoints() const { return m_comparedPoints; }
    [[nodiscard]] QString comparedText() const { return m_comparedText; }
    [[nodiscard]] QString comparedChangeText() const { return m_comparedChangeText; }
    [[nodiscard]] bool active() const { return m_active; }
    void setActive(bool active);
    [[nodiscard]] bool running() const { return m_priceRequest != 0 || !m_rateRequests.isEmpty(); }

    [[nodiscard]] QVariantList points() const { return m_points; }
    [[nodiscard]] double priceMin() const { return m_priceMin; }
    [[nodiscard]] double priceMax() const { return m_priceMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QString changeText() const { return m_changeText; }
    [[nodiscard]] int changeTone() const { return m_changeTone; }
    [[nodiscard]] QString note() const { return m_note; }

    // Reads the asset and its prices again. The points stay until the answer.
    Q_INVOKABLE void refresh();

    // A chart of 10 years does not need each day: one point out of n.
    static constexpr int kMaxPoints = 260;

signals:
    void changed();

private:
    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    // The prices of the source, in the currency of the account.
    void showOnlinePrices();
    // The prices that the app has, with the reason.
    void showSavedPrices(const QString& note);
    // `prices` of the period, and `earlier` of the period before: oldest first.
    void show(const QVector<Data::DatedPrice>& prices, const QVector<Data::DatedPrice>& earlier = {});
    // The first day of the period before; not valid for the whole history.
    [[nodiscard]] QDate comparedStart() const;

    int m_assetId = -1;
    int m_months = Periods::kThisYear;
    bool m_compare = true;
    QVariantList m_comparedPoints;
    QString m_comparedText;
    QString m_comparedChangeText;
    bool m_active = false;

    Data::InvestmentAsset m_asset;
    QString m_currency; // of the account
    QDate m_start;

    int m_priceRequest = 0;
    QHash<int, QString> m_rateRequests; // request → currency
    Market::DayPrices m_source;
    QHash<QString, Market::DayPrices> m_rates; // by currency

    QVariantList m_points;
    double m_priceMin = 0;
    double m_priceMax = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 1;
    QString m_changeText;
    int m_changeTone = 0;
    QString m_note;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPRICECONTROLLER_H
