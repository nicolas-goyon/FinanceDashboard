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
// time (NetWorthCalc), progress toward the ceiling of each regulated account
// (SavingsCalc::ceilingCents()), the money paid in and the gains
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
    // [{ label, currentText, pct, color, targetText }] — ceiling progress
    Q_PROPERTY(QVariantList goals READ goals NOTIFY changed)
    // [{ name, color }] — kSlots entries; an unused slot has an empty name
    Q_PROPERTY(QVariantList seriesSlots READ seriesSlots NOTIFY changed)
    // One entry for each savings account, also outside the net worth, the
    // highest balance first: [{ accountId, name, type, balanceText,
    // paidInText, gainText, gainPctText (or empty), gainTone, annualText,
    // ceilingText ("42 %", or empty), rateText (the rate of today, or
    // empty), inNetWorth }]. A click opens its page.
    Q_PROPERTY(QVariantList accountRows READ accountRows NOTIFY changed)
    // { text, warning }: the accounts in another currency (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)
    Q_PROPERTY(QStringList yearLabels READ yearLabels NOTIFY changed)
    // The gains of each year (yearLabels), in the main currency: the rows of
    // interest, and the gaps of the valuations.
    Q_PROPERTY(QVariantList yearInterest READ yearInterest NOTIFY changed)
    Q_PROPERTY(QVariantList yearValuationGains READ yearValuationGains NOTIFY changed)
    Q_PROPERTY(double balanceMax READ balanceMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    static constexpr int kSlots = 4;

    explicit SavingsController(QObject* parent = nullptr);

    [[nodiscard]] bool hasData() const { return m_hasData; }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList kpis()  const { return m_kpis; }
    [[nodiscard]] QVariantList goals() const { return m_goals; }
    [[nodiscard]] QVariantList seriesSlots() const { return m_slots; }
    [[nodiscard]] QVariantList accountRows() const { return m_accountRows; }
    [[nodiscard]] QStringList yearLabels() const { return m_yearLabels; }
    [[nodiscard]] QVariantList yearInterest() const { return m_yearInterest; }
    [[nodiscard]] QVariantList yearValuationGains() const { return m_yearValuationGains; }
    [[nodiscard]] double balanceMax()  const { return m_balanceMax; }
    [[nodiscard]] double minTimeMs()   const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs()   const { return m_maxTimeMs; }

    // Balance-over-time lines: shared timestamps + the values of slot `index`.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList accountValues(int index) const;

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void buildAccountRows(const QVector<NetWorthScope::ScopeAccount>& accounts, const QDate& today);

    static constexpr int kMonths = 12;
    static constexpr int kYears = 3;

    bool m_hasData = false;
    QVariantMap m_rateNote;
    QVariantList m_kpis, m_goals, m_slots, m_timestamps;
    QVariantList m_accountRows;
    QStringList  m_yearLabels;
    QVector<QVariantList> m_balances; // [slot] 12 values
    QVariantList m_yearInterest, m_yearValuationGains; // kYears values
    double m_balanceMax = 0;
    double m_minTimeMs = 0, m_maxTimeMs = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSCONTROLLER_H
