#ifndef FINANCEDASHBOARD_MODELS_INVESTMENT_H
#define FINANCEDASHBOARD_MODELS_INVESTMENT_H

#include "models/AssetProfile.h"

#include <QDate>
#include <QString>
#include <QVector>

#include <cstdint>

// ── Data::InvestmentAsset / Data::AssetOperation ────────────────────────────
//
// The assets of an investment account: the shares, ETFs or funds that it
// holds. The rows of the `investment_assets` and `asset_operations` tables
// (db/tables/InvestmentAssetsTable.h, db/tables/AssetOperationsTable.h).
// `id` is the SQLite row id (-1 for a row that is not saved yet).
//
// The name of an asset is free text. An asset can have a link to an asset of
// the market data source (MarketLink). The value of an asset comes from
// the operations that the user enters: the buys and the sells give the number
// of units, and the price updates give the value of a unit. The calculations
// are in calc/InvestmentCalc.h.

namespace Data {

enum class AssetOperationKind : std::uint8_t {
    Buy,   // units bought at unitPrice, plus fees
    Sell,  // units sold at unitPrice, minus fees
    Price, // the value of one unit on the date (quantity and fees are 0)
};

// The text of a kind in the database: "buy", "sell", "price".
[[nodiscard]] inline QString assetOperationKindToDb(AssetOperationKind kind)
{
    switch (kind) {
    case AssetOperationKind::Buy: return QStringLiteral("buy");
    case AssetOperationKind::Sell: return QStringLiteral("sell");
    case AssetOperationKind::Price: return QStringLiteral("price");
    }
    return QStringLiteral("price");
}

// False when `text` is not a kind of the database.
[[nodiscard]] inline bool assetOperationKindFromDb(const QString& text, AssetOperationKind& kind)
{
    if (text == QLatin1String("buy")) { kind = AssetOperationKind::Buy; return true; }
    if (text == QLatin1String("sell")) { kind = AssetOperationKind::Sell; return true; }
    if (text == QLatin1String("price")) { kind = AssetOperationKind::Price; return true; }
    return false;
}

struct AssetOperation {
    int    id = -1;
    int    assetId = -1;
    QDate  date;
    AssetOperationKind kind = AssetOperationKind::Price;
    double quantity = 0;  // units, up to 8 decimals (InvestmentCalc::kQuantityDecimals)
    double unitPrice = 0; // in the currency of the account, up to 6 decimals
    double fees = 0;      // in the currency of the account, to the cent
    // The internal transfer that paid this buy, or that this sell paid: the
    // `transferId` of its transaction (models/Transaction.h). 0: no link.
    int    transferId = 0;
};

// A buy or a sell with its asset, for the internal transfers.
struct AssetTrade {
    AssetOperation operation;
    int     accountId = -1;
    QString assetName;
};

// The asset of the market data source (market/MarketDataProvider.h) that an
// asset is linked to. An empty `symbol`: no link.
struct MarketLink {
    QString symbol;   // the code of the source, e.g. "CW8.PA"
    QString name;     // its name on the source
    QString currency; // the currency of its price, as the source writes it ("EUR", "GBp")

    [[nodiscard]] bool isSet() const { return !symbol.isEmpty(); }
};

// The price of one unit on a date.
struct DatedPrice {
    QDate  date;
    double price = 0;

    [[nodiscard]] bool operator==(const DatedPrice& other) const { return date == other.date && price == other.price; }
};

struct InvestmentAsset {
    int     id = -1;
    int     accountId = -1;
    QString name;
    // The name of its category (asset_categories), or empty. Stored as text,
    // as the type of an account: a rename changes the assets too.
    QString category;
    MarketLink market;
    AssetProfile profile;
    QVector<AssetOperation> operations; // oldest first
    // The daily online prices of a linked asset, in the currency of the
    // account, oldest first (db/tables/AssetOnlinePricesTable.h). They come
    // before the prices of `operations` (InvestmentCalc::positionAt()).
    QVector<DatedPrice> onlinePrices;
};

// A category of assets (ETF, Stocks, Crypto, Metals, …): a DB-managed list
// (`asset_categories`, db/tables/AssetCategoriesTable.h).
struct AssetCategory {
    int     id = -1;
    QString name;
};

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_INVESTMENT_H
