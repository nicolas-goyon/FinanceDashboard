#ifndef FINANCEDASHBOARD_MODELS_ASSETPROFILE_H
#define FINANCEDASHBOARD_MODELS_ASSETPROFILE_H

#include <QString>
#include <QStringList>

// ── Data::AssetProfile ───────────────────────────────────────────────────────
//
// Where the companies of an investment asset are, what they do, and the
// currency that the value of the asset depends on. The columns region, sector
// and risk_currency of `investment_assets` (schema step 16). The user confirms
// them, and the "Asset Allocation" page groups the lines with them.
//
// The values are keys, not texts: the pages show them in the language of the
// app (controllers/investments/AssetProfileText.h). An empty value: not set.
namespace Data {

// "No country", "no sector" or "no currency": gold and cryptocurrencies.
inline const QString kProfileNone = QStringLiteral("none");
// The risk currency of an asset with companies of several currencies.
inline const QString kCurrencySeveral = QStringLiteral("several");

struct AssetProfile {
    QString region;
    QString sector;
    // The currency of the companies that the asset holds, "USD". Not always
    // the currency of its price: an ETF of American stocks can have a price in
    // euros, and its value still follows the dollar.
    QString riskCurrency;

    [[nodiscard]] bool isComplete() const { return !region.isEmpty() && !sector.isEmpty() && !riskCurrency.isEmpty(); }
    [[nodiscard]] bool operator==(const AssetProfile& other) const
    {
        return region == other.region && sector == other.sector && riskCurrency == other.riskCurrency;
    }
};

// The keys, in the order of the lists of the forms.
[[nodiscard]] inline const QStringList& profileRegions()
{
    static const QStringList keys = {
        QStringLiteral("france"), QStringLiteral("europe"), QStringLiteral("united_states"), QStringLiteral("asia"),
        QStringLiteral("emerging"), QStringLiteral("world"), QStringLiteral("other"), kProfileNone,
    };
    return keys;
}

[[nodiscard]] inline const QStringList& profileSectors()
{
    static const QStringList keys = {
        QStringLiteral("diversified"), QStringLiteral("technology"), QStringLiteral("financial"),
        QStringLiteral("healthcare"), QStringLiteral("consumer_cyclical"), QStringLiteral("consumer_defensive"),
        QStringLiteral("industrials"), QStringLiteral("energy"), QStringLiteral("utilities"),
        QStringLiteral("communication"), QStringLiteral("materials"), QStringLiteral("real_estate"), kProfileNone,
    };
    return keys;
}

[[nodiscard]] inline const QStringList& profileCurrencies()
{
    static const QStringList keys = {
        QStringLiteral("EUR"), QStringLiteral("USD"), QStringLiteral("CHF"), QStringLiteral("GBP"),
        QStringLiteral("JPY"), QStringLiteral("SEK"), QStringLiteral("NOK"), QStringLiteral("DKK"),
        QStringLiteral("CAD"), QStringLiteral("AUD"), QStringLiteral("HKD"), kCurrencySeveral, kProfileNone,
    };
    return keys;
}

// True when each value is empty or a key of its list.
[[nodiscard]] inline bool isValidProfile(const AssetProfile& profile)
{
    return (profile.region.isEmpty() || profileRegions().contains(profile.region))
        && (profile.sector.isEmpty() || profileSectors().contains(profile.sector))
        && (profile.riskCurrency.isEmpty() || profileCurrencies().contains(profile.riskCurrency));
}

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_ASSETPROFILE_H
