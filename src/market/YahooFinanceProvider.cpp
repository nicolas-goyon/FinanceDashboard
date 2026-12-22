#include "market/YahooFinanceProvider.h"

#include "market/YahooFinance.h"

#include <QCoreApplication>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace {
constexpr int kHttpOk = 200;
constexpr int kHttpNotFound = 404;
constexpr int kHttpTooManyRequests = 429;
constexpr int kMsPerSecond = 1000;
} // namespace

namespace Market {

MarketDataProvider& provider()
{
    // A child of the application: deleted with it, after the pages.
    static QPointer<YahooFinanceProvider> instance;
    if (instance == nullptr) {
        instance = new YahooFinanceProvider(QCoreApplication::instance());
    }
    return *instance;
}

} // namespace Market

YahooFinanceProvider::YahooFinanceProvider(QObject* parent)
    : Market::MarketDataProvider(parent)
{
}

QString YahooFinanceProvider::sourceName() const
{
    return QString::fromLatin1(YahooFinance::kSourceName);
}

QVector<Market::ListInfo> YahooFinanceProvider::lists(Market::AssetClass assetClass) const
{
    QVector<Market::ListInfo> result;
    for (const YahooFinance::ListDefinition& list : YahooFinance::listsOf(assetClass)) {
        result.append(Market::ListInfo{list.id, list.assetClass, list.screener});
    }
    return result;
}

QUrl YahooFinanceProvider::assetPageUrl(const QString& symbol) const
{
    return YahooFinance::quotePageUrl(symbol);
}

QUrl YahooFinanceProvider::historyPageUrl(const QString& symbol) const
{
    return YahooFinance::historyPageUrl(symbol);
}

QUrl YahooFinanceProvider::listPageUrl(const QString& listId) const
{
    return YahooFinance::listPageUrl(listId);
}

QUrl YahooFinanceProvider::assetClassPageUrl(Market::AssetClass assetClass) const
{
    return YahooFinance::assetClassPageUrl(assetClass);
}

QUrl YahooFinanceProvider::searchPageUrl(const QString& text) const
{
    return YahooFinance::searchPageUrl(text);
}

// ── Requests ─────────────────────────────────────────────────────────────────

int YahooFinanceProvider::requestList(const QString& listId, int start)
{
    const int id = ++m_lastId;
    const YahooFinance::ListDefinition* list = YahooFinance::findList(listId);
    if (list == nullptr) {
        QTimer::singleShot(0, this, [this, id]() { emit quotesReady(id, {}, 0, tr("This list does not exist.")); });
        return id;
    }
    if (list->screener) {
        get(YahooFinance::screenerUrl(listId, std::max(0, start), YahooFinance::kScreenerPageSize),
            [this, id](const QByteArray& body, const QString& error) {
                if (!error.isEmpty()) {
                    emit quotesReady(id, {}, 0, error);
                    return;
                }
                QVector<Market::Quote> quotes;
                int total = 0;
                QString parseError;
                if (!YahooFinance::parseScreener(body, quotes, total, parseError)) {
                    qWarning().noquote() << "[YahooFinance] screener:" << parseError;
                    emit quotesReady(id, {}, 0, tr("The answer of Yahoo Finance cannot be read."));
                    return;
                }
                emit quotesReady(id, quotes, total, QString());
            });
        return id;
    }
    // A list of the app: the names come from YahooFinance::knownSymbols(),
    // the prices from spark.
    QVector<Market::Quote> quotes;
    for (const YahooFinance::KnownSymbol& known : YahooFinance::knownSymbols(listId)) {
        Market::Quote quote;
        quote.symbol = known.symbol;
        quote.name = known.name;
        quote.currency = known.currency;
        quote.exchange = known.exchange;
        quote.assetClass = list->assetClass;
        quotes.append(quote);
    }
    const int total = static_cast<int>(quotes.size());
    addPricesThenEmit(id, quotes, total, false);
    return id;
}

int YahooFinanceProvider::requestSearch(const QString& text)
{
    const int id = ++m_lastId;
    const QString paris = YahooFinance::parisSymbol(text);
    get(YahooFinance::searchUrl(YahooFinance::searchText(text), kSearchCount), [this, id, paris, isin = YahooFinance::isIsin(text),
                                                                               metals = metalQuotes(YahooFinance::metalsOf(text))](const QByteArray& body, const QString& error) {
        if (!error.isEmpty()) {
            emit quotesReady(id, {}, 0, error);
            return;
        }
        QVector<Market::Quote> quotes;
        QString parseError;
        if (!YahooFinance::parseSearch(body, quotes, parseError)) {
            qWarning().noquote() << "[YahooFinance] search:" << parseError;
            emit quotesReady(id, {}, 0, tr("The answer of Yahoo Finance cannot be read."));
            return;
        }
        if (isin && !quotes.isEmpty()) {
            addMarketsThenEmit(id, quotes);
            return;
        }
        addParisThenEmit(id, metals + quotes, paris);
    });
    return id;
}

Market::PriceUnit YahooFinanceProvider::priceUnit(const QString& symbol) const
{
    return YahooFinance::priceUnit(symbol);
}

QString YahooFinanceProvider::metalName(YahooFinance::Metal metal)
{
    switch (metal) {
    case YahooFinance::Metal::Gold: return tr("Gold (XAU)");
    case YahooFinance::Metal::GoldFuture: return tr("Gold (futures contract)");
    case YahooFinance::Metal::Silver: return tr("Silver (XAG, futures contract)");
    case YahooFinance::Metal::Platinum: return tr("Platinum (XPT, futures contract)");
    case YahooFinance::Metal::Palladium: return tr("Palladium (XPD, futures contract)");
    }
    return {};
}

QVector<Market::Quote> YahooFinanceProvider::metalQuotes(const QVector<YahooFinance::MetalSymbol>& metals)
{
    QVector<Market::Quote> quotes;
    for (const YahooFinance::MetalSymbol& metal : metals) {
        Market::Quote quote;
        quote.symbol = metal.symbol;
        quote.name = metalName(metal.metal);
        quote.assetClass = Market::AssetClass::Metal;
        quote.currency = QStringLiteral("USD");
        quotes.append(quote);
    }
    return quotes;
}

void YahooFinanceProvider::addMarketsThenEmit(int requestId, const QVector<Market::Quote>& quotes)
{
    get(YahooFinance::searchUrl(quotes.first().name, kSearchCount),
        [this, requestId, quotes](const QByteArray& body, const QString& error) {
            QVector<Market::Quote> all = quotes;
            QVector<Market::Quote> found;
            QString parseError;
            if (error.isEmpty() && YahooFinance::parseSearch(body, found, parseError)) {
                YahooFinance::addSameName(all, found);
            }
            addPricesThenEmit(requestId, all, static_cast<int>(all.size()), true);
        });
}

void YahooFinanceProvider::addParisThenEmit(int requestId, const QVector<Market::Quote>& quotes,
                                            const QString& parisSymbol)
{
    if (parisSymbol.isEmpty()) {
        addPricesThenEmit(requestId, quotes, static_cast<int>(quotes.size()), true);
        return;
    }
    get(YahooFinance::searchUrl(parisSymbol, kSearchCount),
        [this, requestId, quotes, parisSymbol](const QByteArray& body, const QString& error) {
            QVector<Market::Quote> all = quotes;
            QVector<Market::Quote> found;
            QString parseError;
            if (error.isEmpty() && YahooFinance::parseSearch(body, found, parseError)) {
                YahooFinance::putFirst(all, found, parisSymbol);
            }
            addPricesThenEmit(requestId, all, static_cast<int>(all.size()), true);
        });
}

int YahooFinanceProvider::requestSearchOf(const QString& text, Market::AssetClass assetClass)
{
    if (assetClass == Market::AssetClass::Metal) {
        const int metalId = ++m_lastId;
        const QVector<YahooFinance::MetalSymbol> named = YahooFinance::metalsOf(text);
        const QVector<Market::Quote> quotes = metalQuotes(named.isEmpty() ? YahooFinance::metals() : named);
        addPricesThenEmit(metalId, quotes, static_cast<int>(quotes.size()), true);
        return metalId;
    }
    // An ISIN is one asset, so its kind does not matter.
    if (YahooFinance::isIsin(text)) {
        return requestSearch(text);
    }
    const int id = ++m_lastId;
    const QString searched = YahooFinance::searchText(text);
    const QString paris = assetClass == Market::AssetClass::Crypto ? QString() : YahooFinance::parisSymbol(text);
    get(YahooFinance::lookupUrl(searched, assetClass, kLookupCount),
        [this, id, searched, paris, assetClass](const QByteArray& body, const QString& error) {
            if (!error.isEmpty()) {
                emit quotesReady(id, {}, 0, error);
                return;
            }
            QVector<Market::Quote> quotes;
            QString parseError;
            if (!YahooFinance::parseLookup(body, quotes, parseError)) {
                qWarning().noquote() << "[YahooFinance] lookup:" << parseError;
                emit quotesReady(id, {}, 0, tr("The answer of Yahoo Finance cannot be read."));
                return;
            }
            if (paris.isEmpty()) {
                addNamesThenEmit(id, quotes, searched);
                return;
            }
            get(YahooFinance::lookupUrl(paris, assetClass, kLookupCount),
                [this, id, quotes, searched, paris](const QByteArray& parisBody, const QString& parisError) {
                    QVector<Market::Quote> all = quotes;
                    QVector<Market::Quote> found;
                    QString ignored;
                    if (parisError.isEmpty() && YahooFinance::parseLookup(parisBody, found, ignored)) {
                        YahooFinance::putFirst(all, found, paris);
                    }
                    addNamesThenEmit(id, all, searched);
                });
        });
    return id;
}

void YahooFinanceProvider::addNamesThenEmit(int requestId, const QVector<Market::Quote>& quotes, const QString& text)
{
    if (quotes.isEmpty()) {
        emit quotesReady(requestId, quotes, 0, QString());
        return;
    }
    get(YahooFinance::searchUrl(text, kSearchCount),
        [this, requestId, quotes](const QByteArray& body, const QString& error) {
            QVector<Market::Quote> all = quotes;
            QVector<Market::Quote> named;
            QString ignored;
            if (error.isEmpty() && YahooFinance::parseSearch(body, named, ignored)) {
                YahooFinance::takeNames(all, named);
            }
            // The lookup gives no currency.
            addPricesThenEmit(requestId, all, static_cast<int>(all.size()), true);
        });
}

int YahooFinanceProvider::requestHistory(const QString& symbol, Market::Range range)
{
    const int id = ++m_lastId;
    get(YahooFinance::chartUrl(symbol, range), [this, id, symbol](const QByteArray& body, const QString& error) {
        if (!error.isEmpty()) {
            emit historyReady(id, {}, error);
            return;
        }
        Market::History history;
        QString parseError;
        if (!YahooFinance::parseChart(body, history, parseError)) {
            qWarning().noquote() << "[YahooFinance] chart:" << parseError;
            emit historyReady(id, {}, tr("Yahoo Finance has no history for this asset."));
            return;
        }
        YahooFinance::toUnit(history, symbol);
        for (const YahooFinance::MetalSymbol& metal : YahooFinance::metals()) {
            if (metal.symbol == symbol) {
                history.name = metalName(metal.metal);
            }
        }
        emit historyReady(id, history, QString());
    });
    return id;
}

int YahooFinanceProvider::requestPrices(const QVector<Market::Quote>& quotes)
{
    const int id = ++m_lastId;
    if (quotes.isEmpty()) {
        QTimer::singleShot(0, this, [this, id]() { emit quotesReady(id, {}, 0, QString()); });
        return id;
    }
    addPricesThenEmit(id, quotes, static_cast<int>(quotes.size()), true);
    return id;
}

int YahooFinanceProvider::requestDayPrice(const QString& symbol, const QDate& date)
{
    const int id = ++m_lastId;
    get(YahooFinance::dayChartUrl(symbol, date), [this, id, symbol, date](const QByteArray& body, const QString& error) {
        if (!error.isEmpty()) {
            emit dayPriceReady(id, {}, error);
            return;
        }
        Market::DayPrice price;
        QString parseError;
        if (!YahooFinance::parseDayPrice(body, date, price, parseError)) {
            qWarning().noquote() << "[YahooFinance] day price:" << parseError;
            emit dayPriceReady(id, {}, tr("Yahoo Finance has no price for %1 on this date.").arg(symbol));
            return;
        }
        price.symbol = symbol;
        price.price = YahooFinance::unitPrice(price.price, symbol);
        emit dayPriceReady(id, price, QString());
    });
    return id;
}

int YahooFinanceProvider::requestDayPrices(const QString& symbol, const QDate& from, const QDate& to)
{
    const int id = ++m_lastId;
    get(YahooFinance::daysChartUrl(symbol, from, to), [this, id, symbol, to](const QByteArray& body, const QString& error) {
        if (!error.isEmpty()) {
            emit dayPricesReady(id, {}, error);
            return;
        }
        Market::DayPrices prices;
        QString parseError;
        if (!YahooFinance::parseDayPrices(body, to, prices, parseError)) {
            qWarning().noquote() << "[YahooFinance] day prices:" << parseError;
            emit dayPricesReady(id, {}, tr("Yahoo Finance has no history for this asset."));
            return;
        }
        prices.symbol = symbol;
        for (Data::DatedPrice& price : prices.prices) {
            price.price = YahooFinance::unitPrice(price.price, symbol);
        }
        emit dayPricesReady(id, prices, QString());
    });
    return id;
}

QString YahooFinanceProvider::rateSymbol(const QString& currency) const
{
    return YahooFinance::rateSymbol(currency);
}

void YahooFinanceProvider::addPricesThenEmit(int requestId, QVector<Market::Quote> quotes, int total,
                                             bool keepWithoutPrices, qsizetype from)
{
    if (from >= quotes.size()) {
        emit quotesReady(requestId, quotes, total, QString());
        return;
    }
    QStringList symbols;
    for (qsizetype i = from; i < quotes.size() && symbols.size() < YahooFinance::kMaxSparkSymbols; ++i) {
        symbols.append(quotes.at(i).symbol);
    }
    const qsizetype next = from + symbols.size();
    get(YahooFinance::sparkUrl(symbols),
        [this, requestId, quotes, total, keepWithoutPrices, next](const QByteArray& body,
                                                                 const QString& error) mutable {
            QString parseError;
            if (error.isEmpty() && YahooFinance::parseSpark(body, quotes, parseError)) {
                addPricesThenEmit(requestId, quotes, total, keepWithoutPrices, next);
                return;
            }
            if (!parseError.isEmpty()) {
                qWarning().noquote() << "[YahooFinance] spark:" << parseError;
            }
            if (keepWithoutPrices) {
                emit quotesReady(requestId, quotes, total, QString());
            } else {
                emit quotesReady(requestId, {}, 0,
                                 error.isEmpty() ? tr("The answer of Yahoo Finance cannot be read.") : error);
            }
        });
}

// ── Network ──────────────────────────────────────────────────────────────────

void YahooFinanceProvider::get(const QUrl& url, Done done)
{
    const QString key = url.toString(QUrl::FullyEncoded);
    const auto cached = m_cache.constFind(key);
    if (cached != m_cache.constEnd()
        && cached->time.secsTo(QDateTime::currentDateTimeUtc()) < kCacheSeconds) {
        // Later, as an answer of the network: the caller has its id first.
        QTimer::singleShot(0, this, [done = std::move(done), body = cached->body]() { done(body, QString()); });
        return;
    }

    QNetworkRequest request(url);
    // Yahoo refuses some calls with no browser name ("Too Many Requests").
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Mozilla/5.0 (compatible; FinanceDashboard/%1)")
                          .arg(QCoreApplication::applicationVersion()));
    // Else Qt sends the language of the computer.
    request.setRawHeader("Accept-Language", "en");
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    // A redirect stays on query1.finance.yahoo.com.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setTransferTimeout(kTimeoutMs);

    QNetworkReply* reply = m_network.get(request);
    // An answer larger than kMaxAnswerBytes is not an answer of the API.
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 /*total*/) {
        if (received > kMaxAnswerBytes) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, url, done = std::move(done)]() { finish(reply, url, done); });
}

void YahooFinanceProvider::finish(QNetworkReply* reply, const QUrl& url, const Done& done)
{
    reply->deleteLater();
    const QVariant statusValue = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    const int status = statusValue.isValid() ? statusValue.toInt() : 0;
    // Yahoo answers 404 with a JSON error for an unknown code: the parser
    // reads its message.
    if (reply->error() != QNetworkReply::NoError && status != kHttpNotFound) {
        const QString message = errorText(reply, status);
        qWarning().noquote() << "[YahooFinance]" << url.path() << status << reply->errorString();
        done(QByteArray(), message);
        return;
    }
    const QByteArray body = reply->readAll();
    if (status == kHttpOk) {
        if (m_cache.size() >= kMaxCacheEntries) {
            m_cache.clear();
        }
        m_cache.insert(url.toString(QUrl::FullyEncoded), CacheEntry{QDateTime::currentDateTimeUtc(), body});
    }
    done(body, QString());
}

QString YahooFinanceProvider::errorText(QNetworkReply* reply, int status) const
{
    if (status == kHttpTooManyRequests) {
        return tr("Yahoo Finance refuses too many requests for now. Try again in a few minutes.");
    }
    if (reply->error() == QNetworkReply::OperationCanceledError || reply->error() == QNetworkReply::TimeoutError) {
        return tr("Yahoo Finance did not answer within %1 seconds. Try again later.").arg(kTimeoutMs / kMsPerSecond);
    }
    if (status != 0) {
        return tr("Yahoo Finance answered with the status %1.").arg(status);
    }
    return tr("Yahoo Finance could not be reached. Check the internet connection.");
}
