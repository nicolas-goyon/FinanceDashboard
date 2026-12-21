#include "MarketExplorerController.h"

#include "market/MarketDataProvider.h"
#include "market/MarketFormat.h"
#include "market/Watchlist.h"

#include <QDesktopServices>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kBillion = 1e9;

// A number typed in a filter: "," or "." as the decimal separator, spaces
// removed. False for an empty text or a text that is not a number.
bool parseLimit(const QString& text, double& value)
{
    QString clean = text;
    clean.remove(QLatin1Char(' ')).remove(QChar(0x202F)).remove(QChar(0x00A0));
    clean.replace(QLatin1Char(','), QLatin1Char('.'));
    if (clean.isEmpty()) {
        return false;
    }
    bool ok = false;
    value = QLocale::c().toDouble(clean, &ok);
    return ok && std::isfinite(value);
}

// The value of a column, for the order. NaN for a text column.
double sortValue(const Market::Quote& quote, const QString& key)
{
    if (key == QLatin1String("price")) { return quote.price; }
    if (key == QLatin1String("change")) { return quote.changePercent; }
    if (key == QLatin1String("volume")) { return quote.volume; }
    if (key == QLatin1String("marketCap")) { return quote.marketCap; }
    if (key == QLatin1String("pe")) { return quote.trailingPe; }
    if (key == QLatin1String("expense")) { return quote.expenseRatio; }
    if (key == QLatin1String("assets")) { return quote.netAssets; }
    if (key == QLatin1String("ytd")) { return quote.ytdReturn; }
    if (key == QLatin1String("weekChange")) { return quote.fiftyTwoWeekChangePercent; }
    return Market::kNoValue;
}

QVariantMap option(const QString& value, const QString& label)
{
    return QVariantMap{{"value", value}, {"label", label}};
}

} // namespace

MarketExplorerController::MarketExplorerController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::quotesReady, this, &MarketExplorerController::onQuotes);
    const QVector<Market::ListInfo> first = Market::provider().lists(m_assetClass);
    m_listId = first.isEmpty() ? QString() : first.first().id;
}

QVariantList MarketExplorerController::assetClasses() const
{
    QVariantList result;
    for (const auto assetClass : {Market::AssetClass::Etf, Market::AssetClass::Stock, Market::AssetClass::Fund,
                                  Market::AssetClass::Index, Market::AssetClass::Crypto}) {
        result.append(QVariantMap{{"key", Market::assetClassKey(assetClass)},
                                  {"label", assetClass == Market::AssetClass::Stock ? tr("Stocks")
                                            : assetClass == Market::AssetClass::Etf ? tr("ETFs")
                                            : assetClass == Market::AssetClass::Fund ? tr("Funds")
                                            : assetClass == Market::AssetClass::Index ? tr("Indices")
                                                                                      : tr("Crypto")}});
    }
    return result;
}

QString MarketExplorerController::listLabel(const QString& id) const
{
    if (id == QLatin1String("eu_etfs")) { return tr("European ETFs (PEA and others)"); }
    if (id == QLatin1String("most_actives_etfs")) { return tr("Most active (US)"); }
    if (id == QLatin1String("top_etfs_us")) { return tr("Best of the day (US)"); }
    if (id == QLatin1String("day_gainers_etfs")) { return tr("Day gainers (US)"); }
    if (id == QLatin1String("eu_stocks")) { return tr("Large European stocks"); }
    if (id == QLatin1String("most_actives")) { return tr("Most active (US)"); }
    if (id == QLatin1String("day_gainers")) { return tr("Day gainers (US)"); }
    if (id == QLatin1String("day_losers")) { return tr("Day losers (US)"); }
    if (id == QLatin1String("undervalued_large_caps")) { return tr("Undervalued large caps (US)"); }
    if (id == QLatin1String("growth_technology_stocks")) { return tr("Growth technology (US)"); }
    if (id == QLatin1String("top_mutual_funds")) { return tr("Top funds (US)"); }
    if (id == QLatin1String("solid_large_growth_funds")) { return tr("Large growth funds (US)"); }
    if (id == QLatin1String("world_indices")) { return tr("World indices"); }
    if (id == QLatin1String("all_cryptocurrencies_us")) { return tr("All cryptocurrencies"); }
    return id;
}

QVariantList MarketExplorerController::lists() const
{
    QVariantList result;
    for (const Market::ListInfo& list : Market::provider().lists(m_assetClass)) {
        result.append(QVariantMap{{"id", list.id}, {"label", listLabel(list.id)}});
    }
    return result;
}

QString MarketExplorerController::sourceName() const
{
    return Market::provider().sourceName();
}

