#include "InvestmentAssetsTable.h"
#include "SqlPrepare.h"
#include "SqlText.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtLogging>
#include <utility>

InvestmentAssetsTable::InvestmentAssetsTable(QString connectionName)
    : m_connectionName(std::move(connectionName))
{}

QSqlDatabase InvestmentAssetsTable::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool InvestmentAssetsTable::createTable()
{
    QSqlQuery query(db());
    const bool success =
        query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS investment_assets ("
            "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  account_id INTEGER NOT NULL,"
            "  name       TEXT    NOT NULL"
            ");"
        )) &&
        query.exec(QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_investment_assets_account ON investment_assets(account_id);"
        ));
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] createTable error:" << query.lastError().text();
    }
    return success;
}

int InvestmentAssetsTable::insert(int accountId, const QString& name, const QString& category)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "INSERT INTO investment_assets (account_id, name, category) VALUES (?, ?, ?);"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] insert");
        return -1;
    }
    query.addBindValue(accountId);
    query.addBindValue(name); // required: Database refuses an empty name
    query.addBindValue(Sql::text(category));
    if (!query.exec()) {
        qWarning() << "[InvestmentAssetsTable] insert error:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool InvestmentAssetsTable::rename(int assetId, const QString& name)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE investment_assets SET name = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] rename");
        return false;
    }
    query.addBindValue(name);
    query.addBindValue(assetId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] rename error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::setCategory(int assetId, const QString& category)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE investment_assets SET category = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] setCategory");
        return false;
    }
    query.addBindValue(Sql::text(category));
    query.addBindValue(assetId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] setCategory error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::setMarketLink(int assetId, const Data::MarketLink& link)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "UPDATE investment_assets SET market_symbol = ?, market_name = ?, market_currency = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] setMarketLink");
        return false;
    }
    const Data::MarketLink saved = link.isSet() ? link : Data::MarketLink{};
    query.addBindValue(Sql::text(saved.symbol));
    query.addBindValue(Sql::text(saved.name));
    query.addBindValue(Sql::text(saved.currency));
    query.addBindValue(assetId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] setMarketLink error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::setProfile(int assetId, const Data::AssetProfile& profile)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "UPDATE investment_assets SET region = ?, sector = ?, risk_currency = ? WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] setProfile");
        return false;
    }
    query.addBindValue(Sql::text(profile.region));
    query.addBindValue(Sql::text(profile.sector));
    query.addBindValue(Sql::text(profile.riskCurrency));
    query.addBindValue(assetId);
    const bool success = query.exec() && query.numRowsAffected() == 1;
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] setProfile error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::renameCategory(const QString& oldName, const QString& newName)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE investment_assets SET category = ? WHERE category = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] renameCategory");
        return false;
    }
    query.addBindValue(newName);
    query.addBindValue(oldName);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] renameCategory error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::clearCategory(const QString& name)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("UPDATE investment_assets SET category = '' WHERE category = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] clearCategory");
        return false;
    }
    query.addBindValue(name);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] clearCategory error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::remove(int assetId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM investment_assets WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] remove");
        return false;
    }
    query.addBindValue(assetId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] remove error:" << query.lastError().text();
    }
    return success;
}

bool InvestmentAssetsTable::removeForAccount(int accountId)
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("DELETE FROM investment_assets WHERE account_id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] removeForAccount");
        return false;
    }
    query.addBindValue(accountId);
    const bool success = query.exec();
    if (!success) {
        qWarning() << "[InvestmentAssetsTable] removeForAccount error:" << query.lastError().text();
    }
    return success;
}

QVector<Data::InvestmentAsset> InvestmentAssetsTable::allForAccount(int accountId) const
{
    QVector<Data::InvestmentAsset> result;
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral(
            "SELECT id, account_id, name, category, market_symbol, market_name, market_currency,"
            " region, sector, risk_currency"
            " FROM investment_assets WHERE account_id = ? ORDER BY id ASC;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] allForAccount");
        return result;
    }
    query.addBindValue(accountId);
    if (!query.exec()) {
        qWarning() << "[InvestmentAssetsTable] allForAccount error:" << query.lastError().text();
        return result;
    }
    while (query.next()) {
        Data::InvestmentAsset asset;
        asset.id = query.value(0).toInt();
        asset.accountId = query.value(1).toInt();
        asset.name = query.value(2).toString();
        asset.category = query.value(3).toString();
        asset.market.symbol = query.value(4).toString();
        asset.market.name = query.value(5).toString();
        asset.market.currency = query.value(6).toString();
        asset.profile.region = query.value(7).toString();
        asset.profile.sector = query.value(8).toString();
        asset.profile.riskCurrency = query.value(9).toString();
        result.append(asset);
    }
    return result;
}

int InvestmentAssetsTable::accountOf(int assetId) const
{
    QSqlQuery query(db());
    if (!query.prepare(QStringLiteral("SELECT account_id FROM investment_assets WHERE id = ?;"))) {
        Sql::logPrepareError(query, "[InvestmentAssetsTable] accountOf");
        return -1;
    }
    query.addBindValue(assetId);
    if (!query.exec() || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}
