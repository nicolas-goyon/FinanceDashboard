#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_RETROSPECTIVECONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_RETROSPECTIVECONTROLLER_H

#include "calc/LookBackPeriod.h"
#include "calc/Retrospective.h"
#include "market/MarketTypes.h"
#include "models/Investment.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

#include <optional>

// ── RetrospectiveController ───────────────────────────────────────────────────
//
// Backs qml/pages/InvestmentRetrospectivePage.qml (Investments → Look back):
// the investments of the user against an index with the same money
// (calc/Retrospective.h). Read only.
//
// An index is an accumulating ETF in euros, read from the market data source
// from the first buy on. The request has no data of the user but the code of
// the ETF and the first date (ARCHITECTURE.MD § Network rule). The prices are
// converted to the currency of the account with the rate of each day. Nothing
// is saved: with no connection, the page says that it cannot compare.
class RetrospectiveController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // "All accounts" first, when there are 2 or more with the same currency.
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int accountIndex READ accountIndex WRITE setAccountIndex NOTIFY changed)
    // [{ value, label }]: the indices, for a ChipGroup.
    Q_PROPERTY(QVariantList indexOptions READ indexOptions CONSTANT)
    Q_PROPERTY(int indexIndex READ indexIndex WRITE setIndexIndex NOTIFY changed)
    Q_PROPERTY(QString indexName READ indexName NOTIFY changed)
    // The period (calc/LookBackPeriod.h): { value, label } for a ChipGroup. Only
    // the ones shorter than the history, and two dates of the user.
    Q_PROPERTY(QVariantList periodOptions READ periodOptions NOTIFY changed)
    Q_PROPERTY(int period READ period WRITE setPeriod NOTIFY changed)
    Q_PROPERTY(bool ownPeriod READ ownPeriod NOTIFY changed)
    // The first and the last day of the period, "yyyy-MM-dd". A write chooses
    // kOwnPeriod.
    Q_PROPERTY(QString startText READ startText WRITE setStartText NOTIFY changed)
    Q_PROPERTY(QString endText READ endText WRITE setEndText NOTIFY changed)
    // The period ends before today: the texts are in the past.
    Q_PROPERTY(bool ended READ ended NOTIFY changed)
    // "Since the first buy, on …", or what the start of a chosen period means.
    Q_PROPERTY(QString periodText READ periodText NOTIFY changed)
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)

    Q_PROPERTY(bool hasBuys READ hasBuys NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // Why there is no comparison; empty when there is one, or while it loads.
    Q_PROPERTY(QString errorText READ errorText NOTIFY changed)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY changed)

    // ── The verdict ───────────────────────────────────────────────────────────
    Q_PROPERTY(bool tooEarly READ tooEarly NOTIFY changed)
    Q_PROPERTY(QString headline READ headline NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    // "-9,7 € for 100 € invested", and its place on a scale of five equal parts (0 to 1).
    Q_PROPERTY(QString gapText READ gapText NOTIFY changed)
    Q_PROPERTY(double gapPosition READ gapPosition NOTIFY changed)
    // "15 months": the average age of the money; its part of the first year.
    Q_PROPERTY(QString ageText READ ageText NOTIFY changed)
    Q_PROPERTY(double ageProgress READ ageProgress NOTIFY changed)
    Q_PROPERTY(bool fragile READ fragile NOTIFY changed)
    // Why the place against the index can change soon (it is recent, or comes
    // from one line), or empty.
    Q_PROPERTY(QString cautionText READ cautionText NOTIFY changed)
    // What the regular investor invests, and where the amount comes from.
    Q_PROPERTY(QString gapNote READ gapNote NOTIFY changed)
    // The lines whose price is older than a week, or empty.
    Q_PROPERTY(QString oldPricesText READ oldPricesText NOTIFY changed)

    // ── The figures ───────────────────────────────────────────────────────────
    // You, the index, the regular investor: [{ name, value, gain, tone,
    //   annual, detail, info, method }]
    // The index and the regular investor also have { gapText,
    //   kpis: the figures of a KpiGrid,
    //   stepRows: [{ dateText, amountText, priceText, todayText }] }: "1 200 €
    //   less than you", and the detail of what this way did.
    Q_PROPERTY(QVariantList ways READ ways NOTIFY changed)
    // The index alone, with no payment: { name, value, annual, detail, info, method }.
    Q_PROPERTY(QVariantMap market READ market NOTIFY changed)
    // The choice of the lines, the choice of the dates: [{ label, value, tone,
    //   sub, info, method }]
    Q_PROPERTY(QVariantList effects READ effects NOTIFY changed)
    // [{ name, assetId, gap, gapText, tone }], the best gap first.
    Q_PROPERTY(QVariantList lineRows READ lineRows NOTIFY changed)
    // [{ periodText, year, yourPercent, indexPercent, regularPercent, yourText,
    //   regularText, marketText, gapText, gapMoneyText, tone }], a row a year,
    // newest first; and "You did better than the regular investor in 2 years of 3".
    Q_PROPERTY(QVariantList yearRows READ yearRows NOTIFY changed)
    Q_PROPERTY(QString yearsText READ yearsText NOTIFY changed)
    // [{ name, assetId, dateText, paidText, resultText, indexText, gapText,
    //   tone, aroundText }], newest first.
    Q_PROPERTY(QVariantList buyRows READ buyRows NOTIFY changed)

    // ── The return over time ──────────────────────────────────────────────────
    // Two views of returnPoints(): the return a year (the gap of the verdict, on
    // each date), and the gain for 100 of money put in. The first one needs a
    // year of history.
    Q_PROPERTY(bool hasAnnualReturns READ hasAnnualReturns NOTIFY changed)
    Q_PROPERTY(bool annualReturns READ annualReturns WRITE setAnnualReturns NOTIFY changed)
    Q_PROPERTY(QString returnText READ returnText NOTIFY changed)
    // The limits of the axes of the chart.
    Q_PROPERTY(double returnMin READ returnMin NOTIFY changed)
    Q_PROPERTY(double returnMax READ returnMax NOTIFY changed)
    Q_PROPERTY(double returnMinTimeMs READ returnMinTimeMs NOTIFY changed)

    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    static constexpr int kWholePeriod = LookBackPeriod::kWhole;
    static constexpr int kOwnPeriod = LookBackPeriod::kOwn;
    static constexpr int kThisYear = LookBackPeriod::kThisYear;
    static constexpr int kLastYear = LookBackPeriod::kLastYear;

    explicit RetrospectiveController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_accountNames; }
    [[nodiscard]] int accountIndex() const { return m_accountIndex; }
    void setAccountIndex(int index);
    [[nodiscard]] QVariantList indexOptions() const;
    [[nodiscard]] int indexIndex() const { return m_indexIndex; }
    void setIndexIndex(int index);
    [[nodiscard]] QString indexName() const;
    [[nodiscard]] QVariantList periodOptions() const;
    [[nodiscard]] int period() const { return m_period; }
    void setPeriod(int period);
    [[nodiscard]] bool ownPeriod() const { return m_period == kOwnPeriod; }
    [[nodiscard]] QString startText() const;
    void setStartText(const QString& text);
    [[nodiscard]] QString endText() const { return endDate().toString(Qt::ISODate); }
    void setEndText(const QString& text);
    [[nodiscard]] bool ended() const { return endDate() < QDate::currentDate(); }
    [[nodiscard]] QString periodText() const;
    [[nodiscard]] QString currencySymbol() const;

    [[nodiscard]] bool hasBuys() const { return m_firstDate.isValid(); }
    [[nodiscard]] bool running() const { return m_priceRequest != 0 || !m_rateRequests.isEmpty(); }
    [[nodiscard]] QString errorText() const { return m_errorText; }
    [[nodiscard]] bool hasResult() const { return m_result.has_value(); }
    // For ForecastController, which uses the same accounts and comparison.
    [[nodiscard]] const std::optional<Retrospective::Result>& result() const { return m_result; }
    [[nodiscard]] const QVector<Data::InvestmentAsset>& assets() const { return m_assets; }
    [[nodiscard]] QDate firstDate() const { return m_firstDate; }

    [[nodiscard]] bool tooEarly() const;
    [[nodiscard]] QString headline() const;
    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString gapText() const;
    [[nodiscard]] double gapPosition() const;
    [[nodiscard]] QString ageText() const;
    [[nodiscard]] double ageProgress() const;
    [[nodiscard]] bool fragile() const;
    [[nodiscard]] QString cautionText() const;
    [[nodiscard]] QString gapNote() const;
    [[nodiscard]] QString oldPricesText() const;

    [[nodiscard]] QVariantList ways() const;
    [[nodiscard]] QVariantMap market() const;
    [[nodiscard]] QVariantList effects() const;
    [[nodiscard]] QVariantList lineRows() const;
    [[nodiscard]] QVariantList yearRows() const;
    [[nodiscard]] QString yearsText() const;
    [[nodiscard]] QVariantList buyRows() const;
    [[nodiscard]] bool hasAnnualReturns() const;
    [[nodiscard]] bool annualReturns() const { return m_annualReturns && hasAnnualReturns(); }
    void setAnnualReturns(bool annual);
    [[nodiscard]] QString returnText() const;
    [[nodiscard]] double returnMin() const { return returnLimits().first; }
    [[nodiscard]] double returnMax() const { return returnLimits().second; }
    [[nodiscard]] double returnMinTimeMs() const;
    [[nodiscard]] double valueMax() const;
    [[nodiscard]] double minTimeMs() const;
    [[nodiscard]] double maxTimeMs() const;

    // The points of the chart: [{ time, invested, you, index, regular,
    // regularInvested }].
    Q_INVOKABLE [[nodiscard]] QVariantList points() const;

    // The points of the chart of the returns, in the chosen view, in percent:
    // [{ time, you, market, regular }].
    Q_INVOKABLE [[nodiscard]] QVariantList returnPoints() const;

    // Reads the accounts and the assets again, then the prices of the index.
    Q_INVOKABLE void reload();
    // Reads the prices of the index again.
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    void loadAssets();
    void onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error);
    void compare();
    void compareAgain();
    void setOwnRange(const LookBackPeriod::Range& own);
    [[nodiscard]] LookBackPeriod::Range range() const;
    [[nodiscard]] QDate startDate() const { return range().from; }
    [[nodiscard]] QDate endDate() const { return range().to; }
    [[nodiscard]] QString pastHeadline() const;
    // What a reference adds to its entry of ways().
    [[nodiscard]] QVariantMap referenceDetail(const Retrospective::Outcome& outcome, const Retrospective::Return& last,
                                              int ageDays, int aheadPercent,
                                              const QVector<Retrospective::Step>& steps) const;
    [[nodiscard]] static QString durationText(int days);
    [[nodiscard]] QPair<double, double> returnLimits() const;
    [[nodiscard]] QString accountCurrency() const;
    [[nodiscard]] QString money(qint64 cents, bool plus = false) const;

    QVector<int> m_accountIds; // -1 for "All accounts"
    QVector<QString> m_accountCurrencies;
    QStringList m_accountNames;
    int m_accountIndex = -1;
    int m_indexIndex = 0;
    int m_period = kWholePeriod;
    bool m_periodChosen = false; // by the user: a reload keeps it
    LookBackPeriod::Range m_own; // the two dates of kOwnPeriod
    bool m_annualReturns = false;

    QVector<Data::InvestmentAsset> m_assets;
    QDate m_firstDate; // the first buy; invalid when there is none

    int m_priceRequest = 0;
    QHash<int, QString> m_rateRequests; // request → currency
    Market::DayPrices m_indexPrices;
    QHash<QString, Market::DayPrices> m_rates;
    QString m_errorText;
    std::optional<Retrospective::Result> m_result;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_RETROSPECTIVECONTROLLER_H
