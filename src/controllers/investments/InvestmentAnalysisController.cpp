#include "InvestmentAnalysisController.h"

#include "calc/InvestmentCalc.h"
#include "calc/InvestorProfile.h"
#include "controllers/common/KpiHelp.h"
#include "controllers/common/PeriodText.h"
#include "db/Database.h"
#include "models/Account.h"
#include "utils/Formatter.h"
#include "utils/Money.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QVariantMap>
#include <QtMinMax>

#include <algorithm>
#include <cmath>

using KpiHelp::explained;

namespace {

constexpr double kPercent = 100.0;
constexpr double kValueAxisHeadroom = 1.12; // 12% above the highest value
constexpr double kAxisScale = 1.3;          // the gain axis goes 30% past the min and max
constexpr int kMonthsPerYear = 12;

int toneOf(double value)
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
    return QStringLiteral("%1%2 %").arg(pct > 0 ? QStringLiteral("+") : QString(), QLocale().toString(pct, 'f', 1));
}

QString shareText(double share)
{
    return QStringLiteral("%1 %").arg(QLocale().toString(share, 'f', 1));
}

double ratioPercent(qint64 part, qint64 whole)
{
    return whole != 0 ? static_cast<double>(part) / static_cast<double>(whole) * kPercent : 0.0;
}

QDate monthEnd(const QDate& month, const QDate& today)
{
    const QDate end = month.addMonths(1).addDays(-1);
    return end > today ? today : end;
}

QVariantMap kpi(const QString& label, const QString& value, const QString& sub, int tone)
{
    return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
}

} // namespace

InvestmentAnalysisController::InvestmentAnalysisController(QObject* parent)
    : QObject(parent)
{
    reload();
}

QString InvestmentAnalysisController::money(qint64 cents, bool plus) const
{
    return Fmt::money(Money::fromCents(cents), Fmt::currencyFromCode(m_currency), plus);
}

void InvestmentAnalysisController::setAccountIndex(int index)
{
    if (index == m_accountIndex || index < 0 || index >= m_accountIds.size()) {
        return;
    }
    m_accountIndex = index;
    loadAssets();
    compute();
}

void InvestmentAnalysisController::setCategory(const QString& category)
{
    if (category == m_category) {
        return;
    }
    m_category = category;
    loadAssets();
    compute();
}

void InvestmentAnalysisController::setMonths(int months)
{
    months = std::max(Periods::bounded(months, kAllMonthsCap), Periods::kThisYear); // one point a month: no "this month"
    if (months == m_months) {
        return;
    }
    m_months = months;
    compute();
}

void InvestmentAnalysisController::setCompare(bool compare)
{
    if (compare != m_compare) {
        m_compare = compare;
        compute();
    }
}

void InvestmentAnalysisController::reload()
{
    const int selectedId = m_accountIndex >= 0 && m_accountIndex < m_accountIds.size()
        ? m_accountIds.at(m_accountIndex) : -2;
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
    // At the first load: the first account that has assets.
    for (int i = 0; m_accountIndex < 0 && i < m_accountIds.size(); ++i) {
        if (m_accountIds.at(i) >= 0 && !Database::instance().loadInvestmentAssets(m_accountIds.at(i)).isEmpty()) {
            m_accountIndex = i;
        }
    }
    if (m_accountIndex < 0 && !m_accountIds.isEmpty()) {
        m_accountIndex = 0;
    }
    loadAssets();
    compute();
}