QString MarketExplorerController::summary() const
{
    if (m_mode == QLatin1String("watchlist")) {
        return tr("Followed assets: %1").arg(m_quotes.size());
    }
    if (m_mode == QLatin1String("search")) {
        return tr("Search \"%1\": %2 result(s)").arg(m_searchText).arg(m_quotes.size());
    }
    if (m_total > m_quotes.size()) {
        return tr("%1 — %2 of %3 read").arg(listLabel(m_listId)).arg(m_quotes.size())
            .arg(QLocale().toString(m_total));
    }
    return tr("%1 — %2 asset(s)").arg(listLabel(m_listId)).arg(m_quotes.size());
}

bool MarketExplorerController::canLoadMore() const
{
    return m_mode == QLatin1String("list") && m_requestId == 0 && m_total > m_quotes.size();
}

// ── Navigation ───────────────────────────────────────────────────────────────

void MarketExplorerController::start()
{
    if (m_started) {
        return;
    }
    m_started = true;
    request();
}

void MarketExplorerController::selectAssetClass(const QString& key)
{
    Market::AssetClass assetClass = Market::AssetClass::Etf;
    if (!Market::assetClassFromKey(key, assetClass)) {
        return;
    }
    m_assetClass = assetClass;
    const QVector<Market::ListInfo> first = Market::provider().lists(m_assetClass);
    m_listId = first.isEmpty() ? QString() : first.first().id;
    m_mode = QStringLiteral("list");
    resetFilters();
    m_started = true;
    request();
}

void MarketExplorerController::selectList(const QString& id)
{
    m_listId = id;
    m_mode = QStringLiteral("list");
    m_started = true;
    request();
}

void MarketExplorerController::search(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    m_searchText = text.trimmed();
    m_mode = QStringLiteral("search");
    m_kindFilter.clear();
    m_started = true;
    request();
}

void MarketExplorerController::showWatchlist()
{
    m_mode = QStringLiteral("watchlist");
    m_kindFilter.clear();
    m_started = true;
    request();
}

void MarketExplorerController::refresh()
{
    m_started = true;
    request();
}

void MarketExplorerController::loadMore()
{
    if (!canLoadMore()) {
        return;
    }
    m_appending = true;
    m_error.clear();
    m_requestId = Market::provider().requestList(m_listId, static_cast<int>(m_quotes.size()));
    emit stateChanged();
}

void MarketExplorerController::request()
{
    m_appending = false;
    m_error.clear();
    m_quotes.clear();
    m_total = 0;
    if (m_mode == QLatin1String("search")) {
        m_requestId = Market::provider().requestSearch(m_searchText);
    } else if (m_mode == QLatin1String("watchlist")) {
        m_requestId = Market::provider().requestPrices(Watchlist::entries());
    } else {
        m_requestId = Market::provider().requestList(m_listId, 0);
    }
    apply();
    emit stateChanged();
}

void MarketExplorerController::onQuotes(int requestId, const QVector<Market::Quote>& quotes, int total,
                                        const QString& error)
{
    if (requestId != m_requestId) {
        return; // an answer to a request of another page, or an older one
    }
    m_requestId = 0;
    m_error = error;
    if (m_appending) {
        // A page can repeat rows of the previous one when the list moved.
        for (const Market::Quote& quote : quotes) {
            if (findQuote(quote.symbol) == nullptr) {
                m_quotes.append(quote);
            }
        }
    } else {
        m_quotes = quotes;
    }
    m_total = std::max(total, static_cast<int>(m_quotes.size()));
    m_appending = false;
    apply();
    emit stateChanged();
}

const Market::Quote* MarketExplorerController::findQuote(const QString& symbol) const
{
    for (const Market::Quote& quote : m_quotes) {
        if (quote.symbol == symbol) {
            return &quote;
        }
    }
    return nullptr;
}

// ── Filters ──────────────────────────────────────────────────────────────────

void MarketExplorerController::setFilterText(QString& field, const QString& value)
{
    if (field == value) {
        return;
    }
    field = value;
    apply();
    emit filtersChanged();
}

void MarketExplorerController::setTextFilter(const QString& value) { setFilterText(m_textFilter, value); }
void MarketExplorerController::setExchangeFilter(const QString& value) { setFilterText(m_exchangeFilter, value); }
void MarketExplorerController::setCurrencyFilter(const QString& value) { setFilterText(m_currencyFilter, value); }
void MarketExplorerController::setKindFilter(const QString& value) { setFilterText(m_kindFilter, value); }
void MarketExplorerController::setMinPrice(const QString& value) { setFilterText(m_minPrice, value); }
void MarketExplorerController::setMaxPrice(const QString& value) { setFilterText(m_maxPrice, value); }
void MarketExplorerController::setMaxPe(const QString& value) { setFilterText(m_maxPe, value); }
void MarketExplorerController::setMaxExpense(const QString& value) { setFilterText(m_maxExpense, value); }
void MarketExplorerController::setSortKey(const QString& value) { setFilterText(m_sortKey, value); }

void MarketExplorerController::setChangeFilter(const QString& value)
{
    const QString checked = value == QLatin1String("up") || value == QLatin1String("down") ? value
                                                                                           : QStringLiteral("all");
    setFilterText(m_changeFilter, checked);
}

void MarketExplorerController::setMinSizeBillions(double value)
{
    if (!std::isfinite(value) || value < 0) {
        value = 0;
    }
    if (value == m_minSizeBillions) {
        return;
    }
    m_minSizeBillions = value;
    apply();
    emit filtersChanged();
}

void MarketExplorerController::setSortDescending(bool value)
{
    if (value == m_sortDescending) {
        return;
    }
    m_sortDescending = value;
    apply();
    emit filtersChanged();
}

void MarketExplorerController::sortBy(const QString& key)
{
    if (key == m_sortKey) {
        m_sortDescending = !m_sortDescending;
    } else {
        m_sortKey = key;
        // A name goes A → Z first; a number, the largest first.
        m_sortDescending = key != QLatin1String("name");
    }
    apply();
    emit filtersChanged();
}

bool MarketExplorerController::filtersActive() const
{
    return !m_textFilter.isEmpty() || !m_exchangeFilter.isEmpty() || !m_currencyFilter.isEmpty()
        || !m_kindFilter.isEmpty() || m_changeFilter != QLatin1String("all") || !m_minPrice.isEmpty()
        || !m_maxPrice.isEmpty() || !m_maxPe.isEmpty() || !m_maxExpense.isEmpty() || m_minSizeBillions > 0;
}

void MarketExplorerController::resetFilters()
{
    m_textFilter.clear();
    m_exchangeFilter.clear();
    m_currencyFilter.clear();
    m_kindFilter.clear();
    m_changeFilter = QStringLiteral("all");
    m_minPrice.clear();
    m_maxPrice.clear();
    m_maxPe.clear();
    m_maxExpense.clear();
    m_minSizeBillions = 0;
    m_sortKey.clear();
    m_sortDescending = true;
    apply();
    emit filtersChanged();
}

