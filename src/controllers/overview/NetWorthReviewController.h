#ifndef FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHREVIEWCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHREVIEWCONTROLLER_H

#include "calc/LookBackPeriod.h"
#include "calc/NetWorthReview.h"
#include "controllers/common/NetWorthScope.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── NetWorthReviewController ─────────────────────────────────────────────────
//
// Backs qml/pages/NetWorthReviewPage.qml (Home → Look back): a period of all
// the accounts of the net worth, savings and investments together. The figures
// are in calc/NetWorthReview.h, the periods in calc/LookBackPeriod.h. Read only,
// and no network: an account in another currency uses the last rate that the app
// read (NetWorthScope).
class NetWorthReviewController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // False when no account of the net worth has data.
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    // { text, warning }: the accounts in another currency (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)

    // The period: { value, label } for a ChipGroup, and its two days
    // ("yyyy-MM-dd"). A write of a day chooses LookBackPeriod::kOwn.
    Q_PROPERTY(QVariantList periodOptions READ periodOptions NOTIFY changed)
    Q_PROPERTY(int period READ period WRITE setPeriod NOTIFY changed)
    Q_PROPERTY(bool ownPeriod READ ownPeriod NOTIFY changed)
    Q_PROPERTY(QString startText READ startText WRITE setStartText NOTIFY changed)
    Q_PROPERTY(QString endText READ endText WRITE setEndText NOTIFY changed)
    Q_PROPERTY(QString periodText READ periodText NOTIFY changed)
    // Why there is nothing to show, or empty.
    Q_PROPERTY(QString errorText READ errorText NOTIFY changed)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY changed)

    // "Your net worth grew by …", and where the change comes from.
    Q_PROPERTY(QString headline READ headline NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    // The change of the period before, or empty.
    Q_PROPERTY(QString comparedText READ comparedText NOTIFY changed)
    // [{ label, value, sub, tone, info, method }], for a KpiGrid.
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)

    // The bars: a month or a year each, oldest first.
    Q_PROPERTY(bool stepsAreMonths READ stepsAreMonths NOTIFY changed)
    Q_PROPERTY(QStringList stepLabels READ stepLabels NOTIFY changed)
    Q_PROPERTY(QVariantList stepAdded READ stepAdded NOTIFY changed)
    Q_PROPERTY(QVariantList stepGains READ stepGains NOTIFY changed)

    // [{ name, startText, addedText, addedTone, gainsText, gainsTone,
    //   returnText, endText, accountId, group, bold }]: the accounts of each
    // group, its total (accountId -1), then the total.
    Q_PROPERTY(QVariantList accountRows READ accountRows NOTIFY changed)

    // The limits of the axes of the chart.
    Q_PROPERTY(double valueMin READ valueMin NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)

public:
    explicit NetWorthReviewController(QObject* parent = nullptr);

    [[nodiscard]] bool hasData() const { return m_firstDate.isValid(); }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList periodOptions() const;
    [[nodiscard]] int period() const { return m_period; }
    void setPeriod(int period);
    [[nodiscard]] bool ownPeriod() const { return m_period == LookBackPeriod::kOwn; }
    [[nodiscard]] QString startText() const { return range().from.toString(Qt::ISODate); }
    void setStartText(const QString& text);
    [[nodiscard]] QString endText() const { return range().to.toString(Qt::ISODate); }
    void setEndText(const QString& text);
    [[nodiscard]] QString periodText() const;
    [[nodiscard]] QString errorText() const { return m_errorText; }
    [[nodiscard]] bool hasResult() const { return !m_points.isEmpty(); }

    [[nodiscard]] QString headline() const;
    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString comparedText() const;
    [[nodiscard]] QVariantList kpis() const;
    [[nodiscard]] bool stepsAreMonths() const { return m_stepsAreMonths; }
    [[nodiscard]] QStringList stepLabels() const;
    [[nodiscard]] QVariantList stepAdded() const;
    [[nodiscard]] QVariantList stepGains() const;
    [[nodiscard]] QVariantList accountRows() const;
    [[nodiscard]] double valueMin() const { return m_valueMin; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double minTimeMs() const;
    [[nodiscard]] double maxTimeMs() const;

    // The evenings of the chart: [{ time, value, withoutGains }].
    Q_INVOKABLE [[nodiscard]] QVariantList points() const;

    // Reads the accounts again.
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void compute();
    void setOwnRange(const LookBackPeriod::Range& own);
    // The days of the chosen period. The whole history starts on the first day
    // with data.
    [[nodiscard]] LookBackPeriod::Range range() const;
    [[nodiscard]] QString stepName(const NetWorthReview::Step& step) const;

    QVector<NetWorthScope::ScopeAccount> m_accounts; // the ones that the totals count
    QVariantMap m_rateNote;
    QDate m_firstDate;
    int m_period = LookBackPeriod::kWhole;
    bool m_periodChosen = false; // by the user: a reload keeps it
    LookBackPeriod::Range m_own;

    QString m_errorText;
    LookBackPeriod::Range m_range; // of the figures: not before the first data
    QVector<NetWorthReview::Part> m_parts; // one for each of m_accounts
    NetWorthReview::Part m_total;
    LookBackPeriod::Range m_beforeRange; // not valid: nothing to compare with
    NetWorthReview::Part m_before;
    QVector<NetWorthReview::Point> m_points;
    QVector<NetWorthReview::Step> m_steps;
    bool m_stepsAreMonths = true;
    double m_valueMin = 0;
    double m_valueMax = 1;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_OVERVIEW_NETWORTHREVIEWCONTROLLER_H
