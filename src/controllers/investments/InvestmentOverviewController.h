#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTOVERVIEWCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTOVERVIEWCONTROLLER_H

#include "calc/Periods.h"
#include "models/Investment.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── InvestmentOverviewController ─────────────────────────────────────────────
//
// Backs qml/pages/InvestmentOverviewPage.qml, the "Overview" tab of the
// Investments section (Orbite redesign, v0.3.3). Read only: the operations
// are entered on the My positions and Update tabs (InvestmentsController).
//
// The scope: all the investment accounts (when they have one currency), or
// one of them. The period (`days`, or `months` when `days` is 0; months 0:
// since the first operation, Periods::kThisYear by default) is for the chart and the gain of the period. The
// chart has one point a day (kMaxPoints at most: a longer period takes one
// point every few days). A day with no price keeps the last price before it.
// The figures come from InvestmentCalc.
class InvestmentOverviewController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // "All accounts" first when there are 2 or more with one currency, then
    // each investment account.
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    // One account by its id (accounts.id), for Account Details: accountIndex
    // then does not count. -1: accountIndex counts.
    Q_PROPERTY(int accountId READ accountId WRITE setAccountId NOTIFY changed)
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // A short period in days (1 week, 1 month, 3 months); 0: `months` counts.
    Q_PROPERTY(int days READ days WRITE setDays NOTIFY changed)
    // The period shown has kShortSpan days or less: the axis shows the days, and
    // starts near the lowest value.
    Q_PROPERTY(bool shortPeriod READ shortPeriod NOTIFY changed)
    // The period before (calc/Periods.h), on the chart: comparedPoints(). Its
    // name is empty when there is nothing to compare with. The figure of the
    // period in `kpis` has its comparison in both cases.
    Q_PROPERTY(bool compare READ compare WRITE setCompare NOTIFY changed)
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    Q_PROPERTY(bool hasAssets READ hasAssets NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)

    // [{ label, value, sub, tone }]: value, invested, gain, gain of the
    // period, return a year. tone: 1 gain, -1 loss, 0 neutral.
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // The date of the newest price, and how many assets held have a price
    // older than kStalePriceDays.
    Q_PROPERTY(QString priceDateText READ priceDateText NOTIFY changed)
    Q_PROPERTY(int stalePrices READ stalePrices NOTIFY changed)

    // The chart: one stacked layer an account (all accounts) or one layer,
    // kMaxLayers at most (the last one then holds the other accounts).
    // [{ name, upper: [values] }], `upper` is the top of the layer (the sum of
    // this layer and the layers under it), one value a point of timestamps().
    Q_PROPERTY(QVariantList layers READ layers NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    // 0, but a short period (`shortPeriod`) starts the axis near its lowest value,
    // so that the change of a few days shows.
    Q_PROPERTY(double valueMin READ valueMin NOTIFY changed)
    // The axis of the gain chart (gainValues()): 0 is always in it, but for a
    // short period (`shortPeriod`), which shows only the range of its values.
    Q_PROPERTY(double gainMin READ gainMin NOTIFY changed)
    Q_PROPERTY(double gainMax READ gainMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

    // Where the gain comes from: [{ name, gain, gainText, tone }], one row an
    // asset held, by unrealized gain, largest first. realizedText: the
    // gains of the sells.
    Q_PROPERTY(QVariantList contributions READ contributions NOTIFY changed)
    Q_PROPERTY(double contributionMax READ contributionMax NOTIFY changed)
    Q_PROPERTY(QString realizedText READ realizedText NOTIFY changed)

    // The assets held, for the composition (the page groups them):
    // [{ name, account, category, value, invested, valueText, quantityText,
    // priceText, gainText, gainPercentText, tone, shareText }]
    Q_PROPERTY(QVariantList holdings READ holdings NOTIFY changed)

    // The performance of the last 12 months, without the new money:
    // monthLabels (oldest first) and [{ name, values: [%], yearText, tone }],
    // the whole scope first, then each account (all accounts).
    Q_PROPERTY(QStringList monthLabels READ monthLabels NOTIFY changed)
    Q_PROPERTY(QVariantList monthlyRows READ monthlyRows NOTIFY changed)

    // One row an account of the scope: [{ name, valueText, investedText,
    // gainText, tone, shareText, priceDateText }]
    Q_PROPERTY(QVariantList accountRows READ accountRows NOTIFY changed)

    // The last buys and sells of the scope, newest first, kMaxTrades at most:
    // [{ dateText, kindText, name, quantityText, amountText }]. The amount has
    // the fees.
    Q_PROPERTY(QVariantList trades READ trades NOTIFY changed)

public:
    static constexpr int kStalePriceDays = 7;
    static constexpr int kShortSpan = 92;
    // The layers of the chart (the page has this many area series).
    static constexpr int kMaxLayers = 3;
    static constexpr int kMaxTrades = 10;

    explicit InvestmentOverviewController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_accountNames; }
    [[nodiscard]] int accountIndex() const { return m_accountIndex; }
    void setAccountIndex(int index);
    [[nodiscard]] int accountId() const { return m_accountId; }
    void setAccountId(int accountId);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] int days() const { return m_days; }
    void setDays(int days);
    [[nodiscard]] bool shortPeriod() const { return m_shortPeriod; }
    [[nodiscard]] bool compare() const { return m_compare; }
    void setCompare(bool compare);
    [[nodiscard]] QString comparedText() const { return m_comparedText; }
    [[nodiscard]] bool hasAssets() const;
    [[nodiscard]] QString currencySymbol() const { return m_currencySymbol; }
    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] QString priceDateText() const { return m_priceDateText; }
    [[nodiscard]] int stalePrices() const { return m_stalePrices; }
    [[nodiscard]] QVariantList layers() const { return m_layers; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double valueMin() const { return m_valueMin; }
    [[nodiscard]] double gainMin() const { return m_gainMin; }
    [[nodiscard]] double gainMax() const { return m_gainMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QVariantList contributions() const { return m_contributions; }
    [[nodiscard]] double contributionMax() const { return m_contributionMax; }
    [[nodiscard]] QString realizedText() const { return m_realizedText; }
    [[nodiscard]] QVariantList holdings() const { return m_holdings; }
    [[nodiscard]] QStringList monthLabels() const { return m_monthLabels; }
    [[nodiscard]] QVariantList monthlyRows() const { return m_monthlyRows; }
    [[nodiscard]] QVariantList accountRows() const { return m_accountRows; }
    [[nodiscard]] QVariantList trades() const { return m_trades; }

    // The points of the chart (ms since the epoch), the money invested at each
    // point, and the total gain at each point (value − money invested, with the
    // units already sold).
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList investedValues() const { return m_investedValues; }
    Q_INVOKABLE [[nodiscard]] QVariantList gainValues() const { return m_gainValues; }
    // The period before, at its place on the axis: [{ t, realT, value, gain }].
    // realT is the real day. Empty when `compare` is false.
    Q_INVOKABLE [[nodiscard]] QVariantList comparedPoints() const { return m_comparedPoints; }

    // Reads the accounts and the assets again (the page calls it when it is
    // shown).
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    static constexpr int kAllMonthsCap = 240;
    static constexpr int kDefaultMonths = 12;
    static constexpr int kMaxDays = 366;
    // The points of the chart: one a day up to about three years.
    static constexpr int kMaxPoints = 1100;

    struct Account {
        int id = -1;
        QString name;
        QString currency;
        QVector<Data::InvestmentAsset> assets;
    };

    void compute();
    void computeTrades(const QVector<Data::InvestmentAsset>& assets);
    [[nodiscard]] QVector<const Account*> scope() const;
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;

    QVector<Account> m_accounts;
    bool m_hasAll = false;
    int m_accountIndex = 0;
    int m_accountId = -1;
    int m_months = Periods::kThisYear;
    int m_days = 0;
    bool m_shortPeriod = false;
    bool m_compare = true;
    QString m_comparedText;
    QVariantList m_comparedPoints;
    QString m_currency;
    QString m_currencySymbol;

    QStringList m_accountNames;
    QVariantList m_kpis;
    QString m_priceDateText;
    int m_stalePrices = 0;
    QVariantList m_layers;
    QVariantList m_timestamps;
    QVariantList m_investedValues;
    QVariantList m_gainValues;
    double m_valueMax = 1;
    double m_valueMin = 0;
    double m_gainMin = 0;
    double m_gainMax = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 0;
    QVariantList m_contributions;
    double m_contributionMax = 0;
    QString m_realizedText;
    QVariantList m_holdings;
    QStringList m_monthLabels;
    QVariantList m_monthlyRows;
    QVariantList m_accountRows;
    QVariantList m_trades;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTOVERVIEWCONTROLLER_H
