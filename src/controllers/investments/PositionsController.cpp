#include "PositionsController.h"

#include "calc/InvestmentCalc.h"
#include "calc/YearGains.h"
#include "db/Database.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QRegularExpression>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr double kPercent = 100.0;
constexpr int kStaleDays = 7;
constexpr int kSparkWeeks = 52;  // the small chart of a line: 12 months
constexpr int kWeekDays = 7;
constexpr int kMaxInitials = 2;
constexpr int kShortWordLength = 4; // "ETF", "SCPI": a kind, not a name

int toneOf(qint64 value)
{
    if (value > 0) {
        return 1;
    }
    return value < 0 ? -1 : 0;
}

QString percentText(double pct)
{
    if (!std::isfinite(pct)) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1%2 %").arg(pct >= 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', 1));
}

// Up to `decimals` decimals, without the zeros at the end (as InvestmentsController).
QString number(double value, int decimals, int minDecimals = 0)
{
    QLocale locale;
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
        --end;
    }
    return text.left(end);
}

QString gainText(qint64 gainCents, qint64 costCents, Fmt::Currency currency)
{
    const double pct = costCents > 0 ? static_cast<double>(gainCents) / static_cast<double>(costCents) * kPercent : 0.0;
    return QStringLiteral("%1 · %2").arg(Fmt::money(Money::fromCents(gainCents), currency, true), percentText(pct));
}

QString weightText(double weight)
{
    return QStringLiteral("%1 %").arg(QLocale().toString(weight * kPercent, 'f', 0));
}

} // namespace

PositionsController::PositionsController(QObject* parent)
    : QObject(parent)
{
    reload();
}

void PositionsController::setAccountId(int accountId)
{
    if (accountId == m_accountId) {
        return;
    }
    m_accountId = accountId;
    compute();
}

void PositionsController::setCategory(const QString& category)
{
    if (category == m_category) {
        return;
    }
    m_category = category;
    compute();
}

void PositionsController::setGroupBy(const QString& groupBy)
{
    const QString value = groupBy == QLatin1String("category") || groupBy == QLatin1String("none")
        ? groupBy : QStringLiteral("account");
    if (value == m_groupBy) {
        return;
    }
    m_groupBy = value;
    compute();
}

void PositionsController::setSearch(const QString& search)
{
    if (search == m_search) {
        return;
    }
    m_search = search;
    compute();
}

QString PositionsController::initialsOf(const QString& name)
{
    static const QRegularExpression separators(QStringLiteral("[^\\p{L}\\p{N}]+"));
    QStringList words = name.split(separators, Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return QStringLiteral("?");
    }
    // "ETF MSCI World": the kind of the fund says nothing of the line.
    if (words.size() > 2 && words.first().size() <= kShortWordLength && words.first() == words.first().toUpper()) {
        words.removeFirst();
    }
    if (words.size() == 1) {
        // "TotalEnergies" → "TE"; "Bitcoin" → "B".
        QString capitals;
        for (const QChar c : words.first()) {
            if (c.isUpper()) {
                capitals += c;
            }
        }
        return capitals.size() >= kMaxInitials ? capitals.left(kMaxInitials) : words.first().left(1).toUpper();
    }
    return (words.at(0).left(1) + words.at(1).left(1)).toUpper();
}

void PositionsController::reload()
{
    m_accounts.clear();
    for (const Data::Account& account : Database::instance().loadAccounts()) {
        if (!Data::isInvestment(account)) {
            continue;
        }
        m_accounts.append(Account{account.id, account.name, account.currency,
                                  Database::instance().loadInvestmentAssets(account.id)});
    }
    compute();
}

void PositionsController::setYear(int year)
{
    if (year == m_year || !m_years.contains(QString::number(year))) {
        return;
    }
    m_year = year;
    computeYear(QDate::currentDate());
    emit changed();
}

bool PositionsController::isKept(const Account& account, const Data::InvestmentAsset& asset) const
{
    if (m_accountId >= 0 && account.id != m_accountId) {
        return false;
    }
    if (m_category == QLatin1String("-") ? !asset.category.isEmpty()
                                         : !m_category.isEmpty()
                                               && asset.category.compare(m_category, Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString needle = m_search.trimmed();
    return needle.isEmpty() || asset.name.contains(needle, Qt::CaseInsensitive)
        || asset.category.contains(needle, Qt::CaseInsensitive)
        || asset.market.symbol.contains(needle, Qt::CaseInsensitive)
        || asset.market.name.contains(needle, Qt::CaseInsensitive);
}

void PositionsController::computeYear(const QDate& today)
{
    m_years.clear();
    m_yearKpis.clear();
    m_yearRows.clear();
    m_yearHasSells = false;
    m_yearWarning.clear();

    // The years of the menu come from every account, so that a filter does not
    // change the chosen year.
    QDate first;
    for (const Account& account : std::as_const(m_accounts)) {
        const QDate date = InvestmentCalc::firstDate(account.assets);
        if (date.isValid() && (!first.isValid() || date < first)) {
            first = date;
        }
    }
    if (!first.isValid() || first > today) {
        return;
    }
    for (int year = today.year(); year >= first.year(); --year) {
        m_years.append(QString::number(year));
    }
    if (!m_years.contains(QString::number(m_year))) {
        m_year = today.year();
    }
    const QDate before = QDate(m_year, 1, 1).addDays(-1);
    const QDate end = std::min(QDate(m_year + 1, 1, 1).addDays(-1), today);

    struct Line {
        const Data::InvestmentAsset* asset = nullptr;
        YearGains::Gains gains;
    };
    QMap<int, QVector<Line>> byCurrency;
    QStringList oldPrices;
    for (const Account& account : std::as_const(m_accounts)) {
        for (const Data::InvestmentAsset& asset : account.assets) {
            if (!isKept(account, asset)) {
                continue;
            }
            const YearGains::Gains gains = YearGains::between({asset}, before, end);
            if (!gains.active) {
                continue;
            }
            byCurrency[static_cast<int>(Fmt::currencyFromCode(account.currency))].append(Line{&asset, gains});
            m_yearHasSells = m_yearHasSells || gains.soldCents() != 0;
            const InvestmentCalc::Position start = InvestmentCalc::positionAt(asset, before);
            if (start.units > 0 && start.priceDate.daysTo(before) > kStaleDays) {
                oldPrices.append(tr("%1 (price of %2)").arg(asset.name, Fmt::dateOrDash(start.priceDate)));
            }
        }
    }
    if (!oldPrices.isEmpty()) {
        m_yearWarning = tr("No recent price at the start of %1 for: %2. A part of their gain can come from the year "
                           "before. Add a price near this date, or link the line to an online price.")
                            .arg(QString::number(m_year), oldPrices.join(QStringLiteral(", ")));
    }

    const QString none = QStringLiteral("—");
    for (auto it = byCurrency.begin(); it != byCurrency.end(); ++it) {
        const Fmt::Currency currency = static_cast<Fmt::Currency>(it.key());
        const auto money = [currency](qint64 cents, bool plus = false) {
            return Fmt::money(Money::fromCents(cents), currency, plus);
        };
        const auto rowOf = [&](int assetId, const QString& name, const YearGains::Gains& gains) {
            const auto partText = [&](const YearGains::Part& part) {
                return part.putInCents == 0 && part.gainCents() == 0
                    ? none : QStringLiteral("%1 · %2").arg(money(part.gainCents(), true), percentText(part.gainPercent()));
            };
            return QVariantMap{
                {"assetId", assetId},
                {"name", name},
                {"startText", gains.held.putInCents != 0 ? money(gains.held.putInCents) : none},
                {"heldText", partText(gains.held)},
                {"heldTone", toneOf(gains.held.gainCents())},
                {"boughtText", gains.bought.putInCents != 0 ? money(gains.bought.putInCents) : none},
                {"boughtGainText", partText(gains.bought)},
                {"boughtTone", toneOf(gains.bought.gainCents())},
                {"soldText", gains.soldCents() != 0 ? money(gains.soldCents()) : none},
                {"gainText", QStringLiteral("%1 · %2").arg(money(gains.gainCents(), true), percentText(gains.gainPercent()))},
                {"tone", toneOf(gains.gainCents())},
                {"valueText", money(gains.valueCents())},
                {"isTotal", assetId < 0},
            };
        };

        QVector<Line>& lines = it.value();
        // By the money of the line: a line sold out has no value at the end.
        std::stable_sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) {
            const auto size = [](const Line& line) {
                return std::max(line.gains.valueCents(), line.gains.held.putInCents + line.gains.bought.putInCents);
            };
            return size(a) > size(b);
        });
        QVector<Data::InvestmentAsset> assets;
        for (const Line& line : std::as_const(lines)) {
            assets.append(*line.asset);
            m_yearRows.append(rowOf(line.asset->id, line.asset->name, line.gains));
        }
        const YearGains::Gains total = YearGains::between(assets, before, end);
        m_yearRows.append(rowOf(-1, tr("Total"), total));

        const QString startDate = Fmt::dateOrDash(before.addDays(1));
        QString boughtSub = total.bought.putInCents != 0
            ? tr("%1 on the %2 of buys").arg(percentText(total.bought.gainPercent()), money(total.bought.putInCents))
            : tr("no buy in %1").arg(m_year);
        if (total.reinvestedCents > 0) {
            boughtSub += QStringLiteral(" · ") + tr("%1 of them come from your sells").arg(money(total.reinvestedCents));
        }
        const QString valueText = end == today ? tr("value today: %1").arg(money(total.valueCents()))
                                               : tr("value on %1: %2").arg(Fmt::dateOrDash(end), money(total.valueCents()));
        m_yearKpis.append(QVariant(QVariantList{
            QVariantMap{{"label", tr("Gain of what you held on %1").arg(startDate)},
                        {"value", money(total.held.gainCents(), true)},
                        {"sub", total.held.putInCents != 0
                             ? tr("%1 on the %2 that you had").arg(percentText(total.held.gainPercent()), money(total.held.putInCents))
                             : tr("nothing held on this date")},
                        {"tone", toneOf(total.held.gainCents())},
                        {"info", tr("What the units that you had at the start of the year gained since then. Their gains of "
                                    "the years before are not counted.")},
                        {"method", tr("their value at the end + what their sells gave − their value at the start. A sell "
                                      "takes the oldest units first. In %: gain ÷ value at the start.")}},
            QVariantMap{{"label", tr("Gain of the buys of %1").arg(m_year)},
                        {"value", money(total.bought.gainCents(), true)},
                        {"sub", boughtSub},
                        {"tone", toneOf(total.bought.gainCents())},
                        {"info", tr("What the units bought during the year gained since you bought them. They had less time "
                                    "to grow than the units that you already had.")},
                        {"method", tr("their value at the end + what their sells gave − the buys with their fees. In %: gain "
                                      "÷ buys.")}},
            QVariantMap{{"label", tr("Total gain of %1").arg(m_year)},
                        {"value", money(total.gainCents(), true)},
                        {"sub", percentText(total.gainPercent()) + QStringLiteral(" · ") + valueText},
                        {"tone", toneOf(total.gainCents())},
                        {"info", tr("The two gains together.")},
                        {"method", tr("In %: gain ÷ (value at the start + buys). A buy paid by the money of a sell of the "
                                      "year does not count twice.")}},
        }));
    }
}

