#ifndef FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETEXPLORERCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETEXPLORERCONTROLLER_H

#include "market/MarketTypes.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

// ── MarketExplorerController ──────────────────────────────────────────────────
//
// Backs the list of qml/pages/MarketExplorerPage.qml (Investments → Explore
// the markets): the assets of the source (Market::provider(), Yahoo Finance)
// by kind (stocks, ETFs, funds, indices, crypto), in three modes:
//   - "list":      a list of the source or of the app ("Most active", "European
//                  ETFs"…), with more rows on request for a long list;
//   - "search":    the assets whose name or code matches a text, every kind;
//   - "watchlist": the assets that the user follows (market/Watchlist.h).
//
// The filters and the order apply to the rows already read, with no new call:
// a text in the name or the code, the market, the currency, the change of the
// day, a price range, and filters of the kind (market capitalization and P/E
// for stocks, fees and assets for ETFs and funds, the kind for a search).
// A row that has no value for a number filter is left out by that filter.
//
// Nothing calls the network before the page calls start().
class MarketExplorerController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // [{ key, label }]: the tabs, in order.
    Q_PROPERTY(QVariantList assetClasses READ assetClasses CONSTANT)
    Q_PROPERTY(QString assetClass READ assetClass NOTIFY stateChanged)
    // "list", "search" or "watchlist".
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    // [{ id, label }]: the lists of the current kind.
    Q_PROPERTY(QVariantList lists READ lists NOTIFY stateChanged)
    Q_PROPERTY(QString listId READ listId NOTIFY stateChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)
    // What the rows are, e.g. "Most active — 100 of 2 974".
    Q_PROPERTY(QString summary READ summary NOTIFY rowsChanged)
    Q_PROPERTY(bool canLoadMore READ canLoadMore NOTIFY stateChanged)

    // The rows after the filters and the order:
    // [{ symbol, name, kindLabel, exchange, currency, priceText, changeText,
    //    changeTone, volumeText, marketCapText, peText, yieldText, expenseText,
    //    assetsText, ytdText, weekChangeText, weekChangeTone, watched }]
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY rowsChanged)
    Q_PROPERTY(int loadedCount READ loadedCount NOTIFY rowsChanged)

    // The choices of the filters, from the rows read: [{ value, label }], the
    // first one is "All" (value "").
    Q_PROPERTY(QVariantList exchangeOptions READ exchangeOptions NOTIFY rowsChanged)
    Q_PROPERTY(QVariantList currencyOptions READ currencyOptions NOTIFY rowsChanged)
    Q_PROPERTY(QVariantList kindOptions READ kindOptions NOTIFY rowsChanged)

    // The filters.
    Q_PROPERTY(QString textFilter READ textFilter WRITE setTextFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString exchangeFilter READ exchangeFilter WRITE setExchangeFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString currencyFilter READ currencyFilter WRITE setCurrencyFilter NOTIFY filtersChanged)
    // A kind key ("etf"…) or "": the kind filter of a search or of the watchlist.
    Q_PROPERTY(QString kindFilter READ kindFilter WRITE setKindFilter NOTIFY filtersChanged)
    // "all", "up" or "down": the change of the day.
    Q_PROPERTY(QString changeFilter READ changeFilter WRITE setChangeFilter NOTIFY filtersChanged)
    // Texts of fields; empty: no limit.
    Q_PROPERTY(QString minPrice READ minPrice WRITE setMinPrice NOTIFY filtersChanged)
    Q_PROPERTY(QString maxPrice READ maxPrice WRITE setMaxPrice NOTIFY filtersChanged)
    Q_PROPERTY(QString maxPe READ maxPe WRITE setMaxPe NOTIFY filtersChanged)
    Q_PROPERTY(QString maxExpense READ maxExpense WRITE setMaxExpense NOTIFY filtersChanged)
    // The smallest market capitalization or net assets, in billions; 0: no limit.
    Q_PROPERTY(double minSizeBillions READ minSizeBillions WRITE setMinSizeBillions NOTIFY filtersChanged)
    // True when a filter is set (the "Reset" button).
    Q_PROPERTY(bool filtersActive READ filtersActive NOTIFY filtersChanged)

    // "name", "price", "change", "volume", "marketCap", "pe", "expense",
    // "assets", "ytd", "weekChange"; "" keeps the order of the source.
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY filtersChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY filtersChanged)

