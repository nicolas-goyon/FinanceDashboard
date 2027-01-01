#ifndef FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H

#include "calc/Periods.h"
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
// (balances, valuations, #208). Two groups of accounts (NetWorthScope::Group):
// savings, investments.
//
// reload() reads the database again: the page calls it when it is shown.
// The points of the charts are the ends of the months of the period (the last
// one is today): this year by default, compared with the year before
// (calc/Periods.h). The yearly summary (#212) answers "how much did I add, and how
// much did it earn?".
class NetWorthController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // False when no account is in the net worth.
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    // The period of the charts and of the figures, in months; Periods::kThisYear by default, 0: all.
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // The period before, on the charts. Its name is empty when there is nothing
    // to compare with.
    Q_PROPERTY(bool compare READ compare WRITE setCompare NOTIFY changed)
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    // [{ label, value, sub, color }] — the net worth, the gains of the period,
    // then the changes: of the period, this month, this year, over 12 months
    // (each period once). `compared` of the changes (and the end of the sub of
    // the gains): the figure of the same dates of the period before, or empty.
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // [{ label, value, color, group }] — allocation donut slices (today,
    // values > 0); group: 0 savings, 1 investments
    // (Theme.groupSavings / groupInvestments)
    Q_PROPERTY(QVariantList allocation READ allocation NOTIFY changed)
    // Month labels for bar categories ("Jul 25", …)
    Q_PROPERTY(QStringList monthLabels READ monthLabels NOTIFY changed)
    // Change of the net worth in each month, oldest first
    Q_PROPERTY(QVariantList netChanges READ netChanges NOTIFY changed)
    // The same months of the period before; empty when `compare` is false.
    Q_PROPERTY(QVariantList comparedChanges READ comparedChanges NOTIFY changed)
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
    // The bars of the years: the money added, and the gains and losses.
    Q_PROPERTY(QVariantList yearAdded READ yearAdded NOTIFY changed)
    Q_PROPERTY(QVariantList yearGains READ yearGains NOTIFY changed)
    // One card for each account of the net worth (Orbite overview), in the
    // order of the groups: [{ accountId, name, type, group, balanceText,
    // changeText, changeColor, points }], in the currency of the account.
    // changeText: the change of the period; points: the value at the end of each of the months shown
    // (the last one today), for the small line of the card.
    Q_PROPERTY(QVariantList accountCards READ accountCards NOTIFY changed)
    // What the page says about the accounts in another currency: { text,
    // warning } (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)

public:
    explicit NetWorthController(QObject* parent = nullptr);

    [[nodiscard]] bool hasData() const { return m_hasData; }
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] bool compare() const { return m_compare; }
    void setCompare(bool compare);
    [[nodiscard]] QString comparedText() const { return m_comparedText; }
    [[nodiscard]] QVariantList comparedChanges() const { return m_comparedChanges; }
    [[nodiscard]] QVariantList kpis()       const { return m_kpis; }
    [[nodiscard]] QVariantList allocation() const { return m_allocation; }
    [[nodiscard]] QStringList  monthLabels() const { return m_monthLabels; }
    [[nodiscard]] QVariantList netChanges() const { return m_netChanges; }
    [[nodiscard]] double minTotal()  const { return m_minTotal; }
    [[nodiscard]] double maxTotal()  const { return m_maxTotal; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QStringList yearLabels() const { return m_yearLabels; }
    [[nodiscard]] QVariantList yearRows() const { return m_yearRows; }
    [[nodiscard]] QVariantList yearAdded() const { return m_yearAdded; }
    [[nodiscard]] QVariantList yearGains() const { return m_yearGains; }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList accountCards() const { return m_accountCards; }

    // Stacked area boundaries (cumulative, bottom → top: savings,
    // investments).
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps()       const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList savingsBound()     const { return m_savingsBound; }
    Q_INVOKABLE [[nodiscard]] QVariantList investmentsBound() const { return m_investmentsBound; }

    // The net worth of the period before, at its place on the axis:
    // [{ t, realT, value }]. Empty when `compare` is false.
    Q_INVOKABLE [[nodiscard]] QVariantList comparedPoints() const { return m_comparedPoints; }

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void buildYearSummary(const QVector<NetWorthScope::ScopeAccount>& scope, const QDate& today);

    void buildKpis(const QVector<NetWorthScope::ScopeAccount>& scope, qint64 netToday, const QDate& today);

    static constexpr int kMaxMonths = 240;

    bool m_hasData = false;
    int m_months = Periods::kThisYear;
    bool m_compare = true;
    QString m_comparedText;
    QVariantList m_comparedPoints, m_comparedChanges;
    QVariantList m_kpis, m_allocation, m_netChanges;
    QVariantList m_timestamps, m_savingsBound, m_investmentsBound;
    QStringList  m_monthLabels, m_yearLabels;
    QVariantList m_yearRows, m_yearAdded, m_yearGains, m_accountCards;
    QVariantMap m_rateNote;
    double m_minTotal = 0, m_maxTotal = 0, m_minTimeMs = 0, m_maxTimeMs = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHCONTROLLER_H