void PositionsController::compute()
{
    const QDate today = QDate::currentDate();

    struct Line {
        const Data::InvestmentAsset* asset = nullptr;
        const Account* account = nullptr;
        InvestmentCalc::Position position;
    };

    // ── The lines held, and the choices of the filters ──────────────────────
    QVector<Line> held;
    QStringList categories;
    bool uncategorized = false;
    // The portfolio of a currency: its value, for the weights.
    QHash<int, qint64> portfolioByCurrency;
    for (const Account& account : std::as_const(m_accounts)) {
        for (const Data::InvestmentAsset& asset : account.assets) {
            const InvestmentCalc::Position position = InvestmentCalc::positionAt(asset, today);
            if (position.units <= 0) {
                continue;
            }
            held.append(Line{&asset, &account, position});
            portfolioByCurrency[static_cast<int>(Fmt::currencyFromCode(account.currency))] += position.valueCents;
            if (asset.category.isEmpty()) {
                uncategorized = true;
            } else if (!categories.contains(asset.category, Qt::CaseInsensitive)) {
                categories.append(asset.category);
            }
        }
    }
    m_hasLines = !held.isEmpty();
    categories.sort(Qt::CaseInsensitive);

    m_accountOptions = {QVariantMap{{"value", -1}, {"label", tr("All")}}};
    bool accountFound = m_accountId < 0;
    for (const Account& account : std::as_const(m_accounts)) {
        m_accountOptions.append(QVariantMap{{"value", account.id}, {"label", account.name}});
        accountFound = accountFound || account.id == m_accountId;
    }
    if (!accountFound) {
        m_accountId = -1;
    }
    m_categoryOptions = {QVariantMap{{"value", QString()}, {"label", tr("All")}}};
    for (const QString& category : std::as_const(categories)) {
        m_categoryOptions.append(QVariantMap{{"value", category}, {"label", category}});
    }
    // "-": the lines with no category.
    if (uncategorized && !categories.isEmpty()) {
        m_categoryOptions.append(QVariantMap{{"value", QStringLiteral("-")}, {"label", tr("No category")}});
    }
    if (!m_category.isEmpty() && m_category != QLatin1String("-")
        && !categories.contains(m_category, Qt::CaseInsensitive)) {
        m_category.clear();
    }

    // ── The filters ──────────────────────────────────────────────────────────
    QVector<Line> lines;
    for (const Line& line : std::as_const(held)) {
        if (isKept(*line.account, *line.asset)) {
            lines.append(line);
        }
    }

    // ── The groups: in the order of the accounts, of the categories, or one ──
    struct Group {
        QString key;
        QString label;
        QVector<Line> lines;
    };
    QVector<Group> groups;
    auto groupOf = [&groups](const QString& key, const QString& label) -> Group& {
        for (Group& group : groups) {
            if (group.key == key) {
                return group;
            }
        }
        groups.append(Group{key, label, {}});
        return groups.last();
    };
    for (const Line& line : std::as_const(lines)) {
        if (m_groupBy == QLatin1String("account")) {
            groupOf(QString::number(line.account->id), line.account->name).lines.append(line);
        } else if (m_groupBy == QLatin1String("category")) {
            const QString label = line.asset->category.isEmpty() ? tr("No category") : line.asset->category;
            groupOf(label.toLower(), label).lines.append(line);
        } else {
            groupOf(QString(), QString()).lines.append(line);
        }
    }
    if (m_groupBy == QLatin1String("category")) {
        std::stable_sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) {
            return a.label.localeAwareCompare(b.label) < 0;
        });
    }

    // The colour of the badge of a line: its category (the same colour in every group).
    QStringList colorKeys;
    auto colorIndexOf = [&colorKeys](const QString& key) {
        const qsizetype found = colorKeys.indexOf(key.toLower());
        if (found >= 0) {
            return static_cast<int>(found);
        }
        colorKeys.append(key.toLower());
        return static_cast<int>(colorKeys.size() - 1);
    };
    for (const QString& category : std::as_const(categories)) {
        colorIndexOf(category);
    }

    // ── The rows ─────────────────────────────────────────────────────────────
    m_rows.clear();
    QMap<int, qint64> totalByCurrency;
    QDate newestPrice;
    // The row of a group (or of a category in an account): its lines, their
    // value, their weight and their gain. Lines in several currencies (a group
    // by category) add what they can: the currency of the first line.
    auto summaryRow = [&portfolioByCurrency](const QString& type, const QString& key, const QString& label,
                                             const QVector<Line>& members) {
        const Fmt::Currency currency = Fmt::currencyFromCode(members.first().account->currency);
        qint64 value = 0;
        qint64 cost = 0;
        for (const Line& line : members) {
            if (Fmt::currencyFromCode(line.account->currency) == currency) {
                value += line.position.valueCents;
                cost += line.position.costCents;
            }
        }
        const qint64 portfolio = portfolioByCurrency.value(static_cast<int>(currency));
        return QVariantMap{
            {"type", type},
            {"key", key},
            {"label", label},
            {"countText", tr("%1 line(s)").arg(members.size())},
            {"valueText", Fmt::money(Money::fromCents(value), currency)},
            {"weightText", portfolio > 0 ? weightText(static_cast<double>(value) / static_cast<double>(portfolio))
                                         : QStringLiteral("—")},
            {"gainText", gainText(value - cost, cost, currency)},
            {"tone", toneOf(value - cost)},
        };
    };

    for (int g = 0; g < groups.size(); ++g) {
        Group& group = groups[g];
        // The biggest lines first.
        std::stable_sort(group.lines.begin(), group.lines.end(), [](const Line& a, const Line& b) {
            return a.position.valueCents > b.position.valueCents;
        });
        if (m_groupBy != QLatin1String("none")) {
            QVariantMap row = summaryRow(QStringLiteral("group"), group.key, group.label, group.lines);
            row.insert(QStringLiteral("colorIndex"), g);
            m_rows.append(row);
        }

        // In an account with lines of several categories: a sub-group for
        // each category, the biggest first, and the lines of each under it.
        QVector<Group> subgroups;
        if (m_groupBy == QLatin1String("account")) {
            for (const Line& line : std::as_const(group.lines)) {
                const QString label = line.asset->category.isEmpty() ? tr("No category") : line.asset->category;
                const QString key = group.key + QLatin1Char('/') + label.toLower();
                auto found = std::find_if(subgroups.begin(), subgroups.end(),
                                          [&key](const Group& sub) { return sub.key == key; });
                if (found == subgroups.end()) {
                    subgroups.append(Group{key, label, {line}});
                } else {
                    found->lines.append(line);
                }
            }
            // The lines are from the biggest: so is the first line of each sub-group.
            auto valueOf = [](const Group& sub) {
                qint64 sum = 0;
                for (const Line& line : sub.lines) {
                    sum += line.position.valueCents;
                }
                return sum;
            };
            std::stable_sort(subgroups.begin(), subgroups.end(),
                             [&valueOf](const Group& a, const Group& b) { return valueOf(a) > valueOf(b); });
        }
        const bool bySubgroup = subgroups.size() > 1;
        if (!bySubgroup) {
            subgroups = {Group{group.key, QString(), group.lines}};
        }

        for (const Group& subgroup : std::as_const(subgroups)) {
            if (bySubgroup) {
                QVariantMap row = summaryRow(QStringLiteral("subgroup"), subgroup.key, subgroup.label, subgroup.lines);
                row.insert(QStringLiteral("groupKey"), group.key);
                m_rows.append(row);
            }
            for (const Line& line : std::as_const(subgroup.lines)) {
                const Data::InvestmentAsset& asset = *line.asset;
                const InvestmentCalc::Position& position = line.position;
                const Fmt::Currency currency = Fmt::currencyFromCode(line.account->currency);
                const qint64 portfolio = portfolioByCurrency.value(static_cast<int>(currency));
                const double weight = portfolio > 0 ? static_cast<double>(position.valueCents) / static_cast<double>(portfolio) : 0.0;
                totalByCurrency[static_cast<int>(currency)] += position.valueCents;
                if (position.priceDate.isValid() && (!newestPrice.isValid() || position.priceDate > newestPrice)) {
                    newestPrice = position.priceDate;
                }

                // Online: the price of today comes from the source.
                const std::optional<Data::DatedPrice> online = InvestmentCalc::priceOn(asset.onlinePrices, today);
                const bool isOnline = online.has_value() && online->date == position.priceDate;
                const bool stale = position.priceDate.isValid() && position.priceDate.daysTo(today) > kStaleDays;

                // The price of each week of the last 12 months.
                QVariantList spark;
                double first = 0;
                double last = 0;
                for (int week = kSparkWeeks; week >= 0; --week) {
                    const InvestmentCalc::Position at = InvestmentCalc::positionAt(asset, today.addDays(-week * kWeekDays));
                    if (!at.priceDate.isValid() || at.units <= 0) {
                        continue;
                    }
                    if (spark.isEmpty()) {
                        first = at.unitPrice;
                    }
                    last = at.unitPrice;
                    spark.append(at.unitPrice);
                }

                QStringList sub;
                // Under a sub-group, the category is in the row above.
                if (!asset.category.isEmpty() && !bySubgroup) {
                    sub.append(asset.category);
                }
                if (asset.market.isSet()) {
                    sub.append(asset.market.symbol);
                }
                if (m_groupBy != QLatin1String("account") && m_accounts.size() > 1) {
                    sub.append(line.account->name);
                }

                m_rows.append(QVariantMap{
                    {"type", QStringLiteral("line")},
                    {"groupKey", group.key},
                    {"subgroupKey", bySubgroup ? subgroup.key : QString()},
                    {"assetId", asset.id},
                    {"accountId", line.account->id},
                    {"name", asset.name},
                    {"initials", initialsOf(asset.name)},
                    {"colorIndex", colorIndexOf(asset.category.isEmpty() ? asset.name : asset.category)},
                    {"subText", sub.join(QStringLiteral(" · "))},
                    {"unitsText", number(InvestmentCalc::fromUnits(position.units), InvestmentCalc::kQuantityDecimals)},
                    {"averageCostText", Fmt::money(position.averageCost(), currency)},
                    {"priceText", position.priceDate.isValid() ? Fmt::money(position.unitPrice, currency) : QStringLiteral("—")},
                    {"priceDateText", position.priceDate.isValid() ? QLocale().toString(position.priceDate, QStringLiteral("dd/MM"))
                                                                   : QString()},
                    {"online", isOnline},
                    {"stale", stale},
                    {"spark", spark},
                    {"sparkTone", spark.size() > 1 ? toneOf(last > first ? 1 : (last < first ? -1 : 0)) : 0},
                    {"valueText", Fmt::money(Money::fromCents(position.valueCents), currency)},
                    {"weight", weight},
                    {"weightText", portfolio > 0 ? weightText(weight) : QStringLiteral("—")},
                    {"gainText", gainText(position.unrealizedCents(), position.costCents, currency)},
                    {"tone", toneOf(position.unrealizedCents())},
                });
            }
        }
    }

    QStringList totals;
    for (auto it = totalByCurrency.cbegin(); it != totalByCurrency.cend(); ++it) {
        totals.append(Fmt::money(Money::fromCents(it.value()), static_cast<Fmt::Currency>(it.key())));
    }
    m_totalText = totals.join(QStringLiteral(" + "));
    m_priceDateText = Fmt::dateOrDash(newestPrice);
    if (!newestPrice.isValid()) {
        m_priceDateText.clear();
    }
    computeYear(today);
    emit changed();
}
