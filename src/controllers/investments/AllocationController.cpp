#include "AllocationController.h"

#include "AssetProfileText.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "db/Database.h"
#include "market/MarketDataProvider.h"
#include "market/SavedRates.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDateTime>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <utility>

using Allocation::Dimension;
using Allocation::Line;
using KpiHelp::explained;

namespace {

const QString kEuro = QStringLiteral("EUR");
constexpr double kPercent = 100.0;
constexpr double kLineFall = 0.2;      // "If the largest line loses 20 %"
constexpr int kMaxFxDays = 365;
constexpr int kRateDays = 2 * 366;     // the history of the rates: the longest period, and the one before
constexpr int kMinFxDays = 7;
constexpr int kRateDecimals = 4;
constexpr double kStart = 100.0;       // the first value of each line of the chart
constexpr double kAxisMargin = 0.1;    // of the range, above and under the lines
constexpr double kMinAxisMargin = 0.2;

int toneOf(double cents)
{
    const qint64 whole = std::llround(cents);
    return whole > 0 ? 1 : (whole < 0 ? -1 : 0);
}

QString percentText(double pct, int decimals = 1)
{
    if (!std::isfinite(pct)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(pct >= 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', decimals));
}

QString shareText(double share)
{
    return QStringLiteral("%1 %").arg(QLocale().toString(share * kPercent, 'f', 1));
}

double ratio(double part, double whole)
{
    return whole != 0 ? part / whole : 0.0;
}

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

QString labelOf(Dimension dimension, const QString& key)
{
    switch (dimension) {
    case Dimension::Category: return key.isEmpty() ? AllocationController::tr("No category") : key;
    case Dimension::Region: return AssetProfileText::region(key);
    case Dimension::Sector: return AssetProfileText::sector(key);
    case Dimension::RiskCurrency:
    case Dimension::QuoteCurrency: return AssetProfileText::currency(key);
    }
    return key;
}

// A currency with a rate against the euro: not the euro, "several" or "none".
bool isForeign(const QString& currency)
{
    return !currency.isEmpty() && currency != kEuro && currency != Data::kCurrencySeveral && currency != Data::kProfileNone;
}

} // namespace

AllocationController::AllocationController(QObject* parent)
    : QObject(parent)
{
    connect(&Market::provider(), &Market::MarketDataProvider::dayPricesReady, this, &AllocationController::onDayPrices);
    reload();
}

bool AllocationController::inEuros() const
{
    return Fmt::currencyFromCode(m_currency) == Fmt::Currency::EUR;
}

QString AllocationController::money(double cents, bool plus, bool whole) const
{
    const Fmt::Currency currency = Fmt::currencyFromCode(m_currency);
    if (whole) {
        // Fmt::money() always shows the cents: ",00" here.
        return Fmt::money(std::round(cents / kPercent), currency, plus).remove(QStringLiteral(",00"));
    }
    return Fmt::money(Money::fromCents(std::llround(cents)), currency, plus);
}

void AllocationController::setAccountIndex(int index)
{
    if (index == m_accountIndex || index < 0 || index >= m_accountIds.size()) {
        return;
    }
    m_accountIndex = index;
    loadLines();
    compute();
    refreshRates();
}

void AllocationController::reload()
{
    const bool first = m_accountIndex < 0;
    const int selectedId = first ? -1 : m_accountIds.at(m_accountIndex);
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
    // "All accounts": the sums mean something only in one currency.
    const bool oneCurrency = std::all_of(m_accountCurrencies.cbegin(), m_accountCurrencies.cend(),
        [this](const QString& code) {
            return Fmt::currencyFromCode(code) == Fmt::currencyFromCode(m_accountCurrencies.first());
        });
    if (m_accountIds.size() >= 2 && oneCurrency) {
        m_accountIds.append(-1);
        m_accountCurrencies.append(m_accountCurrencies.first());
        m_accountNames.append(tr("All accounts"));
    }
    m_accountIndex = static_cast<int>(m_accountIds.indexOf(selectedId));
    if (m_accountIndex < 0 && !m_accountIds.isEmpty()) {
        m_accountIndex = 0;
    }
    loadTypes();
    loadLines();
    compute();
}

void AllocationController::loadTypes()
{
    QStringList used;
    for (const int id : std::as_const(m_accountIds)) {
        if (id < 0) {
            continue;
        }
        for (const Data::InvestmentAsset& asset : Database::instance().loadInvestmentAssets(id)) {
            const QString name = asset.category.toLower();
            if (!name.isEmpty() && !used.contains(name)) {
                used.append(name);
            }
        }
    }
    used.sort();
    m_typeOrder.clear();
    for (const Data::AssetCategory& category : Database::instance().loadAssetCategories()) {
        if (used.removeOne(category.name.toLower())) {
            m_typeOrder.append(category.name.toLower());
        }
    }
    m_typeOrder += used; // a category that is not in the list any more
}

void AllocationController::loadLines()
{
    m_lines.clear();
    m_currency.clear();
    if (m_accountIndex < 0) {
        return;
    }
    m_currency = m_accountCurrencies.at(m_accountIndex);
    QVector<Data::InvestmentAsset> assets;
    QHash<int, QString> currencies;
    for (int i = 0; i < m_accountIds.size(); ++i) {
        const int id = m_accountIds.at(i);
        if (id >= 0 && (m_accountIds.at(m_accountIndex) == -1 || i == m_accountIndex)) {
            assets += Database::instance().loadInvestmentAssets(id);
            currencies.insert(id, m_accountCurrencies.at(i));
        }
    }
    m_lines = Allocation::lines(assets, currencies, QDate::currentDate());
}

QVariantList AllocationController::groupRows(Dimension dimension) const
{
    const auto total = static_cast<double>(Allocation::totalCents(m_lines));
    QVariantList list;
    for (const Allocation::Group& group : Allocation::groups(m_lines, dimension)) {
        const double share = ratio(static_cast<double>(group.valueCents), total);
        const double countShare = ratio(group.count, static_cast<double>(m_lines.size()));
        const auto gain = static_cast<double>(group.valueCents - group.costCents);
        list.append(QVariantMap{
            {"key", dimension == Dimension::Category ? group.key.toLower() : group.key},
            {"label", labelOf(dimension, group.key)},
            {"count", group.count},
            {"countText", tr("%n line(s)", nullptr, group.count)},
            {"countShare", countShare},
            {"countShareText", shareText(countShare)},
            {"share", share},
            {"shareText", shareText(share)},
            {"valueCents", static_cast<double>(group.valueCents)},
            {"costCents", static_cast<double>(group.costCents)},
            {"valueText", money(static_cast<double>(group.valueCents), false, true)},
            {"gainPctText", group.costCents > 0
                                ? percentText(gain / static_cast<double>(group.costCents) * kPercent) : QStringLiteral("—")},
            {"tone", toneOf(gain)},
        });
    }
    return list;
}

void AllocationController::compute()
{
    const auto total = static_cast<double>(Allocation::totalCents(m_lines));
    double cost = 0;
    m_rows.clear();
    m_unclassified = 0;
    for (const Line& line : std::as_const(m_lines)) {
        cost += static_cast<double>(line.costCents);
        m_unclassified += line.profile.isComplete() ? 0 : 1;
        const auto value = static_cast<double>(line.valueCents);
        const double gain = value - static_cast<double>(line.costCents);
        m_rows.append(QVariantMap{
            {"name", line.name},
            {"category", line.category.toLower()},
            {"region", line.profile.region},
            {"sector", line.profile.sector},
            {"risk", line.profile.riskCurrency},
            {"quote", line.quoteCurrency},
            {"typeText", labelOf(Dimension::Category, line.category)},
            {"regionText", labelOf(Dimension::Region, line.profile.region)},
            {"sectorText", labelOf(Dimension::Sector, line.profile.sector)},
            {"typeIndex", m_typeOrder.indexOf(line.category.toLower())},
            {"share", ratio(value, total)},
            {"shareText", shareText(ratio(value, total))},
            {"valueText", money(value)},
            {"costText", money(static_cast<double>(line.costCents))},
            {"gainText", money(gain, true)},
            {"gainPctText", line.costCents > 0 ? percentText(gain / static_cast<double>(line.costCents) * kPercent)
                                               : QStringLiteral("—")},
            {"tone", toneOf(gain)},
        });
    }

    m_typeGroups = groupRows(Dimension::Category);
    m_regionGroups = groupRows(Dimension::Region);
    m_sectorGroups = groupRows(Dimension::Sector);
    m_riskGroups = groupRows(Dimension::RiskCurrency);
    m_quoteGroups = groupRows(Dimension::QuoteCurrency);
    m_types.clear();
    for (const QVariant& group : std::as_const(m_typeGroups)) {
        const QVariantMap map = group.toMap();
        m_types.append(QVariantMap{{"label", map.value("label")},
                                   {"typeIndex", m_typeOrder.indexOf(map.value("key").toString())}});
    }

    m_kpis.clear();
    if (!m_lines.isEmpty()) {
        const Line& largest = m_lines.first();
        const auto largestValue = static_cast<double>(largest.valueCents);
        const double equal = Allocation::equalLines(m_lines);
        const double gain = total - cost;
        m_kpis = {
            explained(kpi(tr("Current Value"), money(total), tr("%n line(s)", nullptr, static_cast<int>(m_lines.size())), 0),
                      tr("What the lines of these accounts are worth today."),
                      tr("units held × last known price, for each line.")),
            explained(kpi(tr("Unrealized Gain"), money(gain, true),
                          tr("%1 on the units held").arg(percentText(ratio(gain, cost) * kPercent)), toneOf(gain)),
                      tr("What you would gain or lose if you sold the units held at the last known price, before fees and taxes."),
                      tr("value − cost of the units held, with the buying fees. In %: gain ÷ this cost.")),
            explained(kpi(tr("Largest line"), shareText(ratio(largestValue, total)), largest.name, 0),
                      tr("The weight of your biggest line. A high share means that you depend a lot on it."),
                      tr("value of the line ÷ value of all the lines.")),
            explained(kpi(tr("Real diversification"),
                          tr("%1 lines").arg(QLocale().toString(equal, 'f', 1)),
                          tr("for %n line(s) held", nullptr, static_cast<int>(m_lines.size())), 0),
                      tr("How many lines you would have if they all had the same size, for the same concentration. "
                         "An ETF counts as one line, even when it holds many companies."),
                      tr("1 ÷ the sum of the squares of the shares of the lines.")),
            explained(kpi(tr("If the largest line loses 20 %"), money(-largestValue * kLineFall, true, true),
                          tr("%1 on the portfolio").arg(percentText(-ratio(largestValue * kLineFall, total) * kPercent)), -1),
                      tr("What a fall of 20 % of your biggest line alone would take from the portfolio."),
                      tr("value of the line × 20 %. In %: this loss ÷ value of all the lines.")),
        };
    }
    computeFx();
    emit changed();
}

void AllocationController::setMovePercent(int percent)
{
    percent = std::clamp(percent, 1, kMaxMove);
    if (percent == m_movePercent) {
        return;
    }
    m_movePercent = percent;
    computeFx();
}

void AllocationController::setFxDays(int days)
{
    days = days == Periods::kThisYear ? days : std::clamp(days, kMinFxDays, kMaxFxDays);
    if (days == m_fxDays) {
        return;
    }
    m_fxDays = days;
    computeFx();
}

void AllocationController::refreshRates()
{
    m_rateRequests.clear(); // an answer that is late is ignored
    if (inEuros()) {
        const QDate today = QDate::currentDate();
        for (const Allocation::Group& group : Allocation::groups(m_lines, Dimension::RiskCurrency)) {
            if (isForeign(group.key)) {
                m_rateRequests.insert(Market::provider().requestDayPrices(Market::provider().rateSymbol(group.key),
                                                                          today.addDays(-kRateDays), today),
                                      group.key);
            }
        }
    }
    emit fxChanged();
}

void AllocationController::onDayPrices(int requestId, const Market::DayPrices& prices, const QString& error)
{
    if (!m_rateRequests.contains(requestId)) {
        return; // the answer of another controller, or of an older request
    }
    const QString currency = m_rateRequests.take(requestId);
    QVector<Data::DatedPrice> rates;
    for (const Data::DatedPrice& rate : prices.prices) {
        if (rate.date.isValid() && Market::hasValue(rate.price) && rate.price > 0) {
            rates.append(rate);
        }
    }
    if (error.isEmpty() && !rates.isEmpty()) { // a failure keeps the last rates
        std::sort(rates.begin(), rates.end(),
                  [](const Data::DatedPrice& a, const Data::DatedPrice& b) { return a.date < b.date; });
        m_rates.insert(currency, rates);
        SavedRates::save(currency, rates.last().price, rates.last().date);
    }
    computeFx();
}

QVector<Data::DatedPrice> AllocationController::periodRates(const QString& currency) const
{
    return ratesBetween(currency, fxStart(), QDate::currentDate());
}

QVector<Data::DatedPrice> AllocationController::ratesBetween(const QString& currency, const QDate& from, const QDate& to) const
{
    QVector<Data::DatedPrice> kept;
    for (const Data::DatedPrice& rate : m_rates.value(currency)) {
        if (rate.date >= from && rate.date <= to) {
            kept.append(rate);
        }
    }
    return kept;
}

QDate AllocationController::fxStart() const
{
    const QDate today = QDate::currentDate();
    return m_fxDays == Periods::kThisYear ? Periods::firstDay(m_fxDays, today).addDays(-1) : today.addDays(-m_fxDays);
}

QDate AllocationController::fxBefore(const QDate& day) const
{
    return m_fxDays == Periods::kThisYear ? Periods::before(m_fxDays, day) : day.addDays(-m_fxDays);
}

QString AllocationController::fxComparedText() const
{
    return m_fxDays == Periods::kThisYear ? PeriodText::before(m_fxDays, QDate::currentDate()) : PeriodText::daysBefore(m_fxDays);
}

QStringList AllocationController::notes() const
{
    QStringList notCounted;
    QStringList several;
    int unknown = 0;
    double notCountedValue = 0;
    double severalValue = 0;
    double unknownValue = 0;
    for (const Line& line : m_lines) {
        const QString& currency = line.profile.riskCurrency;
        const auto value = static_cast<double>(line.valueCents);
        if (currency.isEmpty()) {
            ++unknown;
            unknownValue += value;
        } else if (currency == Data::kProfileNone) {
            notCounted.append(line.name);
            notCountedValue += value;
        } else if (currency == Data::kCurrencySeveral) {
            several.append(line.name);
            severalValue += value;
        }
    }
    QStringList list;
    if (unknown > 0) {
        list.append(tr("%n line(s) with no risk currency (%1): not counted.", nullptr, unknown)
                        .arg(money(unknownValue, false, true)));
    }
    if (!several.isEmpty()) {
        list.append(tr("Several currencies, not counted: %1 (%2). The part of each currency is not known.")
                        .arg(several.join(QStringLiteral(", ")), money(severalValue, false, true)));
    }
    if (!notCounted.isEmpty()) {
        list.append(tr("No currency, not counted: %1 (%2). Their price can be in dollars, but they depend on no country.")
                        .arg(notCounted.join(QStringLiteral(", ")), money(notCountedValue, false, true)));
    }
    if (hasExposure()) {
        list.append(tr("Already passed: as if you held the same units from the start of the period."));
    }
    list.append(tr("A company in euros that sells in dollars also has an indirect risk, which is not counted."));
    return list;
}

void AllocationController::computeFx()
{
    m_fxRows.clear();
    m_fxKpis.clear();
    m_fxSeries.clear();
    m_seriesCurrencies.clear();
    m_fxNotes.clear();
    m_fxDatesText.clear();
    if (!inEuros() || m_lines.isEmpty()) {
        emit fxChanged();
        return;
    }
    const auto total = static_cast<double>(Allocation::totalCents(m_lines));
    double exposed = 0;
    double up = 0;
    double down = 0;
    double past = 0;
    bool pastKnown = true; // every currency has a rate at the start and at the end
    double low = kStart;
    double high = kStart;
    QDate firstDay;
    QDate lastDay;
    QStringList names;
    QStringList comparedMoves; // "Dollar +13,1 %", over the period before
    for (const Allocation::Group& group : Allocation::groups(m_lines, Dimension::RiskCurrency)) {
        if (!isForeign(group.key)) {
            continue;
        }
        QStringList lineNames;
        for (const Line& line : std::as_const(m_lines)) {
            if (line.profile.riskCurrency == group.key) {
                lineNames.append(line.name);
            }
        }
        const QString name = AssetProfileText::currency(group.key);
        const double rowUp = Allocation::currencyEffect(group.valueCents, m_movePercent);
        const double rowDown = Allocation::currencyEffect(group.valueCents, -m_movePercent);
        const QVector<Data::DatedPrice> rates = periodRates(group.key);
        const bool hasPast = rates.size() >= 2;
        const double rowPast = hasPast
            ? Allocation::pastCurrencyEffect(group.valueCents, rates.first().price, rates.last().price) : 0.0;
        const QString changeText = hasPast
            ? percentText((rates.last().price / rates.first().price - 1.0) * kPercent) : QStringLiteral("—");
        const QVector<Data::DatedPrice> earlier = ratesBetween(group.key, fxBefore(fxStart()), fxBefore(QDate::currentDate()));
        if (earlier.size() >= 2) {
            comparedMoves.append(name + QLatin1Char(' ')
                                 + percentText((earlier.last().price / earlier.first().price - 1.0) * kPercent));
        }
        names.append(name);
        exposed += static_cast<double>(group.valueCents);
        up += rowUp;
        down += rowDown;
        past += rowPast;
        pastKnown = pastKnown && hasPast;
        m_fxRows.append(QVariantMap{
            {"currency", name},
            {"linesText", lineNames.join(QStringLiteral(", "))},
            {"valueText", money(static_cast<double>(group.valueCents), false, true)},
            {"upText", money(rowUp, true, true)},
            {"upTone", toneOf(rowUp)},
            {"downText", money(rowDown, true, true)},
            {"downTone", toneOf(rowDown)},
            {"changeText", changeText},
            {"pastText", hasPast ? money(rowPast, true, true) : QStringLiteral("—")},
            {"pastTone", hasPast ? toneOf(rowPast) : 0},
        });
        if (hasPast && m_seriesCurrencies.size() < kMaxSeries) {
            m_seriesCurrencies.append(group.key);
            m_fxSeries.append(QVariantMap{
                {"label", name},
                {"rateText", QLocale().toString(rates.last().price, 'f', kRateDecimals)},
                {"changeText", changeText},
            });
            for (const Data::DatedPrice& rate : rates) {
                const double value = rate.price / rates.first().price * kStart;
                low = std::min(low, value);
                high = std::max(high, value);
            }
            firstDay = firstDay.isValid() ? std::min(firstDay, rates.first().date) : rates.first().date;
            lastDay = lastDay.isValid() ? std::max(lastDay, rates.last().date) : rates.last().date;
        }
    }
    if (firstDay.isValid()) {
        const double margin = std::max((high - low) * kAxisMargin, kMinAxisMargin);
        m_fxMin = low - margin;
        m_fxMax = high + margin;
        m_fxMinTimeMs = msOf(firstDay);
        m_fxMaxTimeMs = msOf(lastDay);
        m_fxDatesText = tr("Start = 100 on %1. Rates of %2 on %3.")
                            .arg(Fmt::dateOrDash(firstDay), Market::provider().sourceName(), Fmt::dateOrDash(lastDay));
    }
    if (hasExposure()) {
        const auto onPortfolio = [total](double cents) {
            return tr("%1 on the portfolio").arg(percentText(ratio(cents, total) * kPercent, 2));
        };
        m_fxKpis = {
            explained(kpi(tr("Exposed to the exchange rate"), shareText(ratio(exposed, total)),
                          tr("%1 in: %2").arg(money(exposed, false, true), names.join(QStringLiteral(", "))), 0),
                      tr("The part of your portfolio whose value depends on another currency than the euro."),
                      tr("value of the lines with this risk currency ÷ value of all the lines.")),
            explained(kpi(tr("The risk: the euro gains %1 %").arg(m_movePercent), money(up, true, true), onPortfolio(up), toneOf(up)),
                      tr("What you lose when the euro goes up against the other currencies and your assets keep their price in "
                         "their own currency."),
                      tr("value ÷ (1 + %1 %) − value, for each currency.").arg(m_movePercent)),
            explained(kpi(tr("The euro loses %1 %").arg(m_movePercent), money(down, true, true), onPortfolio(down), toneOf(down)),
                      tr("What you gain when the euro goes down against the other currencies and your assets keep their price in "
                         "their own currency."),
                      tr("value ÷ (1 − %1 %) − value, for each currency.").arg(m_movePercent)),
            explained(kpi(m_fxDays == Periods::kThisYear ? tr("Already passed, this year") : tr("Already passed, on %1 days").arg(m_fxDays), pastKnown ? money(past, true, true) : QStringLiteral("—"),
                          pastKnown ? onPortfolio(past) : (fxRunning() ? tr("Reading the rates…") : tr("Some rates are not available.")),
                          pastKnown ? toneOf(past) : 0),
                      tr("The part of today's value that comes from the move of the euro over the period, as if you held the same "
                         "units from the start."),
                      tr("value × (1 − euro rate now ÷ euro rate at the start), for each currency.")),
        };
    }
    m_fxNotes = notes();
    if (!comparedMoves.isEmpty()) {
        m_fxNotes.prepend(tr("Move of the euro, %1").arg(PeriodText::figure(fxComparedText(), comparedMoves.join(QStringLiteral(", ")))));
    }
    emit fxChanged();
}

QVariantList AllocationController::fxPoints(int series) const
{
    QVariantList points;
    if (series < 0 || series >= m_seriesCurrencies.size()) {
        return points;
    }
    const QVector<Data::DatedPrice> rates = periodRates(m_seriesCurrencies.at(series));
    for (const Data::DatedPrice& rate : rates) {
        points.append(QVariantMap{{"t", msOf(rate.date)}, {"index", rate.price / rates.first().price * kStart},
                                  {"rate", rate.price}});
    }
    return points;
}