public:
    explicit MarketExplorerController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList assetClasses() const;
    [[nodiscard]] QString assetClass() const { return Market::assetClassKey(m_assetClass); }
    [[nodiscard]] QString mode() const { return m_mode; }
    [[nodiscard]] QVariantList lists() const;
    [[nodiscard]] QString listId() const { return m_listId; }
    [[nodiscard]] QString searchText() const { return m_searchText; }
    [[nodiscard]] bool loading() const { return m_requestId != 0; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QString sourceName() const;
    [[nodiscard]] QString summary() const;
    [[nodiscard]] bool canLoadMore() const;
    [[nodiscard]] QVariantList rows() const { return m_rows; }
    [[nodiscard]] int rowCount() const { return static_cast<int>(m_rows.size()); }
    [[nodiscard]] int loadedCount() const { return static_cast<int>(m_quotes.size()); }
    [[nodiscard]] QVariantList exchangeOptions() const { return m_exchangeOptions; }
    [[nodiscard]] QVariantList currencyOptions() const { return m_currencyOptions; }
    [[nodiscard]] QVariantList kindOptions() const { return m_kindOptions; }

    [[nodiscard]] QString textFilter() const { return m_textFilter; }
    void setTextFilter(const QString& value);
    [[nodiscard]] QString exchangeFilter() const { return m_exchangeFilter; }
    void setExchangeFilter(const QString& value);
    [[nodiscard]] QString currencyFilter() const { return m_currencyFilter; }
    void setCurrencyFilter(const QString& value);
    [[nodiscard]] QString kindFilter() const { return m_kindFilter; }
    void setKindFilter(const QString& value);
    [[nodiscard]] QString changeFilter() const { return m_changeFilter; }
    void setChangeFilter(const QString& value);
    [[nodiscard]] QString minPrice() const { return m_minPrice; }
    void setMinPrice(const QString& value);
    [[nodiscard]] QString maxPrice() const { return m_maxPrice; }
    void setMaxPrice(const QString& value);
    [[nodiscard]] QString maxPe() const { return m_maxPe; }
    void setMaxPe(const QString& value);
    [[nodiscard]] QString maxExpense() const { return m_maxExpense; }
    void setMaxExpense(const QString& value);
    [[nodiscard]] double minSizeBillions() const { return m_minSizeBillions; }
    void setMinSizeBillions(double value);
    [[nodiscard]] bool filtersActive() const;
    [[nodiscard]] QString sortKey() const { return m_sortKey; }
    void setSortKey(const QString& value);
    [[nodiscard]] bool sortDescending() const { return m_sortDescending; }
    void setSortDescending(bool value);

    // The first call to the source: the first list of the current kind.
    Q_INVOKABLE void start();
    // A tab: its first list.
    Q_INVOKABLE void selectAssetClass(const QString& key);
    Q_INVOKABLE void selectList(const QString& id);
    Q_INVOKABLE void search(const QString& text);
    Q_INVOKABLE void showWatchlist();
    // The next page of a long list.
    Q_INVOKABLE void loadMore();
    // Reads the current list, search or watchlist again (not from the cache
    // when it is older than the cache time).
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void resetFilters();
    // A click on a column header: that column, or the other direction.
    Q_INVOKABLE void sortBy(const QString& key);

    Q_INVOKABLE [[nodiscard]] bool isWatched(const QString& symbol) const;
    Q_INVOKABLE void toggleWatched(const QString& symbol);
    // The stars of the rows again, after a change on the page of an asset
    // (the watchlist itself is read again).
    Q_INVOKABLE void refreshWatched();

    // The pages of the source, in the browser of the user: the current list
    // (or the kind, or the search), and one asset.
    Q_INVOKABLE void openSourcePage() const;
    Q_INVOKABLE void openAssetPage(const QString& symbol) const;

signals:
    void stateChanged();
    void rowsChanged();
    void filtersChanged();

private:
    void request();
    void onQuotes(int requestId, const QVector<Market::Quote>& quotes, int total, const QString& error);
    void apply();
    void setFilterText(QString& field, const QString& value);
    [[nodiscard]] QString listLabel(const QString& id) const;
    [[nodiscard]] const Market::Quote* findQuote(const QString& symbol) const;

    Market::AssetClass m_assetClass = Market::AssetClass::Etf;
    QString m_mode = QStringLiteral("list");
    QString m_listId;
    QString m_searchText;
    bool m_started = false;
    int m_requestId = 0;
    bool m_appending = false;
    QString m_error;
    QVector<Market::Quote> m_quotes;
    int m_total = 0;

    QVariantList m_rows;
    QVariantList m_exchangeOptions, m_currencyOptions, m_kindOptions;

    QString m_textFilter, m_exchangeFilter, m_currencyFilter, m_kindFilter;
    QString m_changeFilter = QStringLiteral("all");
    QString m_minPrice, m_maxPrice, m_maxPe, m_maxExpense;
    double m_minSizeBillions = 0;
    QString m_sortKey;
    bool m_sortDescending = true;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETEXPLORERCONTROLLER_H
