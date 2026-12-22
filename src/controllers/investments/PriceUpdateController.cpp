#include "PriceUpdateController.h"

#include "InvestmentsController.h"
#include "calc/InvestmentCalc.h"
#include "db/Database.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMap>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kPercent = 100.0;
constexpr int kStaleDays = 7;
constexpr int kHistoryRows = 5;
constexpr int kMoneyDecimals = 2;
constexpr double kSameChange = 0.005; // a change under 0.005 %: "unchanged"

int toneOf(double value)
{
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString changeText(double pct)
{
    return QStringLiteral("%1%2 %").arg(pct >= 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', 2));
}

// The text of an amount for a field: "1549.8" → "1549,80" (no group separator).
QString fieldText(double value, int decimals)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(value, 'f', decimals);
}

// Up to `decimals` decimals, without the zeros at the end, for a field.
QString priceFieldText(double value)
{
    QString text = fieldText(value, InvestmentCalc::kPriceDecimals);
    const QChar point = QLocale().decimalPoint().at(0);
    const qsizetype dot = text.indexOf(point);
    if (dot < 0) {
        return text;
    }
    qsizetype end = text.size();
    while (end > dot + 1 + kMoneyDecimals && text.at(end - 1) == QLatin1Char('0')) {
        --end;
    }
    return text.left(end);
}

QString unitsText(qint64 units)
{
    QLocale locale;
    QString text = locale.toString(InvestmentCalc::fromUnits(units), 'f', InvestmentCalc::kQuantityDecimals);
    const QChar point = locale.decimalPoint().at(0);
    if (text.contains(point)) {
        while (text.endsWith(QLatin1Char('0'))) {
            text.chop(1);
        }
        if (text.endsWith(point)) {
            text.chop(1);
        }
    }
    return text;
}

QString shortDate(const QDate& date)
{
    return QLocale().toString(date, QStringLiteral("dd/MM"));
}

// "+1 234,56 €" for each currency, joined.
QString joinByCurrency(const QMap<int, qint64>& cents, bool plus)
{
    QStringList parts;
    for (auto it = cents.cbegin(); it != cents.cend(); ++it) {
        parts.append(Fmt::money(Money::fromCents(it.value()), static_cast<Fmt::Currency>(it.key()), plus));
    }
    return parts.join(QStringLiteral(" + "));
}

} // namespace

PriceUpdateController::PriceUpdateController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QDate PriceUpdateController::lastMarketDay(const QDate& today)
{
    QDate day = today.addDays(-1);
    while (day.dayOfWeek() > Qt::Friday) {
        day = day.addDays(-1);
    }
    return day;
}

QString PriceUpdateController::todayIso() const
{
    return QDate::currentDate().toString(Qt::ISODate);
}

const PriceUpdateController::Line* PriceUpdateController::lineOf(int assetId) const
{
    const auto it = std::find_if(m_lines.cbegin(), m_lines.cend(),
                                 [assetId](const Line& line) { return line.asset.id == assetId; });
    return it == m_lines.cend() ? nullptr : &*it;
}

void PriceUpdateController::setError(const QString& error)
{
    if (error == m_error) {
        return;
    }
    m_error = error;
    emit errorChanged();
}

void PriceUpdateController::reload()
{
    m_lines.clear();
    m_onlineRows.clear();
    m_manualRows.clear();
    m_history.clear();
    m_onlineUpToDate = 0;
    m_dueCount = 0;
    m_hasAccounts = false;

    const QDate today = QDate::currentDate();
    const QDate marketDay = lastMarketDay(today);
    QMap<int, qint64> stored;
    QDate lastManual;
    // The price updates of the user, by date: the names of their lines.
    QMap<QDate, QStringList> updates;

    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        m_hasAccounts = true;
        const Fmt::Currency currency = Fmt::currencyFromCode(account.currency);
        for (const Data::InvestmentAsset& asset : Database::instance().loadInvestmentAssets(account.id)) {
            for (const Data::AssetOperation& op : asset.operations) {
                if (op.kind == Data::AssetOperationKind::Price && !updates[op.date].contains(asset.name)) {
                    updates[op.date].append(asset.name);
                }
            }
            const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
            if (position.units <= 0) {
                continue;
            }
            m_lines.append(Line{asset, account.id, account.name, account.currency});
            stored[static_cast<int>(currency)] += position.valueCents;
            const QString sub = tr("%1 unit(s) · %2").arg(unitsText(position.units), account.name);

            if (!asset.onlinePrices.isEmpty()) {
                // The last online price, and the change since the price before it.
                const Data::DatedPrice& last = asset.onlinePrices.last();
                QString change;
                int tone = 0;
                if (asset.onlinePrices.size() > 1) {
                    const double before = asset.onlinePrices.at(asset.onlinePrices.size() - 2).price;
                    if (before > 0) {
                        const double pct = (last.price - before) / before * kPercent;
                        change = changeText(pct);
                        tone = std::abs(pct) < kSameChange ? 0 : toneOf(pct);
                    }
                }
                const bool upToDate = last.date >= marketDay;
                m_onlineUpToDate += upToDate ? 1 : 0;
                QStringList symbolSub;
                if (!asset.market.name.isEmpty()) {
                    symbolSub.append(asset.market.name);
                }
                if (!asset.market.currency.isEmpty()) {
                    symbolSub.append(asset.market.currency);
                }
                m_onlineRows.append(QVariantMap{
                    {"assetId", asset.id},
                    {"accountId", account.id},
                    {"name", asset.name},
                    {"subText", sub},
                    {"symbol", asset.market.symbol},
                    {"symbolSub", symbolSub.join(QStringLiteral(" · "))},
                    {"priceText", Fmt::money(last.price, currency)},
                    {"dateText", shortDate(last.date)},
                    {"changeText", change},
                    {"tone", tone},
                    {"valueText", Fmt::money(Money::fromCents(position.valueCents), currency)},
                    {"upToDate", upToDate},
                    {"stateText", upToDate ? tr("up to date") : tr("price of %1").arg(shortDate(last.date))},
                });
                continue;
            }

            const bool stale = !position.priceDate.isValid() || position.priceDate.daysTo(today) > kStaleDays;
            m_dueCount += stale ? 1 : 0;
            if (position.priceDate.isValid() && (!lastManual.isValid() || position.priceDate > lastManual)) {
                lastManual = position.priceDate;
            }
            const qint64 age = position.priceDate.isValid() ? position.priceDate.daysTo(today) : 0;
            m_manualRows.append(QVariantMap{
                {"assetId", asset.id},
                {"accountId", account.id},
                {"name", asset.name},
                {"subText", sub},
                {"storedPriceText", position.priceDate.isValid() ? Fmt::money(position.unitPrice, currency) : QStringLiteral("—")},
                {"storedDateText", !position.priceDate.isValid() ? QString()
                                   : stale ? tr("%1 · %2 days ago").arg(shortDate(position.priceDate)).arg(age)
                                           : shortDate(position.priceDate)},
                {"stale", stale},
                {"currencySymbol", Fmt::currencySymbol(currency)},
            });
        }
    }

    // The last updates of the user, newest first.
    for (auto it = updates.cend(); it != updates.cbegin() && m_history.size() < kHistoryRows;) {
        --it;
        const qint64 age = it.key().daysTo(today);
        QString ageText;
        if (age <= 0) {
            ageText = tr("today");
        } else if (age == 1) {
            ageText = tr("yesterday");
        } else {
            ageText = tr("%1 days ago").arg(age);
        }
        m_history.append(QVariantMap{
            {"dateText", shortDate(it.key())},
            {"detailText", it.value().size() == 1 ? tr("%1 only").arg(it.value().first())
                                                  : tr("%1 prices").arg(it.value().size())},
            {"ageText", ageText},
        });
    }

    m_storedValueText = joinByCurrency(stored, false);
    m_lastManualDateText = Fmt::dateOrDash(lastManual);
    if (!lastManual.isValid()) {
        m_lastManualDateText.clear();
    }
    emit changed();
}

QString PriceUpdateController::valueFor(int assetId, const QString& unitPrice) const
{
    const Line* line = lineOf(assetId);
    double price = 0;
    if (line == nullptr || unitPrice.trimmed().isEmpty() || !InvestmentsController::parseNumber(unitPrice, price)) {
        return {};
    }
    const qint64 units = InvestmentCalc::positionAt(line->asset, QDate::currentDate()).units;
    return fieldText(Money::roundToCents(InvestmentCalc::fromUnits(units) * price), kMoneyDecimals);
}

QString PriceUpdateController::priceFor(int assetId, const QString& value) const
{
    const Line* line = lineOf(assetId);
    double amount = 0;
    if (line == nullptr || value.trimmed().isEmpty() || !InvestmentsController::parseNumber(value, amount)) {
        return {};
    }
    const qint64 units = InvestmentCalc::positionAt(line->asset, QDate::currentDate()).units;
    if (units <= 0) {
        return {};
    }
    return priceFieldText(InvestmentCalc::roundPrice(amount / InvestmentCalc::fromUnits(units)));
}

QVariantMap PriceUpdateController::changeFor(int assetId, const QString& unitPrice) const
{
    const Line* line = lineOf(assetId);
    double price = 0;
    if (line == nullptr || unitPrice.trimmed().isEmpty() || !InvestmentsController::parseNumber(unitPrice, price)) {
        return QVariantMap{{"text", QString()}, {"tone", 0}};
    }
    const InvestmentCalc::Position position = InvestmentCalc::positionAt(line->asset, QDate::currentDate());
    if (!position.priceDate.isValid() || position.unitPrice <= 0) {
        return QVariantMap{{"text", QString()}, {"tone", 0}};
    }
    const double pct = (price - position.unitPrice) / position.unitPrice * kPercent;
    if (std::abs(pct) < kSameChange) {
        return QVariantMap{{"text", tr("unchanged")}, {"tone", 0}};
    }
    return QVariantMap{{"text", changeText(pct)}, {"tone", toneOf(pct)}};
}

bool PriceUpdateController::readEntries(const QVariantList& entries, QHash<int, double>& prices, QString* badName) const
{
    for (const QVariant& entry : entries) {
        const QVariantMap row = entry.toMap();
        const Line* line = lineOf(row.value(QStringLiteral("assetId")).toInt());
        const QString text = row.value(QStringLiteral("price")).toString();
        if (line == nullptr || text.trimmed().isEmpty()) {
            continue;
        }
        double price = 0;
        if (!InvestmentsController::parseNumber(text, price) || !InvestmentCalc::isValidPrice(price)) {
            if (badName != nullptr) {
                *badName = line->asset.name;
            }
            return false;
        }
        prices.insert(line->asset.id, price);
    }
    return true;
}

QVariantMap PriceUpdateController::preview(const QVariantList& entries) const
{
    QHash<int, double> prices;
    readEntries(entries, prices, nullptr);
    const QDate today = QDate::currentDate();
    QMap<int, qint64> value;
    QMap<int, qint64> delta;
    for (const Line& line : m_lines) {
        const InvestmentCalc::Position position = InvestmentCalc::positionAt(line.asset, today);
        const int currency = static_cast<int>(Fmt::currencyFromCode(line.currency));
        qint64 cents = position.valueCents;
        if (prices.contains(line.asset.id)) {
            cents = Money::toCents(Money::roundToCents(InvestmentCalc::fromUnits(position.units) * prices.value(line.asset.id)));
        }
        value[currency] += cents;
        delta[currency] += cents - position.valueCents;
    }
    qint64 sum = 0;
    for (const qint64 cents : std::as_const(delta)) {
        sum += cents;
    }
    return QVariantMap{
        {"valueText", joinByCurrency(value, false)},
        {"deltaText", joinByCurrency(delta, true)},
        {"tone", toneOf(static_cast<double>(sum))},
        {"count", static_cast<int>(prices.size())},
    };
}

bool PriceUpdateController::save(const QString& dateIso, const QVariantList& entries)
{
    QHash<int, double> prices;
    QString badName;
    if (!readEntries(entries, prices, &badName)) {
        setError(tr("Could not save the prices: the price of %1 is not a number.").arg(badName));
        return false;
    }
    if (prices.isEmpty()) {
        setError(tr("Could not save the prices: enter at least one price."));
        return false;
    }
    const QDate date = QDate::fromString(dateIso, Qt::ISODate);
    if (!date.isValid()) {
        setError(tr("Could not save the prices: the date is not valid."));
        return false;
    }
    if (!Database::instance().setAssetPrices(date, prices)) {
        setError(tr("Could not save the prices: %1").arg(Database::instance().lastError()));
        return false;
    }
    setError(QString());
    reload();
    return true;
}
