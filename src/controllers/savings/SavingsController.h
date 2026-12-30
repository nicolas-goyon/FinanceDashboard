#ifndef FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSCONTROLLER_H

#include "controllers/common/NetWorthScope.h"

#include <QDate>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqml.h>

// ── SavingsController ────────────────────────────────────────────────────────
//
// Backs qml/pages/SavingsPage.qml (#211): the savings accounts of the net
// worth (NetWorthScope::Group::Savings: Livret A, LDDS, PEL…). Balance over
// time (NetWorthCalc), the share of each account, how full each account with a
// ceiling is (SavingsCalc::ceilingCents()), the money paid in and the gains
// (SavingsCalc::PaidIn, gainCents()), and the gains of each year. reload() reads the database again: the page
// calls it when it is shown.
//
// The chart of the balances has kSlots series: the kSlots accounts with the
// highest balance. The KPIs and the gains of each year count every account.
class SavingsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    // [{ label, value, sub, color }] — KPI cards
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // { valueText, sub, tone, info, method }: the tile of the total.
    Q_PROPERTY(QVariantMap total READ total NOTIFY changed)
    // [{ label, value, color, shade }] — the donut: the accounts of the net worth
    // with a balance above 0, in the main currency.
    Q_PROPERTY(QVariantList slices READ slices NOTIFY changed)
    // [{ name, color, shade }] — kSlots entries; an unused slot has an empty name
    Q_PROPERTY(QVariantList seriesSlots READ seriesSlots NOTIFY changed)
    // One entry for each savings account, also outside the net worth, in the
    // order of the user: [{ accountId, name, type, balanceText,
    // paidInText, gainText, gainPctText (or empty), gainTone, annualText,
    // ceilingText ("42 %", or empty), ceilingShare (0 to 1), ceilingLeftText
    // (empty: no room left), rateText (the rate of today, or empty),
    // yearGainText, yearGainTone, points (its balance at the end of each
    // month), color, shade, inNetWorth }]. A click opens its page.
    // `shade`: 0 for the first account with this colour, 1 for the second…
    Q_PROPERTY(QVariantList accountRows READ accountRows NOTIFY changed)
    // { text, warning }: the accounts in another currency (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)
    Q_PROPERTY(QStringList yearLabels READ yearLabels NOTIFY changed)
    // The gains of each year (yearLabels), in the main currency: the rows of
    // interest, and the gaps of the valuations.
    Q_PROPERTY(QVariantList yearInterest READ yearInterest NOTIFY changed)
    Q_PROPERTY(QVariantList yearValuationGains READ yearValuationGains NOTIFY changed)
    Q_PROPERTY(double balanceMax READ balanceMax NOTIFY changed)
    // The axis of the total: round bounds around its values, and their step.
    Q_PROPERTY(double totalMin READ totalMin NOTIFY changed)
    Q_PROPERTY(double totalMax READ totalMax NOTIFY changed)
    Q_PROPERTY(double totalStep READ totalStep NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    static constexpr int kSlots = 6;

    explicit SavingsController(QObject* parent = nullptr);

    [[nodiscard]] bool hasData() const { return m_hasData; }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList kpis()  const { return m_kpis; }
    [[nodiscard]] QVariantMap total() const { return m_total; }
    [[nodiscard]] QVariantList slices() const { return m_slices; }
    [[nodiscard]] QVariantList seriesSlots() const { return m_slots; }
    [[nodiscard]] QVariantList accountRows() const { return m_accountRows; }
    [[nodiscard]] QStringList yearLabels() const { return m_yearLabels; }
    [[nodiscard]] QVariantList yearInterest() const { return m_yearInterest; }
    [[nodiscard]] QVariantList yearValuationGains() const { return m_yearValuationGains; }
    [[nodiscard]] double balanceMax()  const { return m_balanceMax; }
    [[nodiscard]] double totalMin()    const { return m_totalMin; }
    [[nodiscard]] double totalMax()    const { return m_totalMax; }
    [[nodiscard]] double totalStep()   const { return m_totalStep; }
    [[nodiscard]] double minTimeMs()   const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs()   const { return m_maxTimeMs; }

    // Balance-over-time lines: shared timestamps + the values of slot `index`.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList accountValues(int index) const;

    // The total at the same times.
    Q_INVOKABLE [[nodiscard]] QVariantList totalValues() const { return m_totalValues; }

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void buildAccountRows(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today);
    void buildTotalAxis();

    static constexpr int kMonths = 13; // the same month one year ago, to this month
    static constexpr int kYears = 3;

    bool m_hasData = false;
    QVariantMap m_rateNote;
    QVariantList m_kpis, m_slices, m_slots, m_timestamps, m_totalValues;
    QVariantMap m_total;
    QVariantList m_accountRows;
    QStringList  m_yearLabels;
    QVector<QVariantList> m_balances; // [slot] kMonths values
    QVariantList m_yearInterest, m_yearValuationGains; // kYears values
    double m_balanceMax = 0;
    double m_totalMin = 0, m_totalMax = 1, m_totalStep = 1;
    double m_minTimeMs = 0, m_maxTimeMs = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSCONTROLLER_H
