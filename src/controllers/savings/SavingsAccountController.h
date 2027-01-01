#ifndef FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSACCOUNTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSACCOUNTCONTROLLER_H

#include "calc/NetWorthCalc.h"
#include "calc/Periods.h"
#include "models/Account.h"
#include "models/SavingsRate.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── SavingsAccountController ─────────────────────────────────────────────────
//
// The page of one savings account (qml/pages/SavingsAccountPage.qml, a tab of
// Savings): its value against the money paid in, its gains and its return per
// year (SavingsCalc::PaidIn, gainCents()), the room under its ceiling, the
// value and the money paid in over time, its operations (the rows of
// `transactions`) and its valuations (the balance checkpoints: the balance
// read on a statement). The page adds, changes and removes both.
//
// The balance follows NetWorthCalc::valueCentsAt(), as the Overview: the last
// valuation, plus the operations booked after its day. So an operation on or
// before the day of the last valuation does not change today's balance
// (lastValuationIso, for the hint of the form).
//
// The write functions return false with a message in `error`.
//
// An investment account with no asset, followed by its valuations only, has the
// same figures: Account Details shows it with this class.
class SavingsAccountController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The account to show (accounts.id). -1: none.
    Q_PROPERTY(int accountId READ accountId WRITE setAccountId NOTIFY changed)
    // The period of the chart and of the figures, in months; Periods::kThisYear by default. 0:
    // since the first data.
    Q_PROPERTY(int months READ months WRITE setMonths NOTIFY changed)
    // The value of the period before, on the chart. Its name is empty when
    // there is nothing to compare with.
    Q_PROPERTY(bool compare READ compare WRITE setCompare NOTIFY changed)
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    Q_PROPERTY(bool exists READ exists NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // "Livret A · Savings": the type and the category.
    Q_PROPERTY(QString details READ details NOTIFY changed)
    Q_PROPERTY(bool inNetWorth READ inNetWorth NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    // [{ label, value, sub, tone }] (KpiGrid). The money paid in, the gains and
    // the return are those of the period; the sub gives them since the first data.
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)

    // Where the gains come from, when a part comes from the valuations; or empty.
    Q_PROPERTY(QString gainNote READ gainNote NOTIFY changed)

    // The chart: its axes, and the valuations on it [{ t, value, dateText, valueText }].
    Q_PROPERTY(double valueMin READ valueMin NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    Q_PROPERTY(QVariantList valuationPoints READ valuationPoints NOTIFY changed)

    // Each year since the first data, oldest first (kMaxYears at most): the
    // deposits less the withdrawals, and the gains.
    Q_PROPERTY(QStringList yearLabels READ yearLabels NOTIFY changed)
    Q_PROPERTY(QVariantList yearAdded READ yearAdded NOTIFY changed)
    Q_PROPERTY(QVariantList yearGains READ yearGains NOTIFY changed)

    // The operations, newest first: [{ id, kind ("deposit", "withdrawal",
    // "interest", "starting"), kindText, dateIso, dateText, name, amountText,
    // balanceText, amountField }].
    // dateText is "—" for a row with no date.
    Q_PROPERTY(QVariantList operations READ operations NOTIFY changed)
    // The valuations, newest first: [{ id, dateIso, dateText, valueText,
    // expectedText, gapText, gapTone, note, valueField }]. `expected`: the
    // balance that the operations give on that day; empty when there is no
    // data before it.
    Q_PROPERTY(QVariantList valuations READ valuations NOTIFY changed)
    // The day of the last valuation, or empty.
    Q_PROPERTY(QString lastValuationIso READ lastValuationIso NOTIFY changed)
    Q_PROPERTY(QString lastValuationText READ lastValuationText NOTIFY changed)
    // ── Rate and ceiling ──────────────────────────────────────────────────────
    // False for an investment account that shows here: it has no rate.
    Q_PROPERTY(bool isSavings READ isSavings NOTIFY changed)
    // The rates, newest first: [{ id, dateIso, dateText, percentText,
    // percentField, state ("now", "later" or "") }].
    Q_PROPERTY(QVariantList rates READ rates NOTIFY changed)
    // "legal" (the ceiling of the type), "own" or "none".
    Q_PROPERTY(QString ceilingMode READ ceilingMode NOTIFY changed)
    // The ceiling of the user, as the text of a form field; or empty.
    Q_PROPERTY(QString ceilingField READ ceilingField NOTIFY changed)
    // The legal ceiling of the type, or empty when it has none.
    Q_PROPERTY(QString legalCeilingText READ legalCeilingText NOTIFY changed)

    // The message of the last refused write; empty after a write that worked.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    static constexpr int kMaxYears = 12;

    explicit SavingsAccountController(QObject* parent = nullptr);

    [[nodiscard]] int accountId() const { return m_accountId; }
    void setAccountId(int accountId);
    [[nodiscard]] int months() const { return m_months; }
    void setMonths(int months);
    [[nodiscard]] bool compare() const { return m_compare; }
    void setCompare(bool compare);
    [[nodiscard]] QString comparedText() const { return m_comparedText; }
    [[nodiscard]] bool exists() const { return m_account.id >= 0; }
    [[nodiscard]] QString name() const { return m_account.name; }
    [[nodiscard]] QString details() const;
    [[nodiscard]] bool inNetWorth() const { return m_account.inNetWorth; }
    [[nodiscard]] QString currencySymbol() const;
    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] QString gainNote() const { return m_gainNote; }
    [[nodiscard]] double valueMin() const { return m_valueMin; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QVariantList valuationPoints() const { return m_valuationPoints; }
    [[nodiscard]] QStringList yearLabels() const { return m_yearLabels; }
    [[nodiscard]] QVariantList yearAdded() const { return m_yearAdded; }
    [[nodiscard]] QVariantList yearGains() const { return m_yearGains; }
    [[nodiscard]] QVariantList operations() const { return m_operations; }
    [[nodiscard]] QVariantList valuations() const { return m_valuations; }
    [[nodiscard]] QString lastValuationIso() const { return m_lastValuationIso; }
    [[nodiscard]] QString lastValuationText() const { return m_lastValuationText; }
    [[nodiscard]] QString error() const { return m_error; }

    [[nodiscard]] bool isSavings() const { return exists() && Data::isSavings(m_account); }
    [[nodiscard]] QVariantList rates() const;
    [[nodiscard]] QString ceilingMode() const;
    [[nodiscard]] QString ceilingField() const;
    [[nodiscard]] QString legalCeilingText() const;

    // The points of the two lines: the value and the money paid in.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList values() const { return m_values; }
    Q_INVOKABLE [[nodiscard]] QVariantList paidInValues() const { return m_paidIn; }
    // The value of the period before, at its place on the axis: [{ t, realT, value }].
    Q_INVOKABLE [[nodiscard]] QVariantList comparedPoints() const { return m_comparedPoints; }

    // Today, as "yyyy-MM-dd", to fill the date fields.
    Q_INVOKABLE [[nodiscard]] QString todayIso() const;

    // Adds (`id` -1) or changes an operation. `kind`: "deposit", "withdrawal",
    // "interest" or "starting" (the money that was already there when the data
    // begins, Data::kStartingBalance). `amount` is the text of the field ("1 234,50"), more
    // than 0. An operation is interest when its name or its category says so
    // (SavingsCalc::isInterest()): an interest whose name does not say it gets
    // the category "Interest", and another kind with that word in its name is
    // refused.
    // NOLINTBEGIN(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called from QML with named fields
    Q_INVOKABLE bool saveOperation(int id, const QString& kind, const QString& dateIso, const QString& amount,
                                   const QString& name);
    Q_INVOKABLE bool removeOperation(int id);
    // Adds (`id` -1) or changes a valuation: the balance at the end of a day.
    // One valuation a day; none after today.
    Q_INVOKABLE bool saveValuation(int id, const QString& dateIso, const QString& value, const QString& note);
    // NOLINTEND(bugprone-easily-swappable-parameters)
    Q_INVOKABLE bool removeValuation(int id);

    // Adds (`id` -1) or changes a rate: `percent` ("1,7") a year from a day on.
    // One rate a day. A day after today is a change that the bank announced.
    Q_INVOKABLE bool saveRate(int id, const QString& dateIso, const QString& percent);
    Q_INVOKABLE bool removeRate(int id);
    // `mode`: see ceilingMode. `amount`: the text of the field, for "own".
    Q_INVOKABLE bool saveCeiling(const QString& mode, const QString& amount);

    // Reads the account again.
    Q_INVOKABLE void reload();

signals:
    void changed();
    void errorChanged();

private:
    void setError(const QString& message);
    void compute();
    void computeKpis();
    void addTermsKpis();
    void computeChart();
    void computeYears();
    void computeRows();
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;

    int m_accountId = -1;
    int m_months = Periods::kThisYear;
    bool m_compare = true;
    QString m_comparedText;
    QVariantList m_comparedPoints;

    Data::Account m_account;
    NetWorthCalc::AccountHistory m_history;
    QVector<Data::SavingsRate> m_rates; // oldest first

    QVariantList m_kpis;
    QString m_gainNote;
    QVariantList m_timestamps;
    QVariantList m_values;
    QVariantList m_paidIn;
    QVariantList m_valuationPoints;
    double m_valueMin = 0;
    double m_valueMax = 1;
    double m_minTimeMs = 0;
    double m_maxTimeMs = 0;
    QStringList m_yearLabels;
    QVariantList m_yearAdded;
    QVariantList m_yearGains;
    QVariantList m_operations;
    QVariantList m_valuations;
    QString m_lastValuationIso;
    QString m_lastValuationText;
    QString m_error;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSACCOUNTCONTROLLER_H
