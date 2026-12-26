#ifndef FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSFORECASTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSFORECASTCONTROLLER_H

#include "calc/SavingsForecast.h"
#include "controllers/common/NetWorthScope.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── SavingsForecastController ────────────────────────────────────────────────
//
// Backs qml/pages/SavingsForecastPage.qml (Savings → Forecast): what each
// savings account becomes with a payment each month, its rate and its ceiling
// (calc/SavingsForecast.h), up to the end of a calendar year. The payment and
// the rate of the sliders are for one account. They stay until the page closes,
// and are not saved.
//
// "All accounts" (first, when there are 2 or more) adds the savings accounts of
// the net worth, in the main currency, each with its own payment and rate.
class SavingsForecastController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    // The account on screen (accounts.id), or -1 for all of them.
    Q_PROPERTY(int accountId READ accountId NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    // { text, warning }: the accounts in another currency (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)
    // The accounts on screen with no rate: their forecast has no interest.
    Q_PROPERTY(QString noRateText READ noRateText NOTIFY changed)

    // ── The settings of one account ───────────────────────────────────────────
    Q_PROPERTY(double monthly READ monthly WRITE setMonthly NOTIFY changed)
    Q_PROPERTY(double monthlyMax READ monthlyMax NOTIFY changed)
    Q_PROPERTY(QString monthlyText READ monthlyText NOTIFY changed)
    Q_PROPERTY(QString usualMonthlyText READ usualMonthlyText NOTIFY changed)
    Q_PROPERTY(double percent READ percent WRITE setPercent NOTIFY changed)
    Q_PROPERTY(QString percentText READ percentText NOTIFY changed)
    Q_PROPERTY(QString savedPercentText READ savedPercentText NOTIFY changed)
    // Full calendar years after the current one.
    Q_PROPERTY(int years READ years WRITE setYears NOTIFY changed)
    Q_PROPERTY(QString yearsText READ yearsText NOTIFY changed)

    // [{ label, value, sub, tone, info, method }]
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    // [{ yearText, paidText, interestText, valueText }]
    Q_PROPERTY(QVariantList yearRows READ yearRows NOTIFY changed)
    // For all the accounts: [{ accountIndex, name, rateText, monthlyText,
    // fullText, interestText, valueText }]
    Q_PROPERTY(QVariantList accountRows READ accountRows NOTIFY changed)

    // The ceiling of the account on screen, 0 for none.
    Q_PROPERTY(double ceiling READ ceiling NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    static constexpr int kDefaultYears = 5;
    static constexpr int kMaxYears = 15;

    explicit SavingsForecastController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const;
    [[nodiscard]] int accountIndex() const { return m_index; }
    void setAccountIndex(int index);
    [[nodiscard]] int accountId() const;
    [[nodiscard]] QString currencySymbol() const;
    [[nodiscard]] QVariantMap rateNote() const;
    [[nodiscard]] QString noRateText() const;

    [[nodiscard]] double monthly() const;
    void setMonthly(double amount);
    [[nodiscard]] double monthlyMax() const;
    [[nodiscard]] QString monthlyText() const;
    [[nodiscard]] QString usualMonthlyText() const;
    [[nodiscard]] double percent() const;
    void setPercent(double percent);
    [[nodiscard]] QString percentText() const;
    [[nodiscard]] QString savedPercentText() const;
    [[nodiscard]] int years() const { return m_years; }
    void setYears(int years);
    [[nodiscard]] QString yearsText() const;

    [[nodiscard]] QVariantList results() const;
    [[nodiscard]] QVariantList yearRows() const;
    [[nodiscard]] QVariantList accountRows() const;
    [[nodiscard]] double ceiling() const;
    [[nodiscard]] double valueMax() const;
    [[nodiscard]] double minTimeMs() const;
    [[nodiscard]] double maxTimeMs() const;

    // The last 12 months up to today: [{ time, value }].
    Q_INVOKABLE [[nodiscard]] QVariantList pastPoints() const;
    // From today on: [{ time, value, paid }]. `paid`: the value of today and the
    // payments, without the interest to come.
    Q_INVOKABLE [[nodiscard]] QVariantList forecastPoints() const;

    // Reads the accounts again.
    Q_INVOKABLE void reload();
    // The usual payment, the saved rate and kDefaultYears.
    Q_INVOKABLE void reset();

signals:
    void changed();

private:
    struct Entry {
        NetWorthScope::ScopeAccount scope;
        SavingsForecast::Plan plan;      // in the currency of the account
        double usualMonthly = 0;         // in units, to the nearest 5
        QVector<SavingsForecast::Point> points;
    };

    void compute();
    [[nodiscard]] bool all() const { return m_entries.size() > 1 && m_index == 0; }
    // The entries on screen: one, or those that the totals can add.
    [[nodiscard]] QVector<const Entry*> shown() const;
    [[nodiscard]] const Entry* one() const;
    // `cents` of an entry in the currency on screen.
    [[nodiscard]] double amount(const Entry& entry, double cents) const;
    [[nodiscard]] SavingsForecast::Point total(qsizetype month) const;
    [[nodiscard]] QString money(double cents, bool plus = false) const;
    // When an account is full: a month, "Already full", or empty when it is not
    // in the period.
    [[nodiscard]] static QString fullText(const Entry& entry);

    QDate m_today;
    QVector<Entry> m_entries;
    int m_index = 0;
    int m_years = kDefaultYears;
    // What the user chose, by account.
    QHash<int, double> m_monthly;
    QHash<int, double> m_percent;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_SAVINGS_SAVINGSFORECASTCONTROLLER_H
