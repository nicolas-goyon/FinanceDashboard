#include "InvestmentsController.h"

#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "import/AssetHistoryImport.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QStringDecoder>
#include <QHash>
#include <QLocale>
#include <QVariantMap>
#include <QtMinMax>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kValueAxisHeadroom = 1.12; // 12% above the highest value
constexpr double kPerfAxisScale = 1.3;      // the performance axis goes 30% past the min and max
constexpr double kPerfAxisPadding = 0.5;    // and 0.5 point more
constexpr double kPercent = 100.0;
constexpr int kMoneyDecimals = 2;
constexpr int kAverageCostDecimals = 4;

int toneOf(qint64 cents)
{
    if (cents > 0) {
        return 1;
    }
    return cents < 0 ? -1 : 0;
}

// A number with up to `decimals` decimals, without the zeros at the end, and
// at least `minDecimals` decimals. No group separator: the forms show these
// numbers in fields, and parseNumber() reads "," as a decimal separator.
QString number(double value, int decimals, int minDecimals = 0)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    QString text = locale.toString(value, 'f', decimals);
    const QChar point = locale.decimalPoint().at(0);
    const qsizetype dot = text.indexOf(point);
    if (dot < 0) {
        return text;
    }
    qsizetype end = text.size();
    while (end > dot + 1 + minDecimals && text.at(end - 1) == QLatin1Char('0')) {
        --end;
    }
    if (end == dot + 1) {
        --end; // no decimal left: no separator either
    }
    return text.left(end);
}

QString percentText(double pct)
{
    return QStringLiteral("%1%2 %").arg(pct >= 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', 1));
}

QDate dateFromIso(const QString& text)
{
    return QDate::fromString(text.trimmed(), Qt::ISODate);
}

} // namespace

InvestmentsController::InvestmentsController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QString InvestmentsController::todayIso() const
{
    return QDate::currentDate().toString(Qt::ISODate);
}

bool InvestmentsController::parseNumber(const QString& text, double& value)
{
    QString clean;
    clean.reserve(text.size());
    for (const QChar c : text) {
        if (c.isSpace() || c == QChar(0x202F) || c == QChar(0x00A0)) {
            continue;
        }
        clean.append(c == QLatin1Char(',') ? QLatin1Char('.') : c);
    }
    if (clean.isEmpty()) {
        value = 0.0;
        return true;
    }
    bool ok = false;
    value = QLocale::c().toDouble(clean, &ok);
    return ok && std::isfinite(value);
}

void InvestmentsController::setError(const QString& message)
{
    if (m_error != message) {
        m_error = message;
        emit errorChanged();
    }
}

int InvestmentsController::currentAccountId() const
{
    return m_currentIndex >= 0 && m_currentIndex < m_accountIds.size() ? m_accountIds.at(m_currentIndex) : -1;
}

const Data::InvestmentAsset* InvestmentsController::assetAt(int index) const
{
    return index >= 0 && index < m_assets.size() ? &m_assets.at(index) : nullptr;
}

int InvestmentsController::indexOfAccount(int accountId) const
{
    return static_cast<int>(m_accountIds.indexOf(accountId));
}

int InvestmentsController::indexOfAsset(int assetId) const
{
    for (int i = 0; i < m_assets.size(); ++i) {
        if (m_assets.at(i).id == assetId) {
            return i;
        }
    }
    return -1;
}

void InvestmentsController::setCurrentIndex(int index)
{
    if (index == m_currentIndex || index < 0 || index >= m_accountIds.size()) {
        return;
    }
    m_currentIndex = index;
    m_assets = Database::instance().loadInvestmentAssets(currentAccountId());
    compute();
}