void InvestmentAnalysisController::loadAssets()
{
    m_assets.clear();
    if (m_accountIndex >= 0 && m_accountIndex < m_accountIds.size()) {
        const int id = m_accountIds.at(m_accountIndex);
        m_currency = m_accountCurrencies.at(m_accountIndex);
        if (id >= 0) {
            m_assets = Database::instance().loadInvestmentAssets(id);
        } else {
            for (const int accountId : std::as_const(m_accountIds)) {
                if (accountId >= 0) {
                    m_assets += Database::instance().loadInvestmentAssets(accountId);
                }
            }
        }
    } else {
        m_currency.clear();
    }
    m_currencySymbol = Fmt::currencySymbol(Fmt::currencyFromCode(m_currency));

    // The categories of these assets, in the order of the names.
    QStringList names;
    bool noCategory = false;
    for (const Data::InvestmentAsset& asset : std::as_const(m_assets)) {
        if (asset.category.isEmpty()) {
            noCategory = true;
        } else if (!names.contains(asset.category, Qt::CaseInsensitive)) {
            names.append(asset.category);
        }
    }
    names.sort(Qt::CaseInsensitive);
    m_categoryOptions = {QVariantMap{{"value", QString()}, {"label", tr("All categories")}}};
    for (const QString& name : std::as_const(names)) {
        m_categoryOptions.append(QVariantMap{{"value", name}, {"label", name}});
    }
    if (noCategory) {
        m_categoryOptions.append(QVariantMap{{"value", QString::fromLatin1(kNoCategory)}, {"label", tr("No category")}});
    }
    const bool known = std::any_of(m_categoryOptions.cbegin(), m_categoryOptions.cend(),
        [this](const QVariant& option) { return option.toMap().value("value").toString() == m_category; });
    if (!known) {
        m_category.clear();
    }

    m_filtered.clear();
    for (const Data::InvestmentAsset& asset : std::as_const(m_assets)) {
        if (m_category.isEmpty()
            || (m_category == QLatin1String(kNoCategory) && asset.category.isEmpty())
            || asset.category.compare(m_category, Qt::CaseInsensitive) == 0) {
            m_filtered.append(asset);
        }
    }
}

void InvestmentAnalysisController::compute()
{
    const QDate today = QDate::currentDate();
    const QDate thisMonth(today.year(), today.month(), 1);
    QDate firstMonth = m_months == Periods::kThisYear ? Periods::firstDay(m_months, today)
                                                      : thisMonth.addMonths(-(m_months - 1));
    if (m_months == 0) {
        const QDate first = InvestmentCalc::firstDate(m_filtered);
        firstMonth = first.isValid() ? QDate(first.year(), first.month(), 1) : thisMonth.addMonths(-(kDefaultMonths - 1));
        firstMonth = std::max(firstMonth, thisMonth.addMonths(-(kAllMonthsCap - 1)));
    }
    if (m_months != Periods::kThisYear) {
        firstMonth = std::min(firstMonth, thisMonth.addMonths(-1)); // two points at least
    }
    const QDate firstData = InvestmentCalc::firstDate(m_filtered);
    m_comparedToday = Periods::before(m_months, today);
    if (!m_comparedToday.isValid() || !firstData.isValid() || firstData >= m_comparedToday) {
        m_comparedToday = QDate();
    }
    m_comparedText = m_comparedToday.isValid() ? PeriodText::before(m_months, today) : QString();

    computePerformance(firstMonth, today);
    computeFlows(firstMonth, today);
    computeMonthly(firstMonth, today);
    emit changed();
}

void InvestmentAnalysisController::computePerformance(const QDate& firstMonth, const QDate& today)
{
    m_timestamps.clear();
    m_portfolioValues.clear();
    m_investedValues.clear();
    m_gainValues.clear();
    m_monthlyGains.clear();
    m_performanceRows.clear();
    m_comparedPoints.clear();
    m_comparedMonthlyGains.clear();
    m_valueMax = 0;
    double gainMin = 0;
    double gainMax = 0;
    const QDate thisMonth(today.year(), today.month(), 1);
    const QLocale locale;
    const QDate firstData = InvestmentCalc::firstDate(m_filtered);
    const auto addPoint = [&](const QDate& end, const InvestmentCalc::Totals& at) {
        m_timestamps.append(static_cast<double>(end.startOfDay().toMSecsSinceEpoch()));
        const double value = Money::fromCents(at.valueCents);
        const double invested = Money::fromCents(at.investedCents);
        const double gain = Money::fromCents(at.gainCents());
        m_portfolioValues.append(value);
        m_investedValues.append(invested);
        m_gainValues.append(gain);
        m_valueMax = qMax(m_valueMax, qMax(value, invested));
        gainMin = qMin(gainMin, gain);
        gainMax = qMax(gainMax, gain);
        // The end of a month of the period before is the end of its own month.
        const QDate day = Periods::before(m_months, end);
        const QDate earlier = !m_comparedToday.isValid() || !m_compare ? QDate()
            : end == today ? m_comparedToday : QDate(day.year(), day.month(), day.daysInMonth());
        if (earlier.isValid() && earlier >= firstData) {
            const InvestmentCalc::Totals then = InvestmentCalc::totalsAt(m_filtered, earlier);
            const double thenValue = Money::fromCents(then.valueCents);
            const double thenGain = Money::fromCents(then.gainCents());
            m_comparedPoints.append(QVariantMap{{"t", m_timestamps.last()},
                                                {"realT", static_cast<double>(earlier.startOfDay().toMSecsSinceEpoch())},
                                                {"value", thenValue}, {"gain", thenGain}});
            m_valueMax = qMax(m_valueMax, thenValue);
            gainMin = qMin(gainMin, thenGain);
            gainMax = qMax(gainMax, thenGain);
        }
    };
    if (m_months == Periods::kThisYear) {
        // The year starts from the evening of 31 December.
        addPoint(firstMonth.addDays(-1), InvestmentCalc::totalsAt(m_filtered, firstMonth.addDays(-1)));
    }
    qint64 previousValue = InvestmentCalc::totalsAt(m_filtered, firstMonth.addDays(-1)).valueCents;
    for (QDate month = firstMonth; month <= thisMonth; month = month.addMonths(1)) {
        const QDate end = monthEnd(month, today);
        const InvestmentCalc::Totals at = InvestmentCalc::totalsAt(m_filtered, end);
        addPoint(end, at);
        m_performanceRows.prepend(QVariantMap{
            {"monthText", locale.toString(month, QStringLiteral("MMMM yyyy"))},
            {"valueText", money(at.valueCents)},
            {"investedText", money(at.investedCents)},
            {"gainText", money(at.gainCents(), true)},
            {"gainPctText", percentText(InvestmentCalc::gainPercent(at.gainCents(), at.investedCents))},
            {"changeText", money(at.valueCents - previousValue, true)},
            {"tone", toneOf(static_cast<double>(at.gainCents()))},
        });
        previousValue = at.valueCents;
    }
    for (const qint64 cents : InvestmentCalc::monthlyGainCents(m_filtered, firstMonth, today)) {
        m_monthlyGains.append(Money::fromCents(cents));
    }
    if (m_comparedToday.isValid() && m_compare) {
        for (const qint64 cents : InvestmentCalc::monthlyGainCents(m_filtered, Periods::before(m_months, firstMonth), m_comparedToday)) {
            m_comparedMonthlyGains.append(Money::fromCents(cents));
        }
    }
    m_valueMax = m_valueMax > 0 ? m_valueMax * kValueAxisHeadroom : 1.0;
    const double gainSpan = qMax(1.0, gainMax - gainMin);
    m_gainMax = gainMax + (gainSpan * (kAxisScale - 1.0));
    m_gainMin = gainMin - (gainSpan * (kAxisScale - 1.0));
    m_minTimeMs = m_timestamps.first().toDouble();
    m_maxTimeMs = m_timestamps.last().toDouble();

    const InvestmentCalc::Totals now = InvestmentCalc::totalsAt(m_filtered, today);
    const InvestmentCalc::Totals before = InvestmentCalc::totalsAt(m_filtered, firstMonth.addDays(-1));
    const qint64 periodGain = now.gainCents() - before.gainCents();
    const qint64 periodDeposits = now.investedCents - before.investedCents;
    const bool whole = m_months == Periods::kAll || (firstData.isValid() && firstMonth <= firstData);
    const auto sub = [&](const QString& total) {
        return whole ? PeriodText::since(firstData) : PeriodText::withTotal(PeriodText::during(m_months), total);
    };
    QString comparedGain;
    QString comparedDeposits;
    if (m_comparedToday.isValid()) {
        const InvestmentCalc::Totals end = InvestmentCalc::totalsAt(m_filtered, m_comparedToday);
        const InvestmentCalc::Totals start = InvestmentCalc::totalsAt(m_filtered, Periods::before(m_months, firstMonth).addDays(-1));
        comparedGain = money(end.gainCents() - start.gainCents(), true);
        comparedDeposits = money(end.investedCents - start.investedCents, true);
    }
    m_performanceKpis = {
        explained(kpi(tr("Current Value"), money(now.valueCents), tr("%1 asset(s)").arg(m_filtered.size()), 0),
                  tr("What the assets of these filters are worth today."),
                  tr("units held × last known price, for each asset.")),
        explained(kpi(tr("Invested"), money(periodDeposits, !whole),
            PeriodText::withFigure(sub(money(now.investedCents)), m_comparedText, comparedDeposits), 0),
                  tr("The money that you put in during the period chosen above, less the money that you took back. Below it, the same since the first buy."),
                  tr("buys with their fees − what the sells gave after their fees.")),
        explained(kpi(tr("Gain / Loss"), money(periodGain, true),
            PeriodText::withFigure(sub(money(now.gainCents(), true)), m_comparedText, comparedGain),
            toneOf(static_cast<double>(periodGain))),
                  tr("What the assets gained or lost during the period, without the money that you added. Below it, the same since the first buy, with the units already sold."),
                  tr("change of the value over the period − money invested during the period.")),
    };
}

