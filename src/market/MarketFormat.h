#ifndef FINANCEDASHBOARD_MARKET_MARKETFORMAT_H
#define FINANCEDASHBOARD_MARKET_MARKETFORMAT_H

#include "market/MarketTypes.h"

#include <QCoreApplication>
#include <QString>

// ── MarketFormat — the texts of the market explorer ─────────────────────────
//
// The numbers of the source, as the pages show them, in the language of the
// app: "—" for a number that the source does not give. The prices keep the
// currency of the asset (the source gives it): no conversion.
class MarketFormat
{
    Q_DECLARE_TR_FUNCTIONS(MarketFormat)

public:
    // "673,99 EUR", "0,1234 USD" (more decimals under 1), "8 012,95" with no
    // currency.
    [[nodiscard]] static QString price(double value, const QString& currency);
    // "for 1 gram", "for 1 ounce (31.1 g)"; empty for a unit of the asset.
    [[nodiscard]] static QString priceUnit(Market::PriceUnit unit);
    // "1 EUR = 1,0842 USD".
    [[nodiscard]] static QString euroRate(double perEuro, const QString& currency);
    // "+1,4 %" / "-0,3 %".
    [[nodiscard]] static QString percent(double value);
    // "0,07 %" with no sign (fees, yield).
    [[nodiscard]] static QString plainPercent(double value);
    // "2,96 T", "16,8 bn", "264 M", "12 345": a large number, short.
    [[nodiscard]] static QString compact(double value);
    // "12,3": a ratio (P/E).
    [[nodiscard]] static QString ratio(double value);
    // 1, -1 or 0 by the sign; 0 for NaN.
    [[nodiscard]] static int tone(double value);
    // "Stock", "ETF", "Fund", "Index", "Crypto", "Metal", "Other".
    [[nodiscard]] static QString assetClassLabel(Market::AssetClass assetClass);
};

#endif // FINANCEDASHBOARD_MARKET_MARKETFORMAT_H
