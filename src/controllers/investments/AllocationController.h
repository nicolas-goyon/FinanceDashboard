#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ALLOCATIONCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ALLOCATIONCONTROLLER_H

#include "calc/Allocation.h"
#include "calc/Periods.h"
#include "market/MarketTypes.h"

#include <QHash>
#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── AllocationController ──────────────────────────────────────────────────────
//
// Backs qml/pages/InvestmentAllocationPage.qml ("Asset Allocation"): how the
// value of the lines is shared today by type, region, sector and currency, how
// concentrated it is, and what a move of the euro changes. Read only: the
// region, the sector and the risk currency of a line are entered with
// AssetProfileController. The figures come from calc/Allocation.h.
//
// The euro rates of the last year come from the market data source, for the
// currencies of the lines only. changed() is for the figures of the lines,
// and fxChanged() for the part "If the euro moves".
class AllocationController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The investment accounts, then "All accounts" when there are 2 or more
    // with the same currency (the first choice then).
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    Q_PROPERTY(bool hasLines READ hasLines NOTIFY changed)

    // [{ label, value, sub, tone, info, method }] (KpiGrid)
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // One entry a line, largest first: [{ name, category, region, sector, risk,
    // quote (the keys of the groups), typeText, regionText, sectorText, share
    // (0..1), shareText, valueText, costText, gainText, gainPctText, tone,
    // typeIndex }]. typeIndex: the place of the type among the types of every
    // account, for a colour that does not follow the filters. -1: no type.
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    // [{ label, typeIndex }]: the types of the lines.
    Q_PROPERTY(QVariantList types READ types NOTIFY changed)
    // [{ key, label, count, countShare, countText, share, shareText, valueText,
    // gainPctText, tone }] (Allocation::groups(); shares 0..1)
    Q_PROPERTY(QVariantList typeGroups READ typeGroups NOTIFY changed)
    Q_PROPERTY(QVariantList regionGroups READ regionGroups NOTIFY changed)
    Q_PROPERTY(QVariantList sectorGroups READ sectorGroups NOTIFY changed)
    Q_PROPERTY(QVariantList riskGroups READ riskGroups NOTIFY changed)
    Q_PROPERTY(QVariantList quoteGroups READ quoteGroups NOTIFY changed)
    // The lines with no region, no sector or no risk currency.
    Q_PROPERTY(int unclassifiedCount READ unclassifiedCount NOTIFY changed)

    // ── If the euro moves ─────────────────────────────────────────────────────
    // The accounts are in euros. Else this part has no meaning, and is hidden.
    Q_PROPERTY(bool inEuros READ inEuros NOTIFY changed)
    Q_PROPERTY(bool hasExposure READ hasExposure NOTIFY fxChanged)
    // The move of the euro to test, in % (1 to kMaxMove).
    Q_PROPERTY(int movePercent READ movePercent WRITE setMovePercent NOTIFY fxChanged)
    // The period of the move that already happened, in days, or
    // Periods::kThisYear (the default).
    Q_PROPERTY(int fxDays READ fxDays WRITE setFxDays NOTIFY fxChanged)
    Q_PROPERTY(QVariantList fxKpis READ fxKpis NOTIFY fxChanged)
    // One a currency, the largest value first: [{ currency, linesText,
    // valueText, upText, upTone, downText, downTone, changeText, pastText,
    // pastTone }]
    Q_PROPERTY(QVariantList fxRows READ fxRows NOTIFY fxChanged)
    // The move of the euro over the period before, then what the figures leave out.
    Q_PROPERTY(QStringList fxNotes READ fxNotes NOTIFY fxChanged)
    // The chart of the euro, the first kMaxSeries currencies of fxRows with a
    // rate: [{ label, rateText, changeText }]. The start of the period is 100.
    Q_PROPERTY(QVariantList fxSeries READ fxSeries NOTIFY fxChanged)
    Q_PROPERTY(double fxMin READ fxMin NOTIFY fxChanged)
    Q_PROPERTY(double fxMax READ fxMax NOTIFY fxChanged)
    Q_PROPERTY(double fxMinTimeMs READ fxMinTimeMs NOTIFY fxChanged)
    Q_PROPERTY(double fxMaxTimeMs READ fxMaxTimeMs NOTIFY fxChanged)
    Q_PROPERTY(QString fxDatesText READ fxDatesText NOTIFY fxChanged)
    Q_PROPERTY(bool fxRunning READ fxRunning NOTIFY fxChanged)

