#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_POSITIONSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_POSITIONSCONTROLLER_H

#include "models/Investment.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── PositionsController ──────────────────────────────────────────────────────
//
// The "My positions" tab of Investments (qml/pages/InvestmentsPage.qml): the
// lines held in every investment account, in groups (by account, by category,
// or one list), with a filter by account, by category and by name. Read only:
// the page buys, sells and adds lines with InvestmentsController, then calls
// reload().
//
// The second view of the tab, "Gains of the year", gives what the units held at
// the start of a year gained, and what the units bought during it gained
// (calc/YearGains.h). It has the same filters. A line sold during the year is
// in it too.
//
// The weight of a line or of a group is its share of the portfolio: the
// investment accounts in the same currency (as on the page of a line).
class PositionsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The filters. accountId -1: every account. category "": every category.
    Q_PROPERTY(int accountId READ accountId WRITE setAccountId NOTIFY changed)
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY changed)
    // "account", "category" or "none".
    Q_PROPERTY(QString groupBy READ groupBy WRITE setGroupBy NOTIFY changed)
    // A part of the name, of the category or of the online code.
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)

    // [{ value, label }], "All" first: the choices of the filters.
    Q_PROPERTY(QVariantList accountOptions READ accountOptions NOTIFY changed)
    Q_PROPERTY(QVariantList categoryOptions READ categoryOptions NOTIFY changed)

    // The rows of the table, groups and lines in order:
    //   group: { type: "group", key, label, colorIndex, countText, valueText,
    //            weightText, gainText, tone }
    //   line:  { type: "line", assetId, accountId, name, initials, colorIndex,
    //            subText, unitsText, averageCostText, priceText, priceDateText,
    //            online, stale, spark: [prices], sparkTone, valueText, weight
    //            (0..1), weightText, gainText, tone, groupKey }
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(bool hasAccounts READ hasAccounts NOTIFY changed)
    // A line is held in an account (before the filters).
    Q_PROPERTY(bool hasLines READ hasLines NOTIFY changed)
    // The value of the lines that the filters keep, by currency ("70 000 €").
    Q_PROPERTY(QString totalText READ totalText NOTIFY changed)
    // The newest price of these lines ("20/12/2026"), or "".
    Q_PROPERTY(QString priceDateText READ priceDateText NOTIFY changed)

    // ── Gains of the year ─────────────────────────────────────────────────────
    // The years since the first operation, newest first.
    Q_PROPERTY(QStringList years READ years NOTIFY changed)
    Q_PROPERTY(int year READ year WRITE setYear NOTIFY changed)
    // One entry a currency: a list of [{ label, value, sub, tone, info, method }].
    Q_PROPERTY(QVariantList yearKpis READ yearKpis NOTIFY changed)
    // The lines with the largest value (or money put in) first, then a total for
    // each currency: [{ assetId (-1 for a total), name, startText, heldText,
    //   heldTone, boughtText, boughtGainText, boughtTone, soldText, gainText,
    //   tone, valueText, isTotal }]
    Q_PROPERTY(QVariantList yearRows READ yearRows NOTIFY changed)
    // A line of the table has a sell in the year.
    Q_PROPERTY(bool yearHasSells READ yearHasSells NOTIFY changed)
    // The lines whose value at the start of the year comes from an old price, or "".
    Q_PROPERTY(QString yearWarning READ yearWarning NOTIFY changed)

public:
    explicit PositionsController(QObject* parent = nullptr);

    [[nodiscard]] int accountId() const { return m_accountId; }
    void setAccountId(int accountId);
    [[nodiscard]] QString category() const { return m_category; }
    void setCategory(const QString& category);
    [[nodiscard]] QString groupBy() const { return m_groupBy; }
    void setGroupBy(const QString& groupBy);
    [[nodiscard]] QString search() const { return m_search; }
    void setSearch(const QString& search);

    [[nodiscard]] QVariantList accountOptions() const { return m_accountOptions; }
    [[nodiscard]] QVariantList categoryOptions() const { return m_categoryOptions; }
    [[nodiscard]] QVariantList rows() const { return m_rows; }
    [[nodiscard]] bool hasAccounts() const { return !m_accounts.isEmpty(); }
    [[nodiscard]] bool hasLines() const { return m_hasLines; }
    [[nodiscard]] QString totalText() const { return m_totalText; }
    [[nodiscard]] QString priceDateText() const { return m_priceDateText; }

    [[nodiscard]] QStringList years() const { return m_years; }
    [[nodiscard]] int year() const { return m_year; }
    void setYear(int year);
    [[nodiscard]] QVariantList yearKpis() const { return m_yearKpis; }
    [[nodiscard]] QVariantList yearRows() const { return m_yearRows; }
    [[nodiscard]] bool yearHasSells() const { return m_yearHasSells; }
    [[nodiscard]] QString yearWarning() const { return m_yearWarning; }

    // The two letters of the badge of a line: "ETF MSCI World" → "MW",
    // "TotalEnergies" → "TE", "Bitcoin" → "B".
    [[nodiscard]] static QString initialsOf(const QString& name);

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    struct Account {
        int     id = -1;
        QString name;
        QString currency;
        QVector<Data::InvestmentAsset> assets;
    };

    void compute();
    void computeYear(const QDate& today);
    // The filters keep this line.
    [[nodiscard]] bool isKept(const Account& account, const Data::InvestmentAsset& asset) const;

    int     m_accountId = -1;
    QString m_category;
    QString m_groupBy = QStringLiteral("account");
    QString m_search;

    QVector<Account> m_accounts;
    QVariantList m_accountOptions;
    QVariantList m_categoryOptions;
    QVariantList m_rows;
    bool    m_hasLines = false;
    QString m_totalText;
    QString m_priceDateText;

    QStringList m_years;
    int m_year = 0; // 0: the newest one
    QVariantList m_yearKpis;
    QVariantList m_yearRows;
    bool m_yearHasSells = false;
    QString m_yearWarning;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_POSITIONSCONTROLLER_H
