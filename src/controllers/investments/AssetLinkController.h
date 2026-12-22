#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETLINKCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETLINKCONTROLLER_H

#include "market/MarketTypes.h"

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── AssetLinkController ───────────────────────────────────────────────────────
//
// The link between an asset of an investment account and an asset of the
// market data source (Market::provider(), Yahoo Finance). It backs
// qml/components/AssetLinkDialog.qml, and the online prices of the "Update
// the values" form of qml/pages/InvestmentsPage.qml.
//
//   - search(): the assets of the source whose name or code matches a text,
//     of every kind or of one kind (`kinds`).
//     The indices are left out: they have no unit to hold.
//   - choose(): one result. The source gives no currency with a search, so
//     the price history of the asset is read for its currency and its price.
//   - link() / unlink(): writes the link in the database.
//   - fetchPrices(): the prices of linked assets on a date, converted to the
//     currency of the account with the exchange rate of that date
//     (market/CurrencyConversion.h). Nothing is saved: the user saves the form.
//
// The network is called only by search(), choose() and fetchPrices(), each
// one after a click.
class AssetLinkController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)
    // The kinds that search() takes: [{ value, label }], "" for every kind.
    Q_PROPERTY(QVariantList kinds READ kinds CONSTANT)
    // A search is running.
    Q_PROPERTY(bool searching READ searching NOTIFY changed)
    // The last search has its answer (an empty `results` is then "no asset").
    Q_PROPERTY(bool searched READ searched NOTIFY changed)
    // [{ symbol, name, kindLabel, exchange, unitText, priceText,
    // sourcePriceText }]. `unitText`: the weight of metal that the price is for
    // ("for 1 gram"), else empty. `priceText`: in the currency given to
    // search(), and `sourcePriceText` is then the price of the source in its
    // own currency. With the same currency, or before the exchange rate
    // arrives, `priceText` is the price of the source and `sourcePriceText` is
    // empty.
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    // The result that the user chose: { symbol, name, exchange, currency,
    // priceText, sourcePriceText }, empty before choose(). `currency` and the
    // prices are empty until the source answers.
    Q_PROPERTY(QVariantMap chosen READ chosen NOTIFY changed)
    // The chosen asset has its currency: link() can save it.
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // The currency of the chosen asset is being read.
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    // The message of the last call or write that failed.
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // fetchPrices() is running.
    Q_PROPERTY(bool fetching READ fetching NOTIFY changed)

public:
    explicit AssetLinkController(QObject* parent = nullptr);

    [[nodiscard]] QString sourceName() const;
    [[nodiscard]] QVariantList kinds() const;
    [[nodiscard]] bool searching() const { return m_searchId != 0; }
    [[nodiscard]] bool searched() const { return m_searched; }
    [[nodiscard]] QVariantList results() const { return m_results; }
    [[nodiscard]] QVariantMap chosen() const { return m_chosen; }
    [[nodiscard]] bool ready() const { return m_ready; }
    [[nodiscard]] bool checking() const { return m_checkId != 0; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] bool fetching() const { return !m_priceRequests.isEmpty() || !m_rateRequests.isEmpty(); }

    // Forgets the search, the choice and the prices asked; a late answer is
    // ignored.
    Q_INVOKABLE void reset();
    // `kind`: the value of a row of `kinds`. `currency`: the one to show the
    // prices in (the currency of the account), empty for the one of the source.
    Q_INVOKABLE void search(const QString& text, const QString& kind, const QString& currency = QString());
    Q_INVOKABLE void choose(int resultIndex);
    // `assetId`: the database id of the asset (the `id` of a row of
    // InvestmentsController.assets).
    Q_INVOKABLE bool link(int assetId);
    Q_INVOKABLE bool unlink(int assetId);
    // `symbols`: the codes of the linked assets. `dateIso`: "yyyy-MM-dd", today
    // or before (else `error`). `currency`: the currency of the account. The
    // answer is pricesReady().
    Q_INVOKABLE void fetchPrices(const QStringList& symbols, const QString& dateIso, const QString& currency);
    // The page of an asset on the source, in the browser of the user.
    Q_INVOKABLE void openAssetPage(const QString& symbol) const;

signals:
    void changed();
    // `prices`: the code → { price, detail }: the price in the currency of the
    // account, and the price and the rate that it comes from ("189,10 USD ·
    // 1 EUR = 1,0842 USD · 22/12/2026"). A code with no price, or with no
    // rate, is not there.
    void pricesReady(const QVariantMap& prices);

private:
    void onQuotes(int requestId, const QVector<Market::Quote>& quotes, int total, const QString& error);
    void onDayPrice(int requestId, const Market::DayPrice& price, const QString& error);
    // The rates that the prices need, then pricesReady().
    void requestRates();
    void finishPrices();
    // Asks for the rates of today that convert the prices of the search.
    void requestSearchRates(const QStringList& currencies);
    // Writes `results` and the prices of `chosen` with the rates known.
    void showSearchPrices();
    void setPrice(QVariantMap& row, double price, const QString& currency) const;
    void onHistory(int requestId, const Market::History& history, const QString& error);

    int m_searchId = 0;
    int m_checkId = 0;
    bool m_searched = false;
    bool m_ready = false;
    QVariantList m_results;
    QVariantMap m_chosen;
    QString m_error;

    // The prices of the search, in the currency of the source, and the rates.
    QVector<Market::Quote> m_quotes;
    double m_chosenPrice = Market::kNoValue;
    QString m_searchCurrency;
    QHash<int, QString> m_searchRateRequests; // request id → currency
    QHash<QString, double> m_searchPerEuro;

    // fetchPrices(): the requests that run (request id → code, or currency),
    // and their answers.
    QHash<int, QString> m_priceRequests;
    QHash<int, QString> m_rateRequests;
    QDate m_priceDate;
    QString m_priceCurrency;
    QHash<QString, Market::DayPrice> m_dayPrices;
    QHash<QString, double> m_perEuro;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETLINKCONTROLLER_H
