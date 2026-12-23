#ifndef FINANCEDASHBOARD_CALC_ALLOCATION_H
#define FINANCEDASHBOARD_CALC_ALLOCATION_H

#include "models/Investment.h"

#include <QDate>
#include <QHash>
#include <QString>
#include <QVector>
#include <QtTypes>

#include <cstdint>

// ── Allocation ───────────────────────────────────────────────────────────────
//
// How the value of a portfolio is shared today: by type, region, sector and
// currency, how much it depends on a few lines, and what a move of the euro
// changes. No database: the controller gives the assets, and calc_test checks
// the figures.
namespace Allocation {

// An asset with a value today.
struct Line {
    int     assetId = -1;
    QString name;
    QString category;
    Data::AssetProfile profile;
    // The currency of the price: the one of the online link ("GBP" for a price
    // in pence), else the one of the account.
    QString quoteCurrency;
    qint64 valueCents = 0;
    qint64 costCents = 0; // of the units held, with the buying fees
};

// The lines of `assets` with a value on `today`, largest first. `currencies`:
// account id → the code of its currency.
[[nodiscard]] QVector<Line> lines(const QVector<Data::InvestmentAsset>& assets, const QHash<int, QString>& currencies,
                                  const QDate& today);

[[nodiscard]] qint64 totalCents(const QVector<Line>& lines);

enum class Dimension : std::uint8_t { Category, Region, Sector, RiskCurrency, QuoteCurrency };

// The value of a line for a dimension: a category name, a key of
// models/AssetProfile.h or a currency. Empty: not set.
[[nodiscard]] QString keyOf(const Line& line, Dimension dimension);

struct Group {
    QString key;
    int     count = 0;
    qint64  valueCents = 0;
    qint64  costCents = 0;
};

// One group for each key, largest first. "None" and then "not set" are the
// last ones, whatever their value. The case of a key does not count.
[[nodiscard]] QVector<Group> groups(const QVector<Line>& lines, Dimension dimension);

// The number of lines of the same size that would be as concentrated as these
// ones: 1 ÷ the sum of the squares of the shares (the inverse of the
// Herfindahl index). 0 with no line.
[[nodiscard]] double equalLines(const QVector<Line>& lines);

// What `valueCents` of assets in another currency gains or loses, in euros,
// when the euro moves by `percent` against this currency and the price of the
// assets in their currency stays the same: value ÷ (1 + percent) − value. A
// euro 10 % higher takes away 9.1 %, a euro 10 % lower adds 11.1 %.
// `percent` must be more than -100.
[[nodiscard]] double currencyEffect(qint64 valueCents, double percent);

// The part of `valueCents` that comes from the move of the euro from `before`
// to `now` (units of the currency for 1 EUR), as if the same units were held
// from the start: value − value × now ÷ before. 0 with no rate.
[[nodiscard]] double pastCurrencyEffect(qint64 valueCents, double before, double now);

} // namespace Allocation

#endif // FINANCEDASHBOARD_CALC_ALLOCATION_H
