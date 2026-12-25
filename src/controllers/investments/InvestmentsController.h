#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTSCONTROLLER_H

#include "models/Investment.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── InvestmentsController ─────────────────────────────────────────────────────
//
// Backs qml/pages/InvestmentsPage.qml (PROJECT.md page 4): the assets of one
// investment account (Data::isInvestment()). The user adds an asset with its
// first buy, then buys, sells and price updates. The figures come from
// InvestmentCalc: units, average cost, value, gains, the value against the
// money invested over time, and the performance of each month.
//
// reload() reads the database again: the page calls it when it is shown. The
// write functions return false with a message in `error` when the database
// refuses the values.
class InvestmentsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // The investment accounts, for the account selector.
    Q_PROPERTY(QStringList accountNames READ accountNames NOTIFY changed)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY changed)
    // The id of the account shown (accounts.id), -1 with none.
    Q_PROPERTY(int currentAccountId READ currentAccountId NOTIFY changed)
    Q_PROPERTY(bool hasAssets READ hasAssets NOTIFY changed)
    // The currency symbol of the account, for the chart titles.
    Q_PROPERTY(QString currencySymbol READ currencySymbol NOTIFY changed)
    // [{ label, value, sub, tone }] — tone: 1 gain, -1 loss, 0 neutral
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // The code of the currency of the account ("EUR"), to compare with the
    // currency of an online price.
    Q_PROPERTY(QString currencyCode READ currencyCode NOTIFY changed)
    // [{ id, name, category, marketSymbol, marketName, marketCurrency (the
    //    online link, or empty), unitsText, averageCostText, priceText, priceDateText,
    //    valueText, gainText, gainPctText, tone }]
    Q_PROPERTY(QVariantList assets READ assets NOTIFY changed)
    // [{ label, value }] — the assets with a value, for the allocation donut
    Q_PROPERTY(QVariantList allocation READ allocation NOTIFY changed)
    Q_PROPERTY(QStringList monthLabels READ monthLabels NOTIFY changed)
    // Monthly performance % split into gain and loss bar sets.
    Q_PROPERTY(QVariantList perfGains READ perfGains NOTIFY changed)
    Q_PROPERTY(QVariantList perfLosses READ perfLosses NOTIFY changed)
    Q_PROPERTY(double perfMax READ perfMax NOTIFY changed)
    Q_PROPERTY(double perfMin READ perfMin NOTIFY changed)
    Q_PROPERTY(double valueMax READ valueMax NOTIFY changed)
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    // The message of the last refused write; empty after a write that worked.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // What the last importHistory() added: "12 operations added, 2 new
    // assets, 3 already in the account".
    Q_PROPERTY(QString importResult READ importResult NOTIFY changed)

public:
    explicit InvestmentsController(QObject* parent = nullptr);

    [[nodiscard]] QStringList accountNames() const { return m_accountNames; }
    [[nodiscard]] int currentIndex() const { return m_currentIndex; }
    void setCurrentIndex(int index);
    [[nodiscard]] int currentAccountId() const;
    [[nodiscard]] bool hasAssets() const { return !m_assets.isEmpty(); }
    [[nodiscard]] QString currencySymbol() const { return m_currencySymbol; }
    [[nodiscard]] QString currencyCode() const { return m_currencyCode; }
    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] QVariantList assets() const { return m_assetRows; }
    [[nodiscard]] QVariantList allocation() const { return m_allocation; }
    [[nodiscard]] QStringList monthLabels() const { return m_monthLabels; }
    [[nodiscard]] QVariantList perfGains() const { return m_perfGains; }
    [[nodiscard]] QVariantList perfLosses() const { return m_perfLosses; }
    [[nodiscard]] double perfMax() const { return m_perfMax; }
    [[nodiscard]] double perfMin() const { return m_perfMin; }
    [[nodiscard]] double valueMax() const { return m_valueMax; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] QString error() const { return m_error; }

    // Value against money invested (two LineSeries), one point a week.
    Q_INVOKABLE [[nodiscard]] QVariantList timestamps() const { return m_timestamps; }
    Q_INVOKABLE [[nodiscard]] QVariantList portfolioValues() const { return m_portfolioValues; }
    Q_INVOKABLE [[nodiscard]] QVariantList investedValues() const { return m_investedValues; }

    // Today, as "yyyy-MM-dd", to fill the date fields.
    Q_INVOKABLE [[nodiscard]] QString todayIso() const;
    // The index of an account (accounts.id) in accountNames, and of an asset
    // (investment_assets.id) in assets; -1 when there is none. The page of a
    // line selects its account and its asset with them.
    Q_INVOKABLE [[nodiscard]] int indexOfAccount(int accountId) const;
    Q_INVOKABLE [[nodiscard]] int indexOfAsset(int assetId) const;

    // The numbers are the text of the fields: "1234.5", "1 234,5" and
    // "0,00012345" are numbers. An empty fee is 0.
    // NOLINTBEGIN(bugprone-easily-swappable-parameters) — Q_INVOKABLE, called from QML with named fields
    // `category`: the name of an asset category (AccountController.
    // assetCategories), or empty.
    Q_INVOKABLE bool addAsset(const QString& name, const QString& dateIso, const QString& quantity,
                              const QString& unitPrice, const QString& fees, const QString& category);
    Q_INVOKABLE bool addTrade(int assetIndex, bool sell, const QString& dateIso, const QString& quantity,
                              const QString& unitPrice, const QString& fees);
    // NOLINTEND(bugprone-easily-swappable-parameters)
    Q_INVOKABLE bool renameAsset(int assetIndex, const QString& name);
    Q_INVOKABLE bool setAssetCategory(int assetIndex, const QString& category);
    Q_INVOKABLE bool removeAsset(int assetIndex);

    // The price update form: one row for each asset that has units and no online
    // prices (onlinePriceCount() gives the number of the others), [{ assetIndex, name, unitsText, priceText, marketSymbol }]
    // (the latest price; the code of the online link, or empty).
    Q_INVOKABLE [[nodiscard]] QVariantList priceRows() const;
    Q_INVOKABLE [[nodiscard]] int onlinePriceCount() const;
    // The other field of a row of the form: the value of the line for a unit
    // price, or the unit price for a value of the line. Empty when the text
    // is not a number.
    Q_INVOKABLE [[nodiscard]] QString valueForPrice(int assetIndex, const QString& unitPrice) const;
    Q_INVOKABLE [[nodiscard]] QString priceForValue(int assetIndex, const QString& value) const;
    // An online price as the text of a price field.
    Q_INVOKABLE [[nodiscard]] QString priceFieldText(double price) const;
    // Saves the prices of one date. `prices`: [{ assetIndex, price }], the
    // price as text; a row with an empty price is left out.
    Q_INVOKABLE bool setPrices(const QString& dateIso, const QVariantList& prices);

    // The operations of an asset, newest first:
    // [{ id, dateText, kindText, unitsText, priceText, amountText }]
    Q_INVOKABLE [[nodiscard]] QVariantList operations(int assetIndex) const;
    Q_INVOKABLE bool removeOperation(int operationId);
    // Every operation of the account (Investments → History), newest first:
    // [{ id, assetIndex, assetId, assetName, kind ("buy", "sell", "price"), kindText,
    //    dateIso, dateText, unitsText, priceText, feesText, amountText,
    //    amount, unitsField, priceField, feesField, linked }]. `amount`: the money
    // of the trade, below 0 for a buy. The *Field texts are the values for the edit form. `linked`: the asset follows online prices.
    Q_INVOKABLE [[nodiscard]] QVariantList accountOperations() const;
    // Changes one operation. `kind`: "buy", "sell" or "price" (a price stays
    // a price, a trade stays a trade).
    Q_INVOKABLE bool updateOperation(int operationId, const QString& kind, const QString& dateIso,
                                     const QString& quantity, const QString& unitPrice, const QString& fees);

    // ── Bulk import of the history (import/AssetHistoryImport.h) ────────────
    // The text of a file, for the import dialog (UTF-8, or Latin-1 when the
    // file is not UTF-8). Empty, with `error`, when the file cannot be read.
    Q_INVOKABLE QString readHistoryFile(const QUrl& fileUrl);
    // The preview of the text against the assets of the account:
    // { error, newCount, duplicateCount, errorCount, newAssets (names),
    //   rows: [{ line, dateText, asset, kindText, unitsText, priceText,
    //            feesText, status ("new", "duplicate", "error"), message,
    //            newAsset }] }
    Q_INVOKABLE [[nodiscard]] QVariantMap previewHistory(const QString& text) const;
    // Saves the new rows of the text (one SQL transaction). Refused when a
    // row has an error or there is no new row. `importResult` then says what
    // was added.
    Q_INVOKABLE bool importHistory(const QString& text);
    [[nodiscard]] QString importResult() const { return m_importResult; }

    Q_INVOKABLE void reload();

    // A number typed by the user: spaces removed, "," or "." as the decimal
    // separator. An empty text is 0. False when it is not a number.
    [[nodiscard]] static bool parseNumber(const QString& text, double& value);

signals:
    void changed();
    void errorChanged();

private:
    static constexpr int kPerfMonths = 12;
    static constexpr int kMaxChartMonths = 24;
    static constexpr int kChartStepDays = 7;

    void setError(const QString& message);
    // Rebuilds every figure from m_assets.
    void compute();
    [[nodiscard]] const Data::InvestmentAsset* assetAt(int index) const;

    QVector<int> m_accountIds;
    QVector<QString> m_accountCurrencies;
    QStringList m_accountNames;
    int m_currentIndex = -1;
    QVector<Data::InvestmentAsset> m_assets;
    QString m_currencySymbol;
    QString m_currencyCode;
    QString m_error;
    QString m_importResult;

    QVariantList m_kpis, m_assetRows, m_allocation;
    QVariantList m_timestamps, m_portfolioValues, m_investedValues;
    QVariantList m_perfGains, m_perfLosses;
    QStringList m_monthLabels;
    double m_perfMax = 1, m_perfMin = -1, m_valueMax = 1;
    double m_minTimeMs = 0, m_maxTimeMs = 0;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_INVESTMENTSCONTROLLER_H
