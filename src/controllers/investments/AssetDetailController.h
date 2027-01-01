#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETDETAILCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETDETAILCONTROLLER_H

#include "calc/Periods.h"
#include "models/Investment.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── AssetDetailController ─────────────────────────────────────────────────────
//
// The page of one line of an investment account (qml/pages/InvestmentAssetPage.qml):
// its value, its gains, the cost of a unit, the return a year, the value of
// the line against the money invested with the buys and sells on the chart,
// its share of the account, of its category and of the portfolio, the change
// of its price over 1 month to the first buy, its operations, its prices and
// a summary. Read only: the page changes the line with InvestmentsController
// (buy, sell, edit, link, rename, removal), then calls reload().
class AssetDetailController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The line to show (investment_assets.id). -1: none.
    Q_PROPERTY(int assetId READ assetId WRITE setAssetId NOTIFY changed)
    // The period of the chart, in months; Periods::kThisYear by default. 0:
    // since the first buy.
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // The period before, on the chart. Its name is empty when there is nothing
    // to compare with.
    Q_PROPERTY(bool compare READ compare WRITE setCompare NOTIFY changed)
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    Q_PROPERTY(bool exists READ exists NOTIFY changed)

    Q_PROPERTY(int accountId READ accountId NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString accountName READ accountName NOTIFY changed)
    Q_PROPERTY(QString category READ category NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    // The link to the market data source; empty symbol: no link.
    Q_PROPERTY(QString marketSymbol READ marketSymbol NOTIFY changed)
    Q_PROPERTY(QString marketName READ marketName NOTIFY changed)
    Q_PROPERTY(QString marketCurrency READ marketCurrency NOTIFY changed)
    // "512,40 € on 19/12/2026": the last price and its day, and whether it is
    // older than a week.
    Q_PROPERTY(QString lastPriceText READ lastPriceText NOTIFY changed)
    Q_PROPERTY(bool stalePrice READ stalePrice NOTIFY changed)

    // [{ label, value, sub, tone }] (KpiGrid). The gain, the performance and the
    // realized gain are those of the period; `sub` has them since the first buy.
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // The chart: the axes, and the buys and sells [{ t, value, sell, unitsText }].
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    // The axis of the chart of the unit price: the lowest and highest price
    // or cost of a unit of the period, with a margin.
    Q_PROPERTY(double priceMin READ priceMin NOTIFY changed)
    Q_PROPERTY(double priceMax READ priceMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    Q_PROPERTY(QVariantList trades READ trades NOTIFY changed)
    // [{ label, share (0..1), shareText }]
    Q_PROPERTY(QVariantList weights READ weights NOTIFY changed)
    Q_PROPERTY(QString weightNote READ weightNote NOTIFY changed)
    // [{ label, text, tone }]: the change of the price over each span.
    Q_PROPERTY(QVariantList pricePerformance READ pricePerformance NOTIFY changed)
    // The buys and sells, newest first: [{ id, kind, kindText, dateIso,
    // dateText, unitsText, priceText, amountText, unitsField, priceField,
    // feesField }] (the *Field texts fill the edit form).
    Q_PROPERTY(QVariantList operations READ operations NOTIFY changed)
    // The prices, newest first (the last kMaxPriceRows):
    // [{ dateText, online, priceText, valueText }]
    Q_PROPERTY(QVariantList prices READ prices NOTIFY changed)
    // [{ label, value, tone }]
    Q_PROPERTY(QVariantList summary READ summary NOTIFY changed)

public:
    explicit AssetDetailController(QObject* parent = nullptr);

    [[nodiscard]] int assetId() const { return m_assetId; }
    void setAssetId(int assetId);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] bool compare() const { return m_compare; }
    void setCompare(bool compare);
    [[nodiscard]] QString comparedText() const { return m_comparedText; }
    [[nodiscard]] bool exists() const { return m_asset.id >= 0; }

    [[nodiscard]] int accountId() const { return m_asset.accountId; }
    [[nodiscard]] QString name() const { return m_asset.name; }
    [[nodiscard]] QString accountName() const { return m_accountName; }
    [[nodiscard]] QString category() const { return m_asset.category; }
    [[nodiscard]] QString currencySymbol() const;
    [[nodiscard]] QString marketSymbol() const { return m_asset.market.symbol; }
    [[nodiscard]] QString marketName() const { return m_asset.market.name; }
    [[nodiscard]] QString marketCurrency() const { return m_asset.market.currency; }
    [[nodiscard]] QString lastPriceText() const { return m_lastPriceText; }
    [[nodiscard]] bool stalePrice() const { return m_stalePrice; }

    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double priceMin() const { return m_priceMin; }
    [[nodiscard]] double priceMax() const { return m_priceMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QVariantList trades() const { return m_trades; }
    [[nodiscard]] QVariantList weights() const { return m_weights; }
    [[nodiscard]] QString weightNote() const { return m_weightNote; }
    [[nodiscard]] QVariantList pricePerformance() const { return m_pricePerformance; }
    [[nodiscard]] QVariantList operations() const { return m_operations; }
    [[nodiscard]] QVariantList prices() const { return m_prices; }
    [[nodiscard]] QVariantList summary() const { return m_summary; }

    // The points of the chart (one a week, and today).
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList values() const { return m_values; }
    Q_INVOKABLE [[nodiscard]] QVariantList investedValues() const { return m_invested; }
    // The price of a unit at each point (0 before the first price), and the
    // average cost of a unit held (0 with no unit).
    Q_INVOKABLE [[nodiscard]] QVariantList unitPrices() const { return m_unitPrices; }
    Q_INVOKABLE [[nodiscard]] QVariantList averageCosts() const { return m_averageCosts; }

    // The period before, at its place on the axis: [{ t, realT, value, price }].
    Q_INVOKABLE [[nodiscard]] QVariantList comparedPoints() const { return m_comparedPoints; }

    // Reads the line and the other lines of the portfolio again.
    Q_INVOKABLE void reload();

    static constexpr int kMaxPriceRows = 30;

signals:
    void changed();

private:
    void compute();
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;

    int m_assetId = -1;
    int m_months = Periods::kThisYear;
    bool m_compare = true;
    QString m_comparedText;
    QVariantList m_comparedPoints;

    Data::InvestmentAsset m_asset;
    QString m_accountName;
    QString m_currency;
    // The lines of the account of the asset, and of every investment account
    // in the same currency (the portfolio).
    QVector<Data::InvestmentAsset> m_accountAssets;
    QVector<Data::InvestmentAsset> m_portfolioAssets;

    QString m_lastPriceText;
    bool m_stalePrice = false;
    QVariantList m_kpis;
    QVariantList m_timestamps;
    QVariantList m_values;
    QVariantList m_invested;
    QVariantList m_unitPrices;
    QVariantList m_averageCosts;
    double m_valueMax = 1;
    double m_priceMin = 0;
    double m_priceMax = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 0;
    QVariantList m_trades;
    QVariantList m_weights;
    QString m_weightNote;
    QVariantList m_pricePerformance;
    QVariantList m_operations;
    QVariantList m_prices;
    QVariantList m_summary;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETDETAILCONTROLLER_H
