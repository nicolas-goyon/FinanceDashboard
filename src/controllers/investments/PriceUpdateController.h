#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_PRICEUPDATECONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_PRICEUPDATECONTROLLER_H

#include "models/Investment.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── PriceUpdateController ────────────────────────────────────────────────────
//
// The "Update" tab of Investments (qml/pages/InvestmentUpdatePage.qml): the
// prices of the lines held in every investment account.
//   - The linked lines take the prices of the market data source
//     (OnlineHistoryController saves them): `onlineRows` says the last price
//     of each one, and whether it is the price of the last market day.
//   - The other lines need a price of the user: `manualRows`. The page sends
//     the prices that the user typed to preview() and to save(). Save writes
//     one price update a line, on one date (Database::setAssetPrices()).
//   - `history`: the dates of the last price updates of the user.
//
// `dueCount`: the lines of the user whose price is older than a week (the
// number on the tab).
class PriceUpdateController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // [{ assetId, accountId, name, subText, symbol, symbolSub, priceText,
    //    dateText, changeText, tone, valueText, upToDate, stateText }]
    Q_PROPERTY(QVariantList onlineRows READ onlineRows NOTIFY changed)
    // [{ assetId, accountId, name, subText, storedPriceText, storedDateText,
    //    stale, currencySymbol }]
    Q_PROPERTY(QVariantList manualRows READ manualRows NOTIFY changed)
    // [{ dateText, detailText, ageText }], newest first.
    Q_PROPERTY(QVariantList history READ history NOTIFY changed)
    Q_PROPERTY(int onlineUpToDate READ onlineUpToDate NOTIFY changed)
    Q_PROPERTY(int dueCount READ dueCount NOTIFY changed)
    Q_PROPERTY(bool hasAccounts READ hasAccounts NOTIFY changed)
    // The value of the lines held with the prices saved, by currency.
    Q_PROPERTY(QString storedValueText READ storedValueText NOTIFY changed)
    // The newest saved price of a line of the user ("19/12/2026"), or "".
    Q_PROPERTY(QString lastManualDateText READ lastManualDateText NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit PriceUpdateController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList onlineRows() const { return m_onlineRows; }
    [[nodiscard]] QVariantList manualRows() const { return m_manualRows; }
    [[nodiscard]] QVariantList history() const { return m_history; }
    [[nodiscard]] int onlineUpToDate() const { return m_onlineUpToDate; }
    [[nodiscard]] int dueCount() const { return m_dueCount; }
    [[nodiscard]] bool hasAccounts() const { return m_hasAccounts; }
    [[nodiscard]] QString storedValueText() const { return m_storedValueText; }
    [[nodiscard]] QString lastManualDateText() const { return m_lastManualDateText; }
    [[nodiscard]] QString error() const { return m_error; }

    // The last market day before `today`: the day whose price the source
    // gives (the day before, or the Friday before a weekend).
    [[nodiscard]] static QDate lastMarketDay(const QDate& today);

    Q_INVOKABLE [[nodiscard]] QString todayIso() const;
    // The value of the line for a unit price that the user types, and the
    // reverse, as text for a field ("" when the text is not a number).
    Q_INVOKABLE [[nodiscard]] QString valueFor(int assetId, const QString& unitPrice) const;
    Q_INVOKABLE [[nodiscard]] QString priceFor(int assetId, const QString& value) const;
    // The change of a typed price against the saved price: { text, tone }.
    Q_INVOKABLE [[nodiscard]] QVariantMap changeFor(int assetId, const QString& unitPrice) const;
    // `entries`: [{ assetId, price }] (an empty price: no change).
    // { valueText, deltaText, tone, count }: the value of the lines held with
    // these prices, its change, and the number of prices.
    Q_INVOKABLE [[nodiscard]] QVariantMap preview(const QVariantList& entries) const;
    // Saves the prices on `dateIso`. False (and `error`) when a price is not a
    // number, when there is none, or when the database refuses.
    Q_INVOKABLE bool save(const QString& dateIso, const QVariantList& entries);
    Q_INVOKABLE void reload();

signals:
    void changed();
    void errorChanged();

private:
    struct Line {
        Data::InvestmentAsset asset;
        int     accountId = -1;
        QString accountName;
        QString currency;
    };

    [[nodiscard]] const Line* lineOf(int assetId) const;
    // The prices of `entries` by asset; false when one is not a number.
    bool readEntries(const QVariantList& entries, QHash<int, double>& prices, QString* badName) const;
    void setError(const QString& error);

    QVector<Line> m_lines; // the lines held
    QVariantList m_onlineRows;
    QVariantList m_manualRows;
    QVariantList m_history;
    int     m_onlineUpToDate = 0;
    int     m_dueCount = 0;
    bool    m_hasAccounts = false;
    QString m_storedValueText;
    QString m_lastManualDateText;
    QString m_error;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_PRICEUPDATECONTROLLER_H
