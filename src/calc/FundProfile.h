#ifndef FINANCEDASHBOARD_CALC_FUNDPROFILE_H
#define FINANCEDASHBOARD_CALC_FUNDPROFILE_H

#include "models/AssetProfile.h"

#include <QString>
#include <QStringList>

// ── FundProfile ──────────────────────────────────────────────────────────────
//
// What the name of an ETF or of a fund says about its content. The market data
// source does not give the content, but most names do: "SPDR MSCI Europe
// Utilities UCITS ETF". The result is a proposal, and the user confirms it in
// the form (AssetProfileController). No database and no network: calc_test
// checks it with real names.
namespace FundProfile {

// True when the name says that the asset is an ETF or a fund ("UCITS", "ETF").
[[nodiscard]] bool isFundName(const QString& name);

// The region, the sector and the risk currency that the names give. `names`
// starts with the most reliable one (the official name, then the one that the
// user wrote): a value comes from the first name that gives it. A value stays
// empty when no name gives it, or when a name gives two.
//
// `isFund`: a name with a region and no sector is then a fund of all sectors
// ("diversified"). False for an asset of an unknown kind, which can be one
// company.
[[nodiscard]] Data::AssetProfile fromNames(const QStringList& names, bool isFund);

} // namespace FundProfile

#endif // FINANCEDASHBOARD_CALC_FUNDPROFILE_H
