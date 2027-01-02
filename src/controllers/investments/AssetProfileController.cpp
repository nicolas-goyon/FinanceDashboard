#include "AssetProfileController.h"

#include "AssetProfileText.h"
#include "calc/FundProfile.h"
#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "market/CurrencyConversion.h"
#include "market/MarketDataProvider.h"
#include "models/Account.h"

#include <QDate>
#include <QVariantMap>

#include <algorithm>
#include <utility>

namespace {

QVariantList optionsOf(const QStringList& keys, QString (*label)(const QString&))
{
    QVariantList options{QVariantMap{{"value", QString()}, {"label", label(QString())}}};
    for (const QString& key : keys) {
        options.append(QVariantMap{{"value", key}, {"label", label(key)}});
    }
    return options;
}

} // namespace

AssetProfileController::AssetProfileController(QObject* parent)
    : QAbstractListModel(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::quotesReady, this, &AssetProfileController::onQuotes);
}

QVariantList AssetProfileController::regionOptions() const
{
    return optionsOf(Data::profileRegions(), &AssetProfileText::region);
}

QVariantList AssetProfileController::sectorOptions() const
{
    return optionsOf(Data::profileSectors(), &AssetProfileText::sector);
}

QVariantList AssetProfileController::currencyOptions() const
{
    return optionsOf(Data::profileCurrencies(), &AssetProfileText::currency);
}

int AssetProfileController::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> AssetProfileController::roleNames() const
{
    return {
        {NameRole, "name"},
        {DetailRole, "detail"},
        {RegionRole, "region"},
        {SectorRole, "sector"},
        {CurrencyRole, "currency"},
        {RegionProposedRole, "regionProposed"},
        {SectorProposedRole, "sectorProposed"},
        {CurrencyProposedRole, "currencyProposed"},
    };
}

QVariant AssetProfileController::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const Row& row = m_rows.at(index.row());
    switch (role) {
    case NameRole: return row.name;
    case DetailRole: return row.detail;
    case RegionRole: return row.profile.region;
    case SectorRole: return row.profile.sector;
    case CurrencyRole: return row.profile.riskCurrency;
    case RegionProposedRole: return row.proposed[Region];
    case SectorProposedRole: return row.proposed[Sector];
    case CurrencyProposedRole: return row.proposed[Currency];
    default: return {};
    }
}

int AssetProfileController::proposedCount() const
{
    int count = 0;
    for (const Row& row : m_rows) {
        count += static_cast<int>(std::count(std::begin(row.proposed), std::end(row.proposed), true));
    }
    return count;
}

int AssetProfileController::missingCount() const
{
    int count = 0;
    for (const Row& row : m_rows) {
        count += (row.profile.region.isEmpty() ? 1 : 0) + (row.profile.sector.isEmpty() ? 1 : 0)
            + (row.profile.riskCurrency.isEmpty() ? 1 : 0);
    }
    return count;
}

QString& AssetProfileController::valueOf(Data::AssetProfile& profile, int field)
{
    if (field == Region) {
        return profile.region;
    }
    return field == Sector ? profile.sector : profile.riskCurrency;
}

void AssetProfileController::load(int assetId)
{
    struct Held {
        Row row;
        qint64 valueCents = 0;
    };
    QVector<Held> held;
    const QDate today = QDate::currentDate();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        for (const Data::InvestmentAsset& asset : Database::instance().loadInvestmentAssets(account.id)) {
            const qint64 value = InvestmentCalc::positionAt(asset, today).valueCents;
            if (assetId >= 0 ? asset.id != assetId : value <= 0) {
                continue;
            }
            Row row;
            row.assetId = asset.id;
            row.name = asset.name;
            row.category = asset.category;
            row.detail = asset.category.isEmpty() ? account.name : account.name + QStringLiteral(" · ") + asset.category;
            row.symbol = asset.market.symbol;
            row.officialName = asset.market.name;
            row.priceCurrency = CurrencyConversion::mainCurrency(asset.market.currency);
            row.saved = asset.profile;
            row.profile = asset.profile;
            held.append({row, value});
        }
    }
    std::stable_sort(held.begin(), held.end(), [](const Held& a, const Held& b) { return a.valueCents > b.valueCents; });

    beginResetModel();
    m_rows.clear();
    for (const Held& line : std::as_const(held)) {
        m_rows.append(line.row);
    }
    endResetModel();
    m_error.clear();
    requestProposals();
    emit changed();
}

void AssetProfileController::requestProposals()
{
    m_requests.clear(); // an answer that is late is ignored
    m_failed = false;
    QStringList symbols;
    for (const Row& row : std::as_const(m_rows)) {
        if (!row.symbol.isEmpty() && !row.saved.isComplete() && !symbols.contains(row.symbol)) {
            symbols.append(row.symbol);
        }
    }
    proposeFromNames(QString()); // the assets with no link
    for (const QString& symbol : std::as_const(symbols)) {
        // A price for a gram or an ounce: a metal. No request is necessary.
        if (Market::provider().priceUnit(symbol) != Market::PriceUnit::One) {
            Market::Quote metal;
            metal.assetClass = Market::AssetClass::Metal;
            propose(symbol, metal);
            continue;
        }
        m_requests.insert(Market::provider().requestSearch(symbol), symbol);
    }
}

void AssetProfileController::onQuotes(int requestId, const QVector<Market::Quote>& quotes, int /*total*/,
                                      const QString& error)
{
    if (!m_requests.contains(requestId)) {
        return;
    }
    const QString symbol = m_requests.take(requestId);
    m_failed = m_failed || !error.isEmpty();
    for (const Market::Quote& quote : quotes) {
        if (quote.symbol.compare(symbol, Qt::CaseInsensitive) == 0) {
            propose(symbol, quote);
            emit changed();
            return;
        }
    }
    proposeFromNames(symbol);
    emit changed();
}

void AssetProfileController::propose(const QString& symbol, const Market::Quote& quote)
{
    const bool noCountry = quote.assetClass == Market::AssetClass::Metal || quote.assetClass == Market::AssetClass::Crypto;
    const bool stock = quote.assetClass == Market::AssetClass::Stock;
    const bool fund = quote.assetClass == Market::AssetClass::Etf || quote.assetClass == Market::AssetClass::Fund;
    if (!noCountry && !stock && !fund) {
        return;
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        const Row& row = m_rows.at(i);
        if (row.symbol != symbol) {
            continue;
        }
        Data::AssetProfile proposal{Data::kProfileNone, Data::kProfileNone, Data::kProfileNone};
        if (stock) {
            proposal = {quote.region, quote.sector,
                        Data::profileCurrencies().contains(row.priceCurrency) ? row.priceCurrency : QString()};
        } else if (fund) {
            proposal = FundProfile::fromNames({quote.name, row.officialName, row.name}, true);
        }
        fill(i, proposal);
    }
}

void AssetProfileController::proposeFromNames(const QString& symbol)
{
    for (int i = 0; i < m_rows.size(); ++i) {
        const Row& row = m_rows.at(i);
        if (row.symbol == symbol) {
            const bool fund = FundProfile::isFundName(row.officialName) || FundProfile::isFundName(row.name)
                || FundProfile::isFundName(row.category);
            fill(i, FundProfile::fromNames({row.officialName, row.name}, fund));
        }
    }
}

void AssetProfileController::fill(int rowIndex, const Data::AssetProfile& proposal)
{
    Row& row = m_rows[rowIndex];
    Data::AssetProfile values = proposal;
    for (int field = 0; field < kFields; ++field) {
        QString& value = valueOf(row.profile, field);
        if (value.isEmpty() && !row.touched[field]) {
            value = valueOf(values, field);
            row.proposed[field] = !value.isEmpty();
        }
    }
    emit dataChanged(index(rowIndex), index(rowIndex));
}

void AssetProfileController::setValue(int row, Field field, const QString& value)
{
    if (row < 0 || row >= m_rows.size()) {
        return;
    }
    Row& line = m_rows[row];
    valueOf(line.profile, field) = value;
    line.proposed[field] = false;
    line.touched[field] = true;
    emit dataChanged(index(row), index(row));
    emit changed();
}

bool AssetProfileController::save()
{
    QHash<int, Data::AssetProfile> profiles;
    for (const Row& row : std::as_const(m_rows)) {
        if (!(row.profile == row.saved)) {
            profiles.insert(row.assetId, row.profile);
        }
    }
    const bool ok = profiles.isEmpty() || Database::instance().setAssetProfiles(profiles);
    m_error = ok ? QString() : Database::instance().lastError();
    if (ok) {
        for (Row& row : m_rows) {
            row.saved = row.profile;
            std::fill(std::begin(row.proposed), std::end(row.proposed), false);
        }
    }
    emit changed();
    return ok;
}
