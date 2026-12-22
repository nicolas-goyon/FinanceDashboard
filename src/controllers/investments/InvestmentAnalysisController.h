#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTANALYSISCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTANALYSISCONTROLLER_H

#include "models/Investment.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── InvestmentAnalysisController ──────────────────────────────────────────────
//
// Backs the three pages of the Investments sub-menu (v0.3.3):
//   - qml/pages/InvestmentPerformancePage.qml  "Portfolio vs Deposits (P&L)"
//   - qml/pages/InvestmentAllocationPage.qml   "Asset Allocation"
//   - qml/pages/InvestmentMonthlyPage.qml      "Monthly Performance"
// Each page has its own instance. Read only: the operations are entered on
// the Investments page (InvestmentsController).
//
// The filters: the account (one investment account, or all of them when they
// have the same currency), the category of the assets ("" for all, kNoCategory
// for the assets with no category) and the period in months (0: since the
// first operation). The figures come from InvestmentCalc, as on the
// Investments page.
class InvestmentAnalysisController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The investment accounts, then "All accounts" when there are 2 or more
    // with the same currency.
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    // The categories of the assets of the account, for the category filter:
    // [{ value, label }], the first one is "All categories" (value "").
    Q_PROPERTY(QVariantList categoryOptions READ categoryOptions NOTIFY changed)
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY changed)
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // "asset" or "category": the slices of the allocation.
    Q_PROPERTY(QString groupBy READ groupBy WRITE setGroupBy NOTIFY changed)
    Q_PROPERTY(bool hasAssets READ hasAssets NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)

    // ── Portfolio vs deposits ─────────────────────────────────────────────────
    // [{ label, value, sub, tone }] — tone: 1 gain, -1 loss, 0 neutral
    Q_PROPERTY(QVariantList performanceKpis READ performanceKpis NOTIFY changed)
    // One row a month, newest first: [{ monthText, valueText, investedText,
    // gainText, gainPctText, changeText, tone }]
    Q_PROPERTY(QVariantList performanceRows READ performanceRows NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double gainMin READ gainMin NOTIFY changed)
    Q_PROPERTY(double gainMax READ gainMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

    // The money of each month: one bar for the buys (with their fees), one for
    // what the sells gave. The months are texts "yyyy-MM-dd" (DateAxisLabel).
    Q_PROPERTY(QStringList flowMonths READ flowMonths NOTIFY changed)
    Q_PROPERTY(QVariantList monthlyBuys READ monthlyBuys NOTIFY changed)
    Q_PROPERTY(QVariantList monthlySells READ monthlySells NOTIFY changed)
    Q_PROPERTY(bool hasSells READ hasSells NOTIFY changed)
    Q_PROPERTY(double flowMax READ flowMax NOTIFY changed)
    Q_PROPERTY(QVariantList flowKpis READ flowKpis NOTIFY changed)
    // The habits of the user in the period (calc/InvestorProfile.h): the size
    // and the rhythm of the buys, what is sold, the weight of the largest line.
    Q_PROPERTY(QVariantList profileKpis READ profileKpis NOTIFY changed)

    // ── Allocation ────────────────────────────────────────────────────────────
    // [{ label, value }] for the donut, largest first
    Q_PROPERTY(QVariantList allocationSlices READ allocationSlices NOTIFY changed)
    // [{ name, detail, valueText, shareText, share, costText, gainText,
    //    gainPctText, tone }], largest first
    Q_PROPERTY(QVariantList allocationRows READ allocationRows NOTIFY changed)
    Q_PROPERTY(QVariantList allocationKpis READ allocationKpis NOTIFY changed)

    // ── Monthly performance ───────────────────────────────────────────────────
    Q_PROPERTY(QStringList monthLabels READ monthLabels NOTIFY changed)
    // The performance of each month, in %, oldest first (one bar a month).
    Q_PROPERTY(QVariantList monthlyPerformance READ monthlyPerformance NOTIFY changed)
    Q_PROPERTY(double perfMin READ perfMin NOTIFY changed)
    Q_PROPERTY(double perfMax READ perfMax NOTIFY changed)
    // Newest first: [{ monthText, startText, flowText, endText, gainText,
    //   perfText, tone }]
    Q_PROPERTY(QVariantList monthlyRows READ monthlyRows NOTIFY changed)
    Q_PROPERTY(QVariantList monthlyKpis READ monthlyKpis NOTIFY changed)

public:
    // The value of the category filter for the assets with no category.
    static constexpr const char* kNoCategory = "\x01none";

    explicit InvestmentAnalysisController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_accountNames; }
    [[nodiscard]] int accountIndex() const { return m_accountIndex; }
    void setAccountIndex(int index);
    [[nodiscard]] QVariantList categoryOptions() const { return m_categoryOptions; }
    [[nodiscard]] QString category() const { return m_category; }
    void setCategory(const QString& category);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] QString groupBy() const { return m_groupBy; }
    void setGroupBy(const QString& groupBy);
    [[nodiscard]] bool hasAssets() const { return !m_filtered.isEmpty(); }
    [[nodiscard]] QString currencySymbol() const { return m_currencySymbol; }

    [[nodiscard]] QVariantList performanceKpis() const { return m_performanceKpis; }
    [[nodiscard]] QVariantList performanceRows() const { return m_performanceRows; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double gainMin() const { return m_gainMin; }
    [[nodiscard]] double gainMax() const { return m_gainMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }

    [[nodiscard]] QStringList flowMonths() const { return m_flowMonths; }
    [[nodiscard]] QVariantList monthlyBuys() const { return m_monthlyBuys; }
    [[nodiscard]] QVariantList monthlySells() const { return m_monthlySells; }
    [[nodiscard]] bool hasSells() const { return m_hasSells; }
    [[nodiscard]] double flowMax() const { return m_flowMax; }
    [[nodiscard]] QVariantList flowKpis() const { return m_flowKpis; }
    [[nodiscard]] QVariantList profileKpis() const { return m_profileKpis; }

    [[nodiscard]] QVariantList allocationSlices() const { return m_allocationSlices; }
    [[nodiscard]] QVariantList allocationRows() const { return m_allocationRows; }
    [[nodiscard]] QVariantList allocationKpis() const { return m_allocationKpis; }

    [[nodiscard]] QStringList monthLabels() const { return m_monthLabels; }
    [[nodiscard]] QVariantList monthlyPerformance() const { return m_monthlyPerformance; }
    [[nodiscard]] double perfMin() const { return m_perfMin; }
    [[nodiscard]] double perfMax() const { return m_perfMax; }
    [[nodiscard]] QVariantList monthlyRows() const { return m_monthlyRows; }
    [[nodiscard]] QVariantList monthlyKpis() const { return m_monthlyKpis; }

    // The lines of the "Portfolio vs deposits" chart, one point a month.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList portfolioValues() const { return m_portfolioValues; }
    Q_INVOKABLE [[nodiscard]] QVariantList investedValues() const { return m_investedValues; }
    Q_INVOKABLE [[nodiscard]] QVariantList gainValues() const { return m_gainValues; }

    // Reads the accounts and the assets again (the page calls it when it is
    // shown).
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    static constexpr int kAllMonthsCap = 240; // "All": 20 years at most
    static constexpr int kDefaultMonths = 12;

    void loadAssets();
    void compute();
    void computePerformance(const QDate& firstMonth, const QDate& today);
    void computeFlows(const QDate& firstMonth, const QDate& today);
    void computeAllocation(const QDate& today);
    void computeMonthly(const QDate& firstMonth, const QDate& today);
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;

    QVector<int> m_accountIds;          // one per account; the last entry is -1 for "All accounts"
    QVector<QString> m_accountCurrencies;
    QStringList m_accountNames;
    int m_accountIndex = -1;
    QString m_category;
    int m_months = kDefaultMonths;
    QString m_groupBy = QStringLiteral("asset");
    QString m_currency;
    QString m_currencySymbol;

    QVector<Data::InvestmentAsset> m_assets;   // the assets of the account(s)
    QVector<Data::InvestmentAsset> m_filtered; // the assets of the category filter

    QVariantList m_categoryOptions;
    QVariantList m_performanceKpis, m_performanceRows;
    QVariantList m_timestamps, m_portfolioValues, m_investedValues, m_gainValues;
    double m_valueMax = 1, m_gainMin = -1, m_gainMax = 1;
    double m_minTimeMs = 0, m_maxTimeMs = 0;
    QStringList m_flowMonths;
    QVariantList m_monthlyBuys, m_monthlySells, m_flowKpis, m_profileKpis;
    bool m_hasSells = false;
    double m_flowMax = 1;
    QVariantList m_allocationSlices, m_allocationRows, m_allocationKpis;
    QStringList m_monthLabels;
    QVariantList m_monthlyPerformance, m_monthlyRows, m_monthlyKpis;
    double m_perfMin = -1, m_perfMax = 1;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTANALYSISCONTROLLER_H
