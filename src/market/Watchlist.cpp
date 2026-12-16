#include "market/Watchlist.h"

#include <QSettings>

#include <algorithm>

namespace Watchlist {

namespace {

const QString kGroup = QStringLiteral("market/watchlist");
constexpr int kMaxEntries = 200;

void save(const QVector<Market::Quote>& quotes)
{
    QSettings settings;
    settings.remove(kGroup);
    settings.beginWriteArray(kGroup, static_cast<int>(quotes.size()));
    for (int i = 0; i < quotes.size(); ++i) {
        const Market::Quote& quote = quotes.at(i);
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("symbol"), quote.symbol);
        settings.setValue(QStringLiteral("name"), quote.name);
        settings.setValue(QStringLiteral("class"), Market::assetClassKey(quote.assetClass));
        settings.setValue(QStringLiteral("exchange"), quote.exchange);
        settings.setValue(QStringLiteral("currency"), quote.currency);
    }
    settings.endArray();
}

} // namespace

QVector<Market::Quote> entries()
{
    QSettings settings;
    const int size = std::min(settings.beginReadArray(kGroup), kMaxEntries);
    QVector<Market::Quote> quotes;
    for (int i = 0; i < size; ++i) {
        settings.setArrayIndex(i);
        Market::Quote quote;
        quote.symbol = settings.value(QStringLiteral("symbol")).toString().trimmed();
        if (quote.symbol.isEmpty()) {
            continue;
        }
        quote.name = settings.value(QStringLiteral("name")).toString();
        if (!Market::assetClassFromKey(settings.value(QStringLiteral("class")).toString(), quote.assetClass)) {
            quote.assetClass = Market::AssetClass::Other;
        }
        quote.exchange = settings.value(QStringLiteral("exchange")).toString();
        quote.currency = settings.value(QStringLiteral("currency")).toString();
        quotes.append(quote);
    }
    settings.endArray();
    return quotes;
}

bool contains(const QString& symbol)
{
    for (const Market::Quote& quote : entries()) {
        if (quote.symbol.compare(symbol, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

void add(const Market::Quote& quote)
{
    if (quote.symbol.trimmed().isEmpty() || contains(quote.symbol)) {
        return;
    }
    QVector<Market::Quote> quotes = entries();
    if (quotes.size() >= kMaxEntries) {
        return;
    }
    quotes.append(quote);
    save(quotes);
}

void remove(const QString& symbol)
{
    QVector<Market::Quote> quotes = entries();
    quotes.removeIf([&symbol](const Market::Quote& quote) {
        return quote.symbol.compare(symbol, Qt::CaseInsensitive) == 0;
    });
    save(quotes);
}

} // namespace Watchlist