void InvestmentsController::reload()
{
    const int selectedId = currentAccountId();
    m_accountIds.clear();
    m_accountCurrencies.clear();
    m_accountNames.clear();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (Data::isInvestment(account)) {
            m_accountIds.append(account.id);
            m_accountCurrencies.append(account.currency);
            m_accountNames.append(account.name);
        }
    }
    m_currentIndex = static_cast<int>(m_accountIds.indexOf(selectedId));
    // At the first load: the first account that has assets.
    for (int i = 0; m_currentIndex < 0 && i < m_accountIds.size(); ++i) {
        if (!Database::instance().loadInvestmentAssets(m_accountIds.at(i)).isEmpty()) {
            m_currentIndex = i;
        }
    }
    if (m_currentIndex < 0 && !m_accountIds.isEmpty()) {
        m_currentIndex = 0;
    }
    m_assets = Database::instance().loadInvestmentAssets(currentAccountId());
    compute();
}

void InvestmentsController::compute()
{
    const QDate today = QDate::currentDate();
    const Fmt::Currency currency = m_currentIndex >= 0 ? Fmt::currencyFromCode(m_accountCurrencies.at(m_currentIndex))
                                                       : Fmt::currency();
    m_currencySymbol = Fmt::currencySymbol(currency);
    m_currencyCode = currency == Fmt::Currency::USD ? QStringLiteral("USD") : QStringLiteral("EUR");
    const auto money = [currency](qint64 cents, bool plus = false) {
        return Fmt::money(Money::fromCents(cents), currency, plus);
    };

    // ── KPIs ──────────────────────────────────────────────────────────────────
    const InvestmentCalc::Totals totals = InvestmentCalc::totalsAt(m_assets, today);
    const double gainPct = InvestmentCalc::gainPercent(totals.gainCents(), totals.investedCents);
    const double unrealizedPct = totals.costCents > 0
        ? static_cast<double>(totals.unrealizedCents()) / static_cast<double>(totals.costCents) * kPercent : 0.0;
    m_kpis = {
        QVariantMap{{"label", tr("Current Value")}, {"value", money(totals.valueCents)},
                    {"sub", tr("%1 asset(s)").arg(m_assets.size())}, {"tone", 0}},
        QVariantMap{{"label", tr("Invested")}, {"value", money(totals.investedCents)},
                    {"sub", tr("buys and fees, minus sells")}, {"tone", 0}},
        QVariantMap{{"label", tr("Gain / Loss")}, {"value", money(totals.gainCents(), true)},
                    {"sub", tr("%1 of the money invested").arg(percentText(gainPct))},
                    {"tone", toneOf(totals.gainCents())}},
        QVariantMap{{"label", tr("Unrealized Gain")}, {"value", money(totals.unrealizedCents(), true)},
                    {"sub", tr("%1 on the units held").arg(percentText(unrealizedPct))},
                    {"tone", toneOf(totals.unrealizedCents())}},
    };

    // ── Assets ────────────────────────────────────────────────────────────────
    m_assetRows.clear();
    m_allocation.clear();
    for (const Data::InvestmentAsset& asset : m_assets) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
        const double pct = position.costCents > 0
            ? static_cast<double>(position.unrealizedCents()) / static_cast<double>(position.costCents) * kPercent : 0.0;
        const bool held = position.units > 0;
        m_assetRows.append(QVariantMap{
            {"id", asset.id},
            {"name", asset.name},
            {"category", asset.category},
            {"marketSymbol", asset.market.symbol},
            {"marketName", asset.market.name},
            {"marketCurrency", asset.market.currency},
            {"unitsText", number(InvestmentCalc::fromUnits(position.units), InvestmentCalc::kQuantityDecimals)},
            {"averageCostText", held ? number(position.averageCost(), kAverageCostDecimals, kMoneyDecimals) : QStringLiteral("—")},
            // A converted price has 6 decimals that mean nothing: 107.31, not 107.313816.
            {"priceText", position.priceDate.isValid()
                              ? number(position.unitPrice,
                                       !asset.onlinePrices.isEmpty() && position.unitPrice >= 1 ? kMoneyDecimals
                                                                                                : InvestmentCalc::kPriceDecimals,
                                       kMoneyDecimals)
                              : QStringLiteral("—")},
            {"priceDateText", Fmt::dateOrDash(position.priceDate)},
            {"valueText", money(position.valueCents)},
            {"gainText", held ? money(position.unrealizedCents(), true) : QStringLiteral("—")},
            {"gainPctText", held ? percentText(pct) : QString()},
            {"tone", held ? toneOf(position.unrealizedCents()) : 0},
        });
        if (position.valueCents > 0) {
            m_allocation.append(QVariantMap{{"label", asset.name}, {"value", Money::fromCents(position.valueCents)}});
        }
    }

    // ── Value against money invested: one point a week ───────────────────────
    m_timestamps.clear();
    m_portfolioValues.clear();
    m_investedValues.clear();
    const QDate thisMonth(today.year(), today.month(), 1);
    QDate firstDay = today.addMonths(-kPerfMonths);
    const QDate first = InvestmentCalc::firstDate(m_assets);
    if (first.isValid()) {
        firstDay = std::clamp(first, today.addMonths(-kMaxChartMonths), today.addDays(-kChartStepDays)); // two points at least
    }
    // The first day, then each week that ends on the weekday of today.
    QVector<QDate> days{firstDay};
    for (QDate day = today.addDays(-(firstDay.daysTo(today) - 1) / kChartStepDays * kChartStepDays); day <= today;
         day = day.addDays(kChartStepDays)) {
        days.append(day);
    }
    m_valueMax = 0;
    for (const QDate& end : std::as_const(days)) {
        const InvestmentCalc::Totals at = InvestmentCalc::totalsAt(m_assets, end);
        m_timestamps.append(static_cast<double>(end.startOfDay().toMSecsSinceEpoch()));
        m_portfolioValues.append(Money::fromCents(at.valueCents));
        m_investedValues.append(Money::fromCents(at.investedCents));
        m_valueMax = qMax(m_valueMax, qMax(Money::fromCents(at.valueCents), Money::fromCents(at.investedCents)));
    }
    m_valueMax = m_valueMax > 0 ? m_valueMax * kValueAxisHeadroom : 1.0;
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();

    // ── Performance of the last 12 months ────────────────────────────────────
    m_monthLabels.clear();
    m_perfGains.clear();
    m_perfLosses.clear();
    double perfMax = 0;
    double perfMin = 0;
    for (int m = kPerfMonths - 1; m >= 0; --m) {
        const QDate month = thisMonth.addMonths(-m);
        const QDate end = m == 0 ? today : month.addMonths(1).addDays(-1);
        const InvestmentCalc::Totals start = InvestmentCalc::totalsAt(m_assets, month.addDays(-1));
        const InvestmentCalc::Totals stop = InvestmentCalc::totalsAt(m_assets, end);
        const double pct = InvestmentCalc::performancePercent(start.valueCents, stop.valueCents,
                                                              stop.investedCents - start.investedCents);
        m_monthLabels.append(QLocale().toString(month, QStringLiteral("MMM")));
        m_perfGains.append(pct >= 0 ? pct : 0.0);
        m_perfLosses.append(pct < 0 ? pct : 0.0);
        perfMax = qMax(perfMax, pct);
        perfMin = qMin(perfMin, pct);
    }
    m_perfMax = (perfMax * kPerfAxisScale) + kPerfAxisPadding;
    m_perfMin = (perfMin * kPerfAxisScale) - kPerfAxisPadding;
    emit changed();
}

