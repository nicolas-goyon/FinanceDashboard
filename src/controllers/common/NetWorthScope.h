#ifndef FINANCEDASHBOARD_CONTROLLERS_COMMON_NETWORTHSCOPE_H
#define FINANCEDASHBOARD_CONTROLLERS_COMMON_NETWORTHSCOPE_H

#include "calc/NetWorthCalc.h"
#include "models/Account.h"

#include <QVariantMap>
#include <QVector>

#include <cstdint>

// ── NetWorthScope ────────────────────────────────────────────────────────────
//
// The data of the pages of the net worth (#209–#212): the accounts of the
// net worth (accounts.in_net_worth, #206), each with its rows, its
// balance checkpoints and its investment assets, read from the Database in one pass. The calculations
// are in NetWorthCalc.
//
// The totals are in the main currency (Fmt::currency()). An account in another
// currency has the last euro rate that the app read (SavedRates), for every
// date. With no rate, it has `hasRate` false: the totals leave it out
// (counted()), and note() tells the user.
namespace NetWorthScope {

enum class Group : std::uint8_t { DayToDay, Savings, Investments };

struct ScopeAccount {
    Data::Account account;
    Group group = Group::DayToDay;
    NetWorthCalc::AccountHistory history; // with its rate
    bool hasRate = true;

    // The history with no conversion, for a text in the currency of the account.
    [[nodiscard]] NetWorthCalc::AccountHistory ownHistory() const;
};

[[nodiscard]] Group groupOf(const Data::Account& account);

// The accounts of the net worth. `all`: every account, also outside it.
[[nodiscard]] QVector<ScopeAccount> load(bool all = false);

// The accounts whose value the totals can add: not those without a rate.
[[nodiscard]] QVector<ScopeAccount> counted(const QVector<ScopeAccount>& accounts);

// The rows of an account, with the credit and the debit in the main currency.
[[nodiscard]] QVector<Data::Transaction> convertedRows(const ScopeAccount& account);

// What the page says about the accounts in another currency: { text, warning }.
// Empty text when there is none. A warning names the accounts left out.
[[nodiscard]] QVariantMap note(const QVector<ScopeAccount>& accounts);

// The histories only (for NetWorthCalc::period()).
[[nodiscard]] QVector<NetWorthCalc::AccountHistory> histories(const QVector<ScopeAccount>& accounts);

} // namespace NetWorthScope

#endif // FINANCEDASHBOARD_CONTROLLERS_COMMON_NETWORTHSCOPE_H