void MarketExplorerController::apply()
{
    // The choices of the filters: the values of the rows read.
    QStringList exchanges;
    QStringList currencies;
    QVector<Market::AssetClass> kinds;
    for (const Market::Quote& quote : std::as_const(m_quotes)) {
        if (!quote.exchange.isEmpty() && !exchanges.contains(quote.exchange)) {
            exchanges.append(quote.exchange);
        }
        if (!quote.currency.isEmpty() && !currencies.contains(quote.currency)) {
            currencies.append(quote.currency);
        }
        if (!kinds.contains(quote.assetClass)) {
            kinds.append(quote.assetClass);
        }
    }
    exchanges.sort(Qt::CaseInsensitive);
    currencies.sort();
    m_exchangeOptions = {option(QString(), tr("All markets"))};
    for (const QString& exchange : std::as_const(exchanges)) {
        m_exchangeOptions.append(option(exchange, exchange));
    }
    m_currencyOptions = {option(QString(), tr("All currencies"))};
    for (const QString& currency : std::as_const(currencies)) {
        m_currencyOptions.append(option(currency, currency));
    }
    m_kindOptions = {option(QString(), tr("All kinds"))};
    for (const Market::AssetClass kind : std::as_const(kinds)) {
        m_kindOptions.append(option(Market::assetClassKey(kind), MarketFormat::assetClassLabel(kind)));
    }

    double minPrice = 0;
    double maxPrice = 0;
    double maxPe = 0;
    double maxExpense = 0;
    const bool hasMinPrice = parseLimit(m_minPrice, minPrice);
    const bool hasMaxPrice = parseLimit(m_maxPrice, maxPrice);
    const bool hasMaxPe = parseLimit(m_maxPe, maxPe);
    const bool hasMaxExpense = parseLimit(m_maxExpense, maxExpense);
    const QString text = m_textFilter.trimmed();

    QVector<const Market::Quote*> kept;
    for (const Market::Quote& quote : std::as_const(m_quotes)) {
        if (!text.isEmpty() && !quote.name.contains(text, Qt::CaseInsensitive)
            && !quote.symbol.contains(text, Qt::CaseInsensitive)) {
            continue;
        }
        if (!m_exchangeFilter.isEmpty() && quote.exchange != m_exchangeFilter) {
            continue;
        }
        if (!m_currencyFilter.isEmpty() && quote.currency != m_currencyFilter) {
            continue;
        }
        if (!m_kindFilter.isEmpty() && Market::assetClassKey(quote.assetClass) != m_kindFilter) {
            continue;
        }
        if (m_changeFilter == QLatin1String("up") && !(quote.changePercent > 0)) {
            continue;
        }
        if (m_changeFilter == QLatin1String("down") && !(quote.changePercent < 0)) {
            continue;
        }
        if (hasMinPrice && !(quote.price >= minPrice)) {
            continue;
        }
        if (hasMaxPrice && !(quote.price <= maxPrice)) {
            continue;
        }
        if (hasMaxPe && !(quote.trailingPe > 0 && quote.trailingPe <= maxPe)) {
            continue;
        }
        if (hasMaxExpense && !(quote.expenseRatio <= maxExpense)) {
            continue;
        }
        if (m_minSizeBillions > 0) {
            const double size = Market::hasValue(quote.marketCap) ? quote.marketCap : quote.netAssets;
            if (!(size >= m_minSizeBillions * kBillion)) {
                continue;
            }
        }
        kept.append(&quote);
    }

    if (!m_sortKey.isEmpty()) {
        const QString key = m_sortKey;
        const bool descending = m_sortDescending;
        std::stable_sort(kept.begin(), kept.end(), [&key, descending](const Market::Quote* a, const Market::Quote* b) {
            if (key == QLatin1String("name")) {
                const int order = a->name.compare(b->name, Qt::CaseInsensitive);
                return descending ? order > 0 : order < 0;
            }
            const double va = sortValue(*a, key);
            const double vb = sortValue(*b, key);
            // The rows with no value go last, in both directions.
            if (!Market::hasValue(va) || !Market::hasValue(vb)) {
                return Market::hasValue(va) && !Market::hasValue(vb);
            }
            return descending ? va > vb : va < vb;
        });
    }

    const QStringList watched = [] {
        QStringList symbols;
        for (const Market::Quote& quote : Watchlist::entries()) {
            symbols.append(quote.symbol);
        }
        return symbols;
    }();
    m_rows.clear();
    for (const Market::Quote* quote : std::as_const(kept)) {
        m_rows.append(QVariantMap{
            {"symbol", quote->symbol},
            {"name", quote->name},
            {"kindLabel", MarketFormat::assetClassLabel(quote->assetClass)},
            {"exchange", quote->exchange},
            {"currency", quote->currency},
            {"priceText", MarketFormat::price(quote->price, quote->currency)},
            {"changeText", MarketFormat::percent(quote->changePercent)},
            {"changeTone", MarketFormat::tone(quote->changePercent)},
            {"volumeText", MarketFormat::compact(quote->volume)},
            {"marketCapText", MarketFormat::compact(quote->marketCap)},
            {"peText", MarketFormat::ratio(quote->trailingPe)},
            {"yieldText", MarketFormat::plainPercent(quote->dividendYield)},
            {"expenseText", MarketFormat::plainPercent(quote->expenseRatio)},
            {"assetsText", MarketFormat::compact(quote->netAssets)},
            {"ytdText", MarketFormat::percent(quote->ytdReturn)},
            {"ytdTone", MarketFormat::tone(quote->ytdReturn)},
            {"weekChangeText", MarketFormat::percent(quote->fiftyTwoWeekChangePercent)},
            {"weekChangeTone", MarketFormat::tone(quote->fiftyTwoWeekChangePercent)},
            {"watched", watched.contains(quote->symbol)},
        });
    }
    emit rowsChanged();
}

// ── Watchlist and pages ──────────────────────────────────────────────────────

bool MarketExplorerController::isWatched(const QString& symbol) const
{
    return Watchlist::contains(symbol);
}

void MarketExplorerController::toggleWatched(const QString& symbol)
{
    if (Watchlist::contains(symbol)) {
        Watchlist::remove(symbol);
        if (m_mode == QLatin1String("watchlist")) {
            m_quotes.removeIf([&symbol](const Market::Quote& quote) { return quote.symbol == symbol; });
            m_total = static_cast<int>(m_quotes.size());
        }
    } else if (const Market::Quote* quote = findQuote(symbol)) {
        Watchlist::add(*quote);
    }
    apply();
}

void MarketExplorerController::refreshWatched()
{
    if (m_mode == QLatin1String("watchlist")) {
        request();
        return;
    }
    apply();
}

void MarketExplorerController::openSourcePage() const
{
    const Market::MarketDataProvider& source = Market::provider();
    if (m_mode == QLatin1String("search")) {
        QDesktopServices::openUrl(source.searchPageUrl(m_searchText));
    } else if (m_mode == QLatin1String("list")) {
        QDesktopServices::openUrl(source.listPageUrl(m_listId));
    } else {
        QDesktopServices::openUrl(source.assetClassPageUrl(m_assetClass));
    }
}

void MarketExplorerController::openAssetPage(const QString& symbol) const
{
    // Only a page of the source, for a code of the rows.
    if (findQuote(symbol) != nullptr) {
        QDesktopServices::openUrl(Market::provider().assetPageUrl(symbol));
    }
}
