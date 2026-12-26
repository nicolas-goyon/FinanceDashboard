#ifndef FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_CURRENTACCOUNTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_CURRENTACCOUNTCONTROLLER_H

#include "calc/NetWorthCalc.h"
#include "models/Account.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqml.h>

// ── CurrentAccountController ─────────────────────────────────────────────────
//
// The dashboard of one current account (qml/pages/CurrentAccountDetails.qml,
// in Account Details): its balance, and for a period its income, its spending,
// its internal transfers, its categories and its operations. Read only.
//
// The balance follows NetWorthCalc::valueCentsAt(), as the Overview. The
// internal transfers are neither income nor spending, as in Cash Flow. The
// amounts are in the currency of the account.
class CurrentAccountController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The account to show (accounts.id). -1: none.
    Q_PROPERTY(int accountId READ accountId WRITE setAccountId NOTIFY changed)
    // The period: this month and the `months` before it. 0: since the first
    // data. kCustom: the dates of setCustomPeriod().
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // The first and the last day of the period, "yyyy-MM-dd".
    Q_PROPERTY(QString fromIso READ fromIso NOTIFY changed)
    Q_PROPERTY(QString toIso READ toIso NOTIFY changed)
    Q_PROPERTY(bool exists READ exists NOTIFY changed)
    // False when the account has no operation and no valuation.
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    // [{ label, value, sub, tone, info, method }] (KpiGrid)
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)

    // The chart of the balance: its axes. The value axis fits the balances, or
    // holds 0 too with fromZero.
    Q_PROPERTY(bool fromZero READ fromZero WRITE setFromZero NOTIFY changed)
    Q_PROPERTY(double valueMin READ valueMin NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

    // The income and the spending of each month of the period, or of each year
    // when the period is longer than kMaxMonthBars.
    Q_PROPERTY(QStringList barLabels READ barLabels NOTIFY changed)
    Q_PROPERTY(QVariantList barIncome READ barIncome NOTIFY changed)
    Q_PROPERTY(QVariantList barSpending READ barSpending NOTIFY changed)

    // The categories of the period, the largest first: [{ label, value,
    // detail }], `detail` is the text of its subcategories.
    Q_PROPERTY(QVariantList incomeCategories READ incomeCategories NOTIFY changed)
    Q_PROPERTY(QVariantList spendingCategories READ spendingCategories NOTIFY changed)

    // The operations of the period, newest first: [{ dateText, name, category,
    // amountText, tone, balanceText }]. The rows with no date come last, when
    // the period is "since the first data".
    Q_PROPERTY(QVariantList operations READ operations NOTIFY changed)

public:
    static constexpr int kCustom = -1;
    static constexpr int kMaxMonthBars = 25;

    explicit CurrentAccountController(QObject* parent = nullptr);

    [[nodiscard]] int accountId() const { return m_accountId; }
    void setAccountId(int accountId);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] QString fromIso() const { return m_from.toString(Qt::ISODate); }
    [[nodiscard]] QString toIso() const { return m_to.toString(Qt::ISODate); }
    [[nodiscard]] bool exists() const { return m_account.id >= 0; }
    [[nodiscard]] bool hasData() const { return !m_history.rows.isEmpty() || !m_history.checkpoints.isEmpty(); }
    [[nodiscard]] QString currencySymbol() const;
    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] bool fromZero() const { return m_fromZero; }
    void setFromZero(bool fromZero);
    [[nodiscard]] double valueMin() const { return m_valueMin; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QStringList barLabels() const { return m_barLabels; }
    [[nodiscard]] QVariantList barIncome() const { return m_barIncome; }
    [[nodiscard]] QVariantList barSpending() const { return m_barSpending; }
    [[nodiscard]] QVariantList incomeCategories() const { return m_incomeCategories; }
    [[nodiscard]] QVariantList spendingCategories() const { return m_spendingCategories; }
    [[nodiscard]] QVariantList operations() const { return m_operations; }

    // The points of the line of the balance.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList balances() const { return m_balances; }

    // The period from one day to another ("yyyy-MM-dd", both included). False,
    // and no change, when a date is not valid, when the first day is after the
    // last one, or when the first day is not before today.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called from QML
    Q_INVOKABLE bool setCustomPeriod(const QString& fromIso, const QString& toIso);

    // Reads the account again.
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void compute();
    void computePeriod();
    void computeKpis();
    void computeChart();
    void computeBars();
    void computeCategories();
    void computeOperations();
    [[nodiscard]] bool inPeriod(const Data::Transaction& row) const;
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;
    [[nodiscard]] QString monthlyAverage(bool income) const;

    static constexpr int kDefaultMonths = 12;

    int m_accountId = -1;
    int m_months = kDefaultMonths;
    bool m_fromZero = false;
    QDate m_customFrom;
    QDate m_customTo;

    Data::Account m_account;
    NetWorthCalc::AccountHistory m_history;
    QDate m_from; // the period, cut to the data of the account
    QDate m_to;

    QVariantList m_kpis;
    QVariantList m_timestamps;
    QVariantList m_balances;
    double m_valueMin = 0;
    double m_valueMax = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 0;
    QStringList m_barLabels;
    QVariantList m_barIncome;
    QVariantList m_barSpending;
    QVariantList m_incomeCategories;
    QVariantList m_spendingCategories;
    QVariantList m_operations;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_CURRENTACCOUNTCONTROLLER_H