void InvestmentAnalysisController::computeFlows(const QDate& firstMonth, const QDate& today)
{
    m_flowMonths.clear();
    m_monthlyBuys.clear();
    m_monthlySells.clear();
    m_flowMax = 0;
    m_hasSells = false;
    for (const InvestorProfile::Month& month : InvestorProfile::monthlyAmounts(m_filtered, firstMonth, today)) {
        m_flowMonths.append(month.month.toString(Qt::ISODate));
        m_monthlyBuys.append(Money::fromCents(month.boughtCents));
        m_monthlySells.append(Money::fromCents(month.soldCents));
        m_hasSells = m_hasSells || month.soldCents > 0;
        m_flowMax = qMax(m_flowMax, Money::fromCents(qMax(month.boughtCents, month.soldCents)));
    }
    m_flowMax = m_flowMax > 0 ? m_flowMax * kValueAxisHeadroom : 1.0;

    using namespace InvestorProfile;
    const Profile habits = profile(m_filtered, m_assets, firstMonth, today);
    const QString none = QStringLiteral("—");
    const bool bought = habits.buys > 0;
    m_flowKpis = {
        explained(kpi(tr("Average a month"), bought ? money(habits.newMoneyCents() / habits.months) : none,
            bought ? tr("%1 over %n month(s) since the first buy", nullptr, habits.months).arg(money(habits.newMoneyCents())) : QString(), 0),
                  tr("The new money that you put in in an average month, months with no buy included. Money of a sell that you invest again is not new money."),
                  tr("(buys with their fees − sells after their fees) ÷ months since the first buy of the period.")),
        explained(kpi(tr("Buys"), QLocale().toString(habits.buys),
            tr("%1 in all, with the fees").arg(money(habits.boughtCents)), 0),
                  tr("How many times you bought during the period."),
                  tr("each buy of the History tab counts for one, also on the same day.")),
        explained(kpi(tr("Typical buy"), bought ? money(habits.medianBuyCents) : none,
            bought ? tr("half of the buys are below") : QString(), 0),
                  tr("The size of your usual buy. One very large buy does not change it, unlike an average."),
                  tr("the buys are put in order of size, and the one in the middle is taken (median).")),
        explained(kpi(tr("Largest buy"), bought ? money(habits.largestBuyCents) : none,
            bought ? QLocale().toString(habits.largestBuyDate, QLocale::ShortFormat) : QString(), 0),
                  tr("The most money that you put in one buy during the period, and its date."),
                  tr("units × unit price + fees.")),
    };

    // The weight of the largest line, at the value of today.
    qint64 total = 0;
    qint64 largest = 0;
    QString largestName;
    for (const Data::InvestmentAsset& asset : std::as_const(m_filtered)) {
        const qint64 value = InvestmentCalc::positionAt(asset, today).valueCents;
        total += value;
        if (value > largest) {
            largest = value;
            largestName = asset.name;
        }
    }
    const double largestShare = ratioPercent(largest, total);

    QString size = tr("Too early to say");
    switch (habits.size) {
    case Size::FewLarge: size = tr("A few large buys"); break;
    case Size::Mixed: size = tr("Mixed sizes"); break;
    case Size::ManySmall: size = tr("Many small buys"); break;
    case Size::Unknown: break;
    }
    QString rhythm = tr("Too early to say");
    switch (habits.rhythm) {
    case Rhythm::Steady: rhythm = tr("Steady"); break;
    case Rhythm::Irregular: rhythm = tr("Irregular"); break;
    case Rhythm::Occasional: rhythm = tr("Occasional"); break;
    case Rhythm::Unknown: break;
    }
    QString holding = none;
    switch (habits.holding) {
    case Holding::Keeps: holding = tr("You keep"); break;
    case Holding::MovesMoney: holding = tr("You move your money"); break;
    case Holding::TakesOutLittle: holding = tr("You take out a small part"); break;
    case Holding::TakesOutMuch: holding = tr("You take out a large part"); break;
    case Holding::Unknown: break;
    }
    QString spread = none;
    switch (spreadOf(largestShare)) {
    case Spread::Concentrated: spread = tr("Concentrated"); break;
    case Spread::Balanced: spread = tr("Balanced"); break;
    case Spread::Spread: spread = tr("Spread out"); break;
    case Spread::Unknown: break;
    }
    const QString sizeSub = habits.buys >= kMinBuys
        ? tr("your %1 largest buys are %2 of the money").arg(kTopBuys).arg(shareText(habits.topBuysPercent))
        : tr("from %1 buys in the period").arg(kMinBuys);
    const QString rhythmSub = habits.months >= kMinMonths
        ? tr("a buy in %1 of %2 months, longest pause: %3 month(s)").arg(habits.monthsWithBuy).arg(habits.months).arg(habits.longestPause)
        : tr("from %1 months after the first buy").arg(kMinMonths);
    QString holdingSub = tr("no sell in the period");
    if (habits.sells > 0 && habits.movedCents > 0) {
        holdingSub = tr("%n sell(s): %1 invested again out of %2", nullptr, habits.sells)
                         .arg(money(habits.movedCents), money(habits.soldCents));
    } else if (habits.sells > 0) {
        holdingSub = tr("%n sell(s): %1 taken out, %2 of the money of the buys", nullptr, habits.sells)
                         .arg(money(habits.soldCents), shareText(ratioPercent(habits.soldCents, habits.boughtCents)));
    }
    m_profileKpis = {
        explained(kpi(tr("Size of the buys"), size, sizeSub, 0),
                  tr("Whether your money went in with a few large buys or many small ones."),
                  tr("3 largest buys ÷ all the buys. From 50 %: a few large buys. Up to 25 %: many small buys.")),
        explained(kpi(tr("Rhythm"), rhythm, rhythmSub, 0),
                  tr("Whether you buy nearly every month or from time to time."),
                  tr("months with a buy ÷ months since the first buy of the period. From 75 %: steady. "
                     "Below 40 %: occasional.")),
        explained(kpi(tr("Sells"), holding, holdingSub, 0),
                  tr("What becomes of the money of your sells: invested again in another line, for example to secure "
                     "a gain, or taken out."),
                  tr("a buy in the %1 days after a sell uses its money. From 50 % of the sells invested again: you move "
                     "your money. Else, the money taken out ÷ the money of the buys: a large part from 25 %.").arg(kMoveDays)),
        explained(kpi(tr("Spread of the lines"), spread,
            largest > 0 ? tr("%1 is %2 of the value today").arg(largestName, shareText(largestShare)) : QString(), 0),
                  tr("How much you depend on one line. An ETF counts as one line, even when it holds many companies."),
                  tr("value of the largest line ÷ value of all the lines. From 40 %: concentrated. "
                     "Up to 20 %: spread out.")),
    };
}

