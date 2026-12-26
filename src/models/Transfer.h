#ifndef FINANCEDASHBOARD_MODELS_TRANSFER_H
#define FINANCEDASHBOARD_MODELS_TRANSFER_H

#include <cstdint>

// ── Data::TransferSide / Data::TransferRefusal ───────────────────────────────
//
// One side of an internal transfer (#207): a row of `transactions`, or a buy
// or a sell of `asset_operations`. A transfer has one transaction at least.

namespace Data {

enum class TransferSource : std::uint8_t { Transaction, AssetOperation };

struct TransferSide {
    TransferSource source = TransferSource::Transaction;
    int id = -1;

    [[nodiscard]] bool isTransaction() const { return source == TransferSource::Transaction; }
    [[nodiscard]] bool operator==(const TransferSide& other) const { return source == other.source && id == other.id; }
};

// A pair that the user refused: the app does not suggest it again. Each side
// can still be a transfer with another operation. A row of the table
// `transfer_refusals`.
struct TransferRefusal {
    TransferSide from;
    TransferSide to;
};

} // namespace Data

#endif // FINANCEDASHBOARD_MODELS_TRANSFER_H
