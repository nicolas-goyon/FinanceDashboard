#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_FORECASTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_FORECASTCONTROLLER_H

#include "RetrospectiveController.h"
#include "calc/Forecast.h"
#include "calc/Periods.h"
#include "market/MarketTypes.h"
#include "models/InvestmentGoal.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── ForecastController ────────────────────────────────────────────────────────
//
// Backs qml/pages/InvestmentForecastPage.qml (Investments → Forecast): what the
// user put in and gained over a period, and what the portfolio can become with
// a payment each month (calc/Forecast.h). Only the goals are saved
// (Data::InvestmentGoal). They are for all the accounts together.
//
// The accounts, the assets and the lead of the user on the MSCI World come from
// a RetrospectiveController of its own, over the whole history. The past
// periods come from the prices of the MSCI World since 1985 (a price
// index in dollars, without dividends). With no connection, the page still
// shows the period, and says that it cannot make a forecast.
class ForecastController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // "All accounts" first, when there are 2 or more with the same currency.
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    Q_PROPERTY(bool hasBuys READ hasBuys NOTIFY changed)

    // ── What was done ─────────────────────────────────────────────────────────
    // [{ value, label }] for a ChipGroup: a number of months, kThisYear or
    // kWholePeriod.
    Q_PROPERTY(QVariantList periodOptions READ periodOptions NOTIFY changed)
    Q_PROPERTY(int period READ period WRITE setPeriod NOTIFY changed)
    Q_PROPERTY(QString headline READ headline NOTIFY changed)
    // The same dates of the period before: "2025, same dates: you put in 1 200 €
    // and gained 300 €"; empty when there is nothing to compare with.
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    // At the start + put in + gained = today: [{ sign, label, value, sub, tone }]
    Q_PROPERTY(QVariantList recap READ recap NOTIFY changed)

    // ── The forecast ──────────────────────────────────────────────────────────
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // Why there is no forecast; empty when there is one, or while it loads.
    Q_PROPERTY(QString errorText READ errorText NOTIFY changed)
    Q_PROPERTY(bool hasForecast READ hasForecast NOTIFY changed)
    // Worse, the same, better: [{ key, name, value, rate }]. `scenario` is one
    // of the keys, or empty when the user chose the return.
    Q_PROPERTY(QVariantList scenarios READ scenarios NOTIFY changed)
    Q_PROPERTY(QString scenario READ scenario WRITE setScenario NOTIFY changed)
    // The three settings, and the text of each one.
    Q_PROPERTY(double monthly READ monthly WRITE setMonthly NOTIFY changed)
    Q_PROPERTY(double monthlyMax READ monthlyMax NOTIFY changed)
    Q_PROPERTY(QString monthlyText READ monthlyText NOTIFY changed)
    // The same payment over a year: "= 5 700 € a year".
    Q_PROPERTY(QString yearlyText READ yearlyText NOTIFY changed)
    Q_PROPERTY(QString usualMonthlyText READ usualMonthlyText NOTIFY changed)
    Q_PROPERTY(double annualPercent READ annualPercent WRITE setAnnualPercent NOTIFY changed)
    Q_PROPERTY(QString annualText READ annualText NOTIFY changed)
    // The returns a year of "worse" and "better".
    Q_PROPERTY(double worsePercent READ worsePercent NOTIFY changed)
    Q_PROPERTY(double betterPercent READ betterPercent NOTIFY changed)
    // Why the chosen return is rare, or empty.
    Q_PROPERTY(QString rareText READ rareText NOTIFY changed)
    // Full calendar years after the current one.
    Q_PROPERTY(int years READ years WRITE setYears NOTIFY changed)
    Q_PROPERTY(QString yearsText READ yearsText NOTIFY changed)
    // Amounts in the money of today, with kInflationPercent a year.
    Q_PROPERTY(bool inflation READ inflation WRITE setInflation NOTIFY changed)

    // [{ label, value, sub, tone, info, method }]: the first one is the result.
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    // [{ yearText, putText, gainText, tone, valueText, rangeText, next }]: the
    // last years, then the forecast.
    Q_PROPERTY(QVariantList yearRows READ yearRows NOTIFY changed)
    // How "the same" gets its return: [{ label, sub, value }], and its texts.
    Q_PROPERTY(QString sameTitle READ sameTitle NOTIFY changed)
    Q_PROPERTY(QVariantList sameRows READ sameRows NOTIFY changed)
    Q_PROPERTY(QString sameText READ sameText NOTIFY changed)
    Q_PROPERTY(QString sourceText READ sourceText NOTIFY changed)

    // The goals show with the first choice of the accounts only.
    Q_PROPERTY(bool goalsShown READ goalsShown NOTIFY changed)
    // [{ id, kind, amountField, year, title, value, sub, share (0 to 1, -1 for
    // no bar), status, variant (StatusBadge), text, monthly (a payment that
    // reaches the goal, or 0), monthlyText }]
    Q_PROPERTY(QVariantList goals READ goals NOTIFY changed)
    // Why the last saveGoal() or removeGoal() was refused, or empty.
    Q_PROPERTY(QString goalError READ goalError NOTIFY changed)

    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    static constexpr int kWholePeriod = Periods::kAll;
    static constexpr int kThisYear = Periods::kThisYear;
    static constexpr int kMaxYears = 15;
    static constexpr double kInflationPercent = 2.0;

    explicit ForecastController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_lookBack.accountNames(); }
    [[nodiscard]] int accountIndex() const { return m_lookBack.accountIndex(); }
    void setAccountIndex(int index);
    [[nodiscard]] QString currencySymbol() const { return m_lookBack.currencySymbol(); }
    [[nodiscard]] bool hasBuys() const { return m_lookBack.hasBuys(); }

    [[nodiscard]] QVariantList periodOptions() const;
    [[nodiscard]] int period() const;
    void setPeriod(int period);
    [[nodiscard]] QString headline() const;
    [[nodiscard]] QString comparedText() const;
    [[nodiscard]] QVariantList recap() const;

    [[nodiscard]] bool running() const;
    [[nodiscard]] QString errorText() const;
    [[nodiscard]] bool hasForecast() const { return !running() && m_replay.periods > 0; }
    [[nodiscard]] QVariantList scenarios() const;
    [[nodiscard]] QString scenario() const { return m_scenario; }
    void setScenario(const QString& key);
    [[nodiscard]] double monthly() const { return m_monthly; }
    void setMonthly(double amount);
    [[nodiscard]] double monthlyMax() const;
    [[nodiscard]] QString monthlyText() const;
    [[nodiscard]] QString yearlyText() const;
    [[nodiscard]] QString usualMonthlyText() const;
    [[nodiscard]] double annualPercent() const { return m_annualPercent; }
    void setAnnualPercent(double percent);
    [[nodiscard]] QString annualText() const;
    [[nodiscard]] double worsePercent() const { return m_worsePercent; }
    [[nodiscard]] double betterPercent() const { return m_betterPercent; }
    [[nodiscard]] QString rareText() const;
    [[nodiscard]] int years() const { return m_years; }
    void setYears(int years);
    [[nodiscard]] QString yearsText() const;
    [[nodiscard]] bool inflation() const { return m_inflation; }
    void setInflation(bool on);

    [[nodiscard]] QVariantList results() const;
    [[nodiscard]] QVariantList yearRows() const;
    [[nodiscard]] QString sameTitle() const;
    [[nodiscard]] QVariantList sameRows() const;
    [[nodiscard]] QString sameText() const;
    [[nodiscard]] QString sourceText() const;
    [[nodiscard]] bool goalsShown() const { return hasBuys() && accountIndex() == 0; }
    [[nodiscard]] QVariantList goals() const;
    [[nodiscard]] QString goalError() const { return m_goalError; }
    [[nodiscard]] double valueMax() const;
    [[nodiscard]] double minTimeMs() const;
    [[nodiscard]] double maxTimeMs() const;

    // The months up to today: [{ time, value, invested }].
    Q_INVOKABLE [[nodiscard]] QVariantList pastPoints() const;
    // From today on: [{ time, value, invested, worse, better }].
    Q_INVOKABLE [[nodiscard]] QVariantList forecastPoints() const;

    // The goals for an amount, in the time of the chart: [{ time, value }].
    Q_INVOKABLE [[nodiscard]] QVariantList goalPoints() const;
    // Adds a goal (id -1) or changes it. kind: Data::goalKindToDb(). False,
    // with goalError, when it is refused.
    Q_INVOKABLE bool saveGoal(int id, const QString& kind, const QString& amount, const QString& year);
    Q_INVOKABLE bool removeGoal(int id);
    // The year that a new goal proposes: the end of the chart.
    Q_INVOKABLE [[nodiscard]] int goalYear() const { return endYear(); }

    // Reads the accounts and the assets again, then the prices.
    Q_INVOKABLE void reload();
    // Reads the prices again.
    Q_INVOKABLE void refresh();
    // The usual payment, the return of "the same", and 5 years.
    Q_INVOKABLE void reset();

