#ifndef FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H

#include "controllers/common/NetWorthScope.h"

#include <QDate>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqml.h>

// ── NetWorthController ───────────────────────────────────────────────────────
//
// Backs qml/pages/OverviewPage.qml (#209): "how am I doing overall?", from
// the accounts of the net worth (#206). The values come from NetWorthCalc
// (balances, valuations, #208); the savings leave out the internal transfers
// (#207). Three groups of accounts (NetWorthScope::Group): day-to-day,
// savings, investments.
//
// reload() reads the database again: the page calls it when it is shown.
// The 12 points of the charts are the ends of the last 12 months (the last
// one is today). The yearly summary (#212) answers "how much did I save
// this year?" and "how did my net worth change since last year?".
class NetWorthController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // False when no account is in the net worth.
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    // [{ label, value, sub, color }] — 4 KPI cards
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // [{ label, value, color, group }] — allocation donut slices (today,
    // values > 0); group: 0 day-to-day, 1 savings, 2 investments
    // (Theme.groupDayToDay / groupSavings / groupInvestments)
    Q_PROPERTY(QVariantList allocation READ allocation NOTIFY changed)
    // Month labels for bar categories ("Jul 25", …)
    Q_PROPERTY(QStringList monthLabels READ monthLabels NOTIFY changed)
    // Monthly change of the net worth, split into two bar sets
    Q_PROPERTY(QVariantList netGains  READ netGains  NOTIFY changed)
    Q_PROPERTY(QVariantList netLosses READ netLosses NOTIFY changed)
    Q_PROPERTY(double netChangeMax READ netChangeMax NOTIFY changed)
    Q_PROPERTY(double netChangeMin READ netChangeMin NOTIFY changed)
    // Stacked area axes
    Q_PROPERTY(double minTotal  READ minTotal  NOTIFY changed)
    Q_PROPERTY(double maxTotal  READ maxTotal  NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    // Yearly summary (#212): this year (to date) and the 2 years before.
    // yearLabels: ["2024", "2025", "2026 (to date)"];
    // yearRows: [{ label, values: [text, text, text], colors: [c, c, c] }]
    Q_PROPERTY(QStringList yearLabels READ yearLabels NOTIFY changed)
    Q_PROPERTY(QVariantList yearRows READ yearRows NOTIFY changed)
    // One card for each account of the net worth (Orbite overview), in the
    // order of the groups: [{ name, type, group, balanceText, changeText,
    // changeColor, points }], in the currency of the account. changeText: the change since the end of last
    // month; points: the value at the end of each of the 12 months shown
    // (the last one today), for the small line of the card.
    Q_PROPERTY(QVariantList accountCards READ accountCards NOTIFY changed)
    // What the page says about the accounts in another currency: { text,
    // warning } (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)
    // Spending by category, this year (to date) against the same days of last
    // year (1 January to today's date), and the names of the two columns:
    // [{ category, thisYearText, lastYearText, diffText, diffColor }],
    // the most spending first
    Q_PROPERTY(QVariantList categoryComparison READ categoryComparison NOTIFY changed)
    Q_PROPERTY(QString lastYearLabel READ lastYearLabel NOTIFY changed)
    Q_PROPERTY(QString thisYearLabel READ thisYearLabel NOTIFY changed)

public:
    explicit NetWorthController(QObject* parent = nullptr);

    [[nodiscard]] bool hasData() const { return m_hasData; }
    [[nodiscard]] QVariantList kpis()       const { return m_kpis; }
    [[nodiscard]] QVariantList allocation() const { return m_allocation; }
    [[nodiscard]] QStringList  monthLabels() const { return m_monthLabels; }
    [[nodiscard]] QVariantList netGains()   const { return m_netGains; }
    [[nodiscard]] QVariantList netLosses()  const { return m_netLosses; }
    [[nodiscard]] double netChangeMax() const { return m_netChangeMax; }
    [[nodiscard]] double netChangeMin() const { return m_netChangeMin; }
    [[nodiscard]] double minTotal()  const { return m_minTotal; }
    [[nodiscard]] double maxTotal()  const { return m_maxTotal; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QStringList yearLabels() const { return m_yearLabels; }
    [[nodiscard]] QVariantList yearRows() const { return m_yearRows; }
    [[nodiscard]] QVariantList categoryComparison() const { return m_categoryComparison; }
    [[nodiscard]] QString lastYearLabel() const { return m_lastYearLabel; }
    [[nodiscard]] QString thisYearLabel() const { return m_thisYearLabel; }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList accountCards() const { return m_accountCards; }

    // Stacked area boundaries (cumulative, bottom → top: day-to-day,
    // savings, investments).
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps()       const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList dayToDayBound()    const { return m_dayToDayBound; }
    Q_INVOKABLE [[nodiscard]] QVariantList savingsBound()     const { return m_savingsBound; }
    Q_INVOKABLE [[nodiscard]] QVariantList investmentsBound() const { return m_investmentsBound; }

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void buildYearSummary(const QVector<NetWorthScope::ScopeAccount>& scope, const QDate& today);

    bool m_hasData = false;
    QVariantList m_kpis, m_allocation, m_netGains, m_netLosses;
    QVariantList m_timestamps, m_dayToDayBound, m_savingsBound, m_investmentsBound;
    QStringList  m_monthLabels, m_yearLabels;
    QString m_lastYearLabel, m_thisYearLabel;
    QVariantMap m_rateNote;
    QVariantList m_yearRows, m_categoryComparison, m_accountCards;
    double m_minTotal = 0, m_maxTotal = 0, m_minTimeMs = 0, m_maxTimeMs = 0;
    double m_netChangeMax = 0, m_netChangeMin = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H
