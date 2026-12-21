#ifndef FINANCEDASHBOARD_MARKET_WATCHLIST_H
#define FINANCEDASHBOARD_MARKET_WATCHLIST_H

#include "market/MarketTypes.h"

#include <QString>
#include <QVector>

// ── Watchlist — the assets that the user follows ─────────────────────────────
//
// The "Followed" list of the market explorer: a star on an asset adds it. Kept
// in the settings of this computer (QSettings, group "market/watchlist"), not
// in the database: it is a preference, as the theme, not financial data. Only
// the code, the name, the kind, the market and the currency are kept; the
// prices come from the source each time.

namespace Watchlist {

[[nodiscard]] QVector<Market::Quote> entries();
[[nodiscard]] bool contains(const QString& symbol);
// Adds the asset at the end, or does nothing when it is there.
void add(const Market::Quote& quote);
void remove(const QString& symbol);

} // namespace Watchlist

#endif // FINANCEDASHBOARD_MARKET_WATCHLIST_H