signals:
    void changed();

private:
    void requestPrices();
    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    // The figures that every property reads, after a change of a setting.
    void compute();
    [[nodiscard]] double usualMonthly() const;
    [[nodiscard]] QDate periodStart() const;
    [[nodiscard]] int monthsLeftThisYear() const;
    [[nodiscard]] int months() const;
    [[nodiscard]] int endYear() const { return m_today.year() + m_years; }
    [[nodiscard]] QDate dateOfMonth(int month) const;
    // The amount in the money that the page shows (see `inflation`).
    [[nodiscard]] double shown(double cents, int month) const;
    // The payments after the month `from`, up to the month `to`, as shown.
    [[nodiscard]] double payments(int from, int to) const;
    [[nodiscard]] double valueAt(int month) const;
    [[nodiscard]] QString periodsText() const;
    // The line that makes the whole gap with the index, or empty.
    [[nodiscard]] QString indexCaution() const;
    [[nodiscard]] QVariantMap paymentGoal(const Data::InvestmentGoal& goal) const;
    [[nodiscard]] QVariantMap valueGoal(const Data::InvestmentGoal& goal) const;
    [[nodiscard]] QVariantMap indexGoal() const;
    bool setGoalError(const QString& text);
    [[nodiscard]] QString money(double cents, bool plus = false) const;

    RetrospectiveController m_lookBack;
    QDate m_today;
    int m_period = kThisYear;

    int m_priceRequest = 0;
    QVector<double> m_prices; // of the MSCI World, one a month
    QString m_errorText;

    double m_monthly = 0;         // in the currency of the account
    bool m_monthlyChosen = false; // by the user: a reload keeps it
    QString m_scenario;
    QVector<Data::InvestmentGoal> m_goals;
    QString m_goalError;
    double m_annualPercent = 0;
    int m_years = 5;
    bool m_inflation = false;

    double m_startCents = 0;
    double m_investedCents = 0;
    Forecast::SameAsNow m_same;
    Forecast::Replay m_replay;
    double m_worsePercent = 0;
    double m_betterPercent = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_FORECASTCONTROLLER_H