public:
    static constexpr int kMaxMove = 25;
    static constexpr int kMaxSeries = 4;

    explicit AllocationController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_accountNames; }
    [[nodiscard]] int accountIndex() const { return m_accountIndex; }
    void setAccountIndex(int index);
    [[nodiscard]] bool hasLines() const { return !m_lines.isEmpty(); }

    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] QVariantList rows() const { return m_rows; }
    [[nodiscard]] QVariantList types() const { return m_types; }
    [[nodiscard]] QVariantList typeGroups() const { return m_typeGroups; }
    [[nodiscard]] QVariantList regionGroups() const { return m_regionGroups; }
    [[nodiscard]] QVariantList sectorGroups() const { return m_sectorGroups; }
    [[nodiscard]] QVariantList riskGroups() const { return m_riskGroups; }
    [[nodiscard]] QVariantList quoteGroups() const { return m_quoteGroups; }
    [[nodiscard]] int unclassifiedCount() const { return m_unclassified; }

    [[nodiscard]] bool inEuros() const;
    [[nodiscard]] bool hasExposure() const { return !m_fxRows.isEmpty(); }
    [[nodiscard]] int movePercent() const { return m_movePercent; }
    void setMovePercent(int percent);
    [[nodiscard]] int fxDays() const { return m_fxDays; }
    void setFxDays(int days);
    // "2025, same dates": the name of the period before.
    [[nodiscard]] QString fxComparedText() const;
    [[nodiscard]] QVariantList fxKpis() const { return m_fxKpis; }
    [[nodiscard]] QVariantList fxRows() const { return m_fxRows; }
    [[nodiscard]] QStringList fxNotes() const { return m_fxNotes; }
    [[nodiscard]] QVariantList fxSeries() const { return m_fxSeries; }
    [[nodiscard]] double fxMin() const { return m_fxMin; }
    [[nodiscard]] double fxMax() const { return m_fxMax; }
    [[nodiscard]] double fxMinTimeMs() const { return m_fxMinTimeMs; }
    [[nodiscard]] double fxMaxTimeMs() const { return m_fxMaxTimeMs; }
    [[nodiscard]] QString fxDatesText() const { return m_fxDatesText; }
    [[nodiscard]] bool fxRunning() const { return !m_rateRequests.isEmpty(); }

    // The points of a line of the chart: [{ t, index, rate }].
    Q_INVOKABLE [[nodiscard]] QVariantList fxPoints(int series) const;

    // Reads the accounts and the assets again (the page calls it when it is
    // shown).
    Q_INVOKABLE void reload();
    // Reads the euro rates of the currencies of the lines.
    Q_INVOKABLE void refreshRates();

signals:
    void changed();
    void fxChanged();

private:
    void loadTypes();
    void loadLines();
    void compute();
    void computeFx();
    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    [[nodiscard]] QVariantList groupRows(Allocation::Dimension dimension) const;
    [[nodiscard]] QStringList notes() const;
    [[nodiscard]] QString money(double cents, bool plus = false, bool whole = false) const;
    // The rates of `currency` in the period of the chart, oldest first.
    [[nodiscard]] QVector<Data::DatedPrice> periodRates(const QString& currency) const;
    [[nodiscard]] QVector<Data::DatedPrice> ratesBetween(const QString& currency, const QDate& from, const QDate& to) const;
    // The day before the period; and the day of the period before for `day`.
    [[nodiscard]] QDate fxStart() const;
    [[nodiscard]] QDate fxBefore(const QDate& day) const;

    QVector<int> m_accountIds; // one per account; the last entry is -1 for "All accounts"
    QVector<QString> m_accountCurrencies;
    QStringList m_accountNames;
    int m_accountIndex = -1;
    QString m_currency;
    QStringList m_typeOrder; // the types of the assets of every account, in the order of the list

    QVector<Allocation::Line> m_lines;
    QVariantList m_kpis, m_rows, m_types;
    QVariantList m_typeGroups, m_regionGroups, m_sectorGroups, m_riskGroups, m_quoteGroups;
    int m_unclassified = 0;

    int m_movePercent = 10;
    int m_fxDays = Periods::kThisYear;
    QHash<int, QString> m_rateRequests;                 // request id → currency
    QHash<QString, QVector<Data::DatedPrice>> m_rates;  // the last year, oldest first
    QVariantList m_fxKpis, m_fxRows, m_fxSeries;
    QStringList m_fxNotes;
    QStringList m_seriesCurrencies;
    double m_fxMin = 99, m_fxMax = 101;
    double m_fxMinTimeMs = 0, m_fxMaxTimeMs = 1;
    QString m_fxDatesText;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ALLOCATIONCONTROLLER_H