bool InvestmentsController::addAsset(const QString& name, const QString& dateIso, const QString& quantity,
                                     const QString& unitPrice, const QString& fees, const QString& category)
{
    const int accountId = currentAccountId();
    if (accountId < 0) {
        setError(tr("Could not add the asset: select an investment account first."));
        return false;
    }
    for (const Data::InvestmentAsset& asset : m_assets) {
        if (asset.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            setError(tr("Could not add the asset: this account already has an asset with that name."));
            return false;
        }
    }
    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = dateFromIso(dateIso);
    if (!parseNumber(quantity, buy.quantity) || !parseNumber(unitPrice, buy.unitPrice) || !parseNumber(fees, buy.fees)) {
        setError(tr("Could not add the asset: a number is not valid."));
        return false;
    }
    if (Database::instance().addInvestmentAsset(accountId, name, buy, category.trimmed()) < 0) {
        setError(tr("Could not add the asset: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

bool InvestmentsController::addTrade(int assetIndex, bool sell, const QString& dateIso, const QString& quantity,
                                     const QString& unitPrice, const QString& fees)
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    if (asset == nullptr) {
        setError(tr("Could not save the operation: select an asset."));
        return false;
    }
    Data::AssetOperation trade;
    trade.assetId = asset->id;
    trade.kind = sell ? Data::AssetOperationKind::Sell : Data::AssetOperationKind::Buy;
    trade.date = dateFromIso(dateIso);
    if (!parseNumber(quantity, trade.quantity) || !parseNumber(unitPrice, trade.unitPrice) || !parseNumber(fees, trade.fees)) {
        setError(tr("Could not save the operation: a number is not valid."));
        return false;
    }
    if (Database::instance().addAssetTrade(trade) < 0) {
        setError(tr("Could not save the operation: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

bool InvestmentsController::renameAsset(int assetIndex, const QString& name)
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    if (asset == nullptr) {
        return false;
    }
    for (const Data::InvestmentAsset& other : m_assets) {
        if (other.id != asset->id && other.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            setError(tr("Could not rename the asset: this account already has an asset with that name."));
            return false;
        }
    }
    if (!Database::instance().renameInvestmentAsset(asset->id, name)) {
        setError(tr("Could not rename the asset: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

bool InvestmentsController::setAssetCategory(int assetIndex, const QString& category)
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    if (asset == nullptr) {
        return false;
    }
    if (asset->category == category.trimmed()) {
        return true;
    }
    if (!Database::instance().setInvestmentAssetCategory(asset->id, category.trimmed())) {
        setError(tr("Could not change the category of the asset: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

bool InvestmentsController::removeAsset(int assetIndex)
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    if (asset == nullptr) {
        return false;
    }
    if (!Database::instance().removeInvestmentAsset(asset->id)) {
        setError(tr("Could not remove the asset: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

int InvestmentsController::onlinePriceCount() const
{
    const QDate today = QDate::currentDate();
    return static_cast<int>(std::count_if(m_assets.cbegin(), m_assets.cend(), [&today](const Data::InvestmentAsset& asset) {
        return !asset.onlinePrices.isEmpty() && InvestmentCalc::positionAt(asset, today).units > 0;
    }));
}

QVariantList InvestmentsController::priceRows() const
{
    QVariantList rows;
    const QDate today = QDate::currentDate();
    for (int i = 0; i < m_assets.size(); ++i) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(m_assets.at(i), today);
        // An asset with online prices needs no price of the user.
        if (position.units <= 0 || !m_assets.at(i).onlinePrices.isEmpty()) {
            continue;
        }
        rows.append(QVariantMap{
            {"assetIndex", i},
            {"name", m_assets.at(i).name},
            {"unitsText", number(InvestmentCalc::fromUnits(position.units), InvestmentCalc::kQuantityDecimals)},
            {"priceText", position.priceDate.isValid() ? number(position.unitPrice, InvestmentCalc::kPriceDecimals) : QString()},
            {"marketSymbol", m_assets.at(i).market.symbol},
        });
    }
    return rows;
}

QString InvestmentsController::valueForPrice(int assetIndex, const QString& unitPrice) const
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    double price = 0;
    if (asset == nullptr || unitPrice.trimmed().isEmpty() || !parseNumber(unitPrice, price)) {
        return {};
    }
    const qint64 units = InvestmentCalc::positionAt(*asset, QDate::currentDate()).units;
    return number(Money::roundToCents(InvestmentCalc::fromUnits(units) * price), kMoneyDecimals);
}

QString InvestmentsController::priceForValue(int assetIndex, const QString& value) const
{
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    double amount = 0;
    if (asset == nullptr || value.trimmed().isEmpty() || !parseNumber(value, amount)) {
        return {};
    }
    const qint64 units = InvestmentCalc::positionAt(*asset, QDate::currentDate()).units;
    if (units <= 0) {
        return {};
    }
    return number(InvestmentCalc::roundPrice(amount / InvestmentCalc::fromUnits(units)), InvestmentCalc::kPriceDecimals);
}

QString InvestmentsController::priceFieldText(double price) const
{
    return std::isfinite(price) ? number(InvestmentCalc::roundPrice(price), InvestmentCalc::kPriceDecimals) : QString();
}

bool InvestmentsController::setPrices(const QString& dateIso, const QVariantList& prices)
{
    QHash<int, double> byAsset;
    for (const QVariant& entry : prices) {
        const QVariantMap row = entry.toMap();
        const Data::InvestmentAsset* asset = assetAt(row.value(QStringLiteral("assetIndex")).toInt());
        const QString text = row.value(QStringLiteral("price")).toString();
        if (asset == nullptr || text.trimmed().isEmpty()) {
            continue;
        }
        double price = 0;
        if (!parseNumber(text, price)) {
            setError(tr("Could not save the values: the price of %1 is not a number.").arg(asset->name));
            return false;
        }
        byAsset.insert(asset->id, price);
    }
    if (byAsset.isEmpty()) {
        setError(tr("Could not save the values: enter at least one price."));
        return false;
    }
    if (!Database::instance().setAssetPrices(dateFromIso(dateIso), byAsset)) {
        setError(tr("Could not save the values: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

QVariantList InvestmentsController::operations(int assetIndex) const
{
    QVariantList rows;
    const Data::InvestmentAsset* asset = assetAt(assetIndex);
    if (asset == nullptr) {
        return rows;
    }
    const Fmt::Currency currency = m_currentIndex >= 0 ? Fmt::currencyFromCode(m_accountCurrencies.at(m_currentIndex))
                                                       : Fmt::currency();
    const QVector<Data::AssetOperation> sorted = InvestmentCalc::sorted(asset->operations);
    for (auto it = sorted.crbegin(); it != sorted.crend(); ++it) {
        const Data::AssetOperation& op = *it;
        QString kind;
        QString amount;
        const double gross = Money::roundToCents(op.quantity * op.unitPrice);
        switch (op.kind) {
        case Data::AssetOperationKind::Buy:
            kind = tr("Buy");
            amount = Fmt::money(-(gross + op.fees), currency, true);
            break;
        case Data::AssetOperationKind::Sell:
            kind = tr("Sell");
            amount = Fmt::money(gross - op.fees, currency, true);
            break;
        case Data::AssetOperationKind::Price:
            kind = tr("Price update");
            break;
        }
        const bool trade = op.kind != Data::AssetOperationKind::Price;
        rows.append(QVariantMap{
            {"id", op.id},
            {"dateText", Fmt::dateOrDash(op.date)},
            {"kindText", kind},
            {"unitsText", trade ? number(op.quantity, InvestmentCalc::kQuantityDecimals) : QString()},
            {"priceText", number(op.unitPrice, InvestmentCalc::kPriceDecimals, kMoneyDecimals)},
            {"feesText", trade && op.fees > 0 ? Fmt::money(op.fees, currency) : QString()},
            {"amountText", amount},
        });
    }
    return rows;
}

bool InvestmentsController::removeOperation(int operationId)
{
    if (!Database::instance().removeAssetOperation(operationId)) {
        setError(Database::instance().lastError());
        return false;
    }
    setError(QString());
    reload();
    return true;
}

QVariantList InvestmentsController::accountOperations() const
{
    struct Row {
        Data::AssetOperation op;
        int assetIndex;
    };
    QVector<Row> all;
    for (int i = 0; i < m_assets.size(); ++i) {
        for (const Data::AssetOperation& op : m_assets.at(i).operations) {
            all.append({op, i});
        }
    }
    // Newest first; on one day, the latest added first.
    std::sort(all.begin(), all.end(), [](const Row& a, const Row& b) {
        return a.op.date != b.op.date ? a.op.date > b.op.date : a.op.id > b.op.id;
    });
    const Fmt::Currency currency = m_currentIndex >= 0 ? Fmt::currencyFromCode(m_accountCurrencies.at(m_currentIndex))
                                                       : Fmt::currency();
    QVariantList rows;
    rows.reserve(all.size());
    for (const Row& row : all) {
        const Data::AssetOperation& op = row.op;
        const Data::InvestmentAsset& asset = m_assets.at(row.assetIndex);
        const double gross = Money::roundToCents(op.quantity * op.unitPrice);
        QString kind;
        QString kindText;
        QString amount;
        double flow = 0;
        switch (op.kind) {
        case Data::AssetOperationKind::Buy:
            kind = QStringLiteral("buy");
            kindText = tr("Buy");
            flow = -(gross + op.fees);
            amount = Fmt::money(flow, currency, true);
            break;
        case Data::AssetOperationKind::Sell:
            kind = QStringLiteral("sell");
            kindText = tr("Sell");
            flow = gross - op.fees;
            amount = Fmt::money(flow, currency, true);
            break;
        case Data::AssetOperationKind::Price:
            kind = QStringLiteral("price");
            kindText = tr("Price update");
            break;
        }
        const bool trade = op.kind != Data::AssetOperationKind::Price;
        rows.append(QVariantMap{
            {"id", op.id},
            {"assetIndex", row.assetIndex},
            {"assetId", asset.id},
            {"assetName", asset.name},
            {"kind", kind},
            {"kindText", kindText},
            {"dateIso", op.date.toString(Qt::ISODate)},
            {"dateText", Fmt::dateOrDash(op.date)},
            {"unitsText", trade ? number(op.quantity, InvestmentCalc::kQuantityDecimals) : QString()},
            {"priceText", number(op.unitPrice, InvestmentCalc::kPriceDecimals, kMoneyDecimals)},
            {"feesText", trade && op.fees > 0 ? Fmt::money(op.fees, currency) : QString()},
            {"amountText", amount},
            {"amount", flow},
            {"unitsField", trade ? number(op.quantity, InvestmentCalc::kQuantityDecimals) : QString()},
            {"priceField", number(op.unitPrice, InvestmentCalc::kPriceDecimals)},
            {"feesField", trade && op.fees > 0 ? number(op.fees, kMoneyDecimals) : QString()},
            {"linked", asset.market.isSet()},
        });
    }
    return rows;
}

bool InvestmentsController::updateOperation(int operationId, const QString& kind, const QString& dateIso,
                                            const QString& quantity, const QString& unitPrice, const QString& fees)
{
    Data::AssetOperation op;
    op.id = operationId;
    op.date = dateFromIso(dateIso);
    if (kind == QLatin1String("buy")) {
        op.kind = Data::AssetOperationKind::Buy;
    } else if (kind == QLatin1String("sell")) {
        op.kind = Data::AssetOperationKind::Sell;
    } else {
        op.kind = Data::AssetOperationKind::Price;
    }
    const bool trade = op.kind != Data::AssetOperationKind::Price;
    const QString feesText = fees.trimmed().isEmpty() ? QStringLiteral("0") : fees;
    if (!parseNumber(unitPrice, op.unitPrice)
        || (trade && (!parseNumber(quantity, op.quantity) || !parseNumber(feesText, op.fees)))) {
        setError(tr("Could not save the operation: a number is not valid."));
        return false;
    }
    if (!Database::instance().updateAssetOperation(op)) {
        setError(tr("Could not save the operation: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}

// ── Bulk import of the history ────────────────────────────────────────────────

QString InvestmentsController::readHistoryFile(const QUrl& fileUrl)
{
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(tr("Could not read the file: %1").arg(file.errorString()));
        return {};
    }
    const QByteArray bytes = file.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8.decode(bytes);
    if (utf8.hasError()) {
        text = QString::fromLatin1(bytes); // an export of an older spreadsheet
    }
    setError(QString());
    return text;
}

QVariantMap InvestmentsController::previewHistory(const QString& text) const
{
    using namespace AssetHistoryImport;
    const Parsed parsed = parse(text);
    QVariantMap result;
    result.insert(QStringLiteral("error"), parsed.error);
    if (!parsed.error.isEmpty()) {
        result.insert(QStringLiteral("rows"), QVariantList());
        result.insert(QStringLiteral("newCount"), 0);
        result.insert(QStringLiteral("duplicateCount"), 0);
        result.insert(QStringLiteral("errorCount"), 0);
        result.insert(QStringLiteral("newAssets"), QStringList());
        return result;
    }
    const Plan planned = plan(parsed, m_assets);
    const Fmt::Currency currency = m_currentIndex >= 0 ? Fmt::currencyFromCode(m_accountCurrencies.at(m_currentIndex))
                                                       : Fmt::currency();
    QVariantList rows;
    for (const PlannedRow& p : planned.rows) {
        const Row& row = p.row;
        const bool price = row.kind == Data::AssetOperationKind::Price;
        QString kind;
        switch (row.kind) {
        case Data::AssetOperationKind::Buy: kind = tr("Buy"); break;
        case Data::AssetOperationKind::Sell: kind = tr("Sell"); break;
        case Data::AssetOperationKind::Price: kind = tr("Price update"); break;
        }
        const bool readable = row.error.isEmpty();
        QString status = QStringLiteral("new");
        if (p.status == Status::Duplicate) {
            status = QStringLiteral("duplicate");
        } else if (p.status == Status::Error) {
            status = QStringLiteral("error");
        }
        rows.append(QVariantMap{
            {"line", row.line},
            {"dateText", Fmt::dateOrDash(row.date)},
            {"asset", row.assetName},
            {"kindText", readable ? kind : QString()},
            {"unitsText", readable && !price ? number(row.quantity, InvestmentCalc::kQuantityDecimals) : QString()},
            {"priceText", readable ? number(row.unitPrice, InvestmentCalc::kPriceDecimals, kMoneyDecimals) : QString()},
            {"feesText", readable && !price && row.fees > 0 ? Fmt::money(row.fees, currency) : QString()},
            {"status", status},
            {"message", p.message},
            {"newAsset", p.newAsset},
        });
    }
    result.insert(QStringLiteral("rows"), rows);
    result.insert(QStringLiteral("newCount"), planned.newCount);
    result.insert(QStringLiteral("duplicateCount"), planned.duplicateCount);
    result.insert(QStringLiteral("errorCount"), planned.errorCount);
    result.insert(QStringLiteral("newAssets"), planned.newAssets);
    return result;
}

bool InvestmentsController::importHistory(const QString& text)
{
    using namespace AssetHistoryImport;
    const int accountId = currentAccountId();
    if (accountId < 0) {
        setError(tr("Could not import the history: select an investment account first."));
        return false;
    }
    const Parsed parsed = parse(text);
    if (!parsed.error.isEmpty()) {
        setError(tr("Could not import the history: %1").arg(parsed.error));
        return false;
    }
    const Plan planned = plan(parsed, m_assets);
    if (planned.errorCount > 0) {
        setError(tr("Could not import the history: %n line(s) have an error. Correct them first.", nullptr,
                    planned.errorCount));
        return false;
    }
    QVector<Database::ImportedAssetOperation> rows;
    for (const PlannedRow& p : planned.rows) {
        if (p.status != Status::New) {
            continue;
        }
        Database::ImportedAssetOperation row;
        row.assetName = p.row.assetName;
        row.category = p.row.category;
        row.operation.date = p.row.date;
        row.operation.kind = p.row.kind;
        row.operation.quantity = p.row.quantity;
        row.operation.unitPrice = p.row.unitPrice;
        row.operation.fees = p.row.fees;
        rows.append(row);
    }
    if (rows.isEmpty()) {
        setError(tr("Could not import the history: the account already has every operation of the text."));
        return false;
    }
    int newAssets = 0;
    if (!Database::instance().importAssetOperations(accountId, rows, &newAssets)) {
        setError(tr("Could not import the history: %1").arg(Database::instance().lastError()));
        return false;
    }
    QStringList parts{tr("%n operation(s) added", nullptr, static_cast<int>(rows.size()))};
    if (newAssets > 0) {
        parts << tr("%n new asset(s)", nullptr, newAssets);
    }
    if (planned.duplicateCount > 0) {
        parts << tr("%n already in the account", nullptr, planned.duplicateCount);
    }
    m_importResult = parts.join(QStringLiteral(", "));
    setError(QString());
    reload();
    return true;
}