void InvestmentAnalysisController::computeMonthly(const QDate& firstMonth, const QDate& today)
{
    m_monthLabels.clear();
    m_monthlyPerformance.clear();
    m_monthlyRows.clear();
    m_comparedPerformance.clear();
    const QDate thisMonth(today.year(), today.month(), 1);
    double comparedChained = 1.0;
    int comparedActive = 0;
    const bool longPeriod = firstMonth.addMonths(kMonthsPerYear) <= thisMonth;
    const QLocale locale;
    double chained = 1.0;
    double sum = 0;
    int active = 0;
    int positive = 0;
    double best = -1e300;
    double worst = 1e300;
    QString bestMonth;
    QString worstMonth;
    qint64 periodGain = 0;
    for (QDate month = firstMonth; month <= thisMonth; month = month.addMonths(1)) {
        const QDate end = monthEnd(month, today);
        const InvestmentCalc::Totals start = InvestmentCalc::totalsAt(m_filtered, month.addDays(-1));
        const InvestmentCalc::Totals stop = InvestmentCalc::totalsAt(m_filtered, end);
        const qint64 flow = stop.investedCents - start.investedCents;
        const qint64 gain = stop.valueCents - start.valueCents - flow;
        const double pct = InvestmentCalc::performancePercent(start.valueCents, stop.valueCents, flow);
        const QString longLabel = locale.toString(month, QStringLiteral("MMMM yyyy"));
        m_monthLabels.append(locale.toString(month, longPeriod ? QStringLiteral("MMM yy") : QStringLiteral("MMM")));
        m_monthlyPerformance.append(pct);
        periodGain += gain;
        // A month with no money at work has no performance: left out of the
        // figures of the period.
        const bool atWork = start.valueCents > 0 || flow != 0;
        if (atWork) {
            ++active;
            sum += pct;
            chained *= 1.0 + (pct / kPercent);
            if (pct > 0) {
                ++positive;
            }
            if (pct > best) {
                best = pct;
                bestMonth = longLabel;
            }
            if (pct < worst) {
                worst = pct;
                worstMonth = longLabel;
            }
        }
        // The same month of the period before, up to the same day for the current month.
        double comparedPct = 0;
        bool comparedAtWork = false;
        if (m_comparedToday.isValid()) {
            const QDate then = Periods::before(m_months, month);
            const InvestmentCalc::Totals from = InvestmentCalc::totalsAt(m_filtered, then.addDays(-1));
            const InvestmentCalc::Totals to = InvestmentCalc::totalsAt(m_filtered, monthEnd(then, m_comparedToday));
            const qint64 thenFlow = to.investedCents - from.investedCents;
            comparedPct = InvestmentCalc::performancePercent(from.valueCents, to.valueCents, thenFlow);
            comparedAtWork = from.valueCents > 0 || thenFlow != 0;
            if (comparedAtWork) {
                ++comparedActive;
                comparedChained *= 1.0 + (comparedPct / kPercent);
            }
            if (m_compare) {
                m_comparedPerformance.append(comparedPct);
            }
        }
        m_monthlyRows.prepend(QVariantMap{
            {"comparedText", comparedAtWork ? percentText(comparedPct) : QStringLiteral("—")},
            {"comparedTone", comparedAtWork ? toneOf(comparedPct) : 0},
            {"monthText", longLabel},
            {"startText", money(start.valueCents)},
            {"flowText", money(flow, true)},
            {"endText", money(stop.valueCents)},
            {"gainText", money(gain, true)},
            {"perfText", atWork ? percentText(pct) : QStringLiteral("—")},
            {"tone", atWork ? toneOf(pct) : 0},
        });
    }

    const double cumulative = (chained - 1.0) * kPercent;
    m_monthlyKpis = {
        explained(kpi(tr("Period performance"), active > 0 ? percentText(cumulative) : QStringLiteral("—"),
            PeriodText::withFigure(tr("%1 gained, without the new money").arg(money(periodGain, true)), m_comparedText,
                                   comparedActive > 0 ? percentText((comparedChained - 1.0) * kPercent) : QString()),
            active > 0 ? toneOf(cumulative) : 0),
                  tr("How your investments did over the period, whatever the money that you added or took out."),
                  tr("the performances of the months, chained one after the other.")),
        explained(kpi(tr("Average month"), active > 0 ? percentText(sum / active) : QStringLiteral("—"),
            tr("%1 of %2 month(s) in gain").arg(positive).arg(active), active > 0 ? toneOf(sum) : 0),
                  tr("The performance of a usual month of the period."),
                  tr("sum of the performances of the months ÷ number of months with money invested.")),
        explained(kpi(tr("Best month"), active > 0 ? percentText(best) : QStringLiteral("—"), bestMonth,
            active > 0 ? toneOf(best) : 0),
                  tr("The month of the period with the best performance."),
                  tr("gain of the month ÷ (value at its start + new money of the month, when it is above 0).")),
        explained(kpi(tr("Worst month"), active > 0 ? percentText(worst) : QStringLiteral("—"), worstMonth,
            active > 0 ? toneOf(worst) : 0),
                  tr("The month of the period with the lowest performance."),
                  tr("gain of the month ÷ (value at its start + new money of the month, when it is above 0).")),
    };
}
