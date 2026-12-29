#include "ProjectController.h"

#include "ProjectResources.h"
#include "ProjectText.h"
#include "calc/LoanCalc.h"
#include "calc/ProjectScript.h"
#include "db/Database.h"
#include "utils/Money.h"

#include <QDebug>
#include <QDesktopServices>
#include <QHash>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

using Data::LoanUnknown;
using Data::ProjectEvent;
using Data::ProjectLine;
using Data::ProjectLoan;
using Data::ProjectSection;
using Data::ProjectUnit;
using ProjectScript::LoanKey;
using ProjectText::duration;
using ProjectText::money;
using ProjectText::percent;

namespace {

constexpr int kMaxUndo = 40;
constexpr int kSliderMs = 400;
constexpr double kPercent = 100.0;
constexpr double kHalfCent = 0.005;
constexpr double kHalfUnit = 0.5;
constexpr int kBankMaxMonths = 300;   // the banks lend for 25 years at most
constexpr int kBreakEvenMonths = 180; // how far the comparison looks
constexpr int kMonthsPerYear = LoanCalc::kMonthsPerYear;
constexpr int kDefaultLoanMonths = 240; // when the app found none
constexpr double kHeadroom = 1.05;

QVariantMap pair(const QString& label, const QString& value)
{
    return {{"label", label}, {"value", value}};
}

QVariantMap note(int tone, const QString& text)
{
    return {{"tone", tone}, {"text", text}};
}

double msOf(const QDate& date)
{
    return static_cast<double>(date.startOfDay().toMSecsSinceEpoch());
}

QString key(int id)
{
    return QString::number(id);
}

QString valueText(double value, ProjectUnit unit)
{
    constexpr double kSmall = 1000.0; // under it, the cents count
    const QLocale french(QLocale::French);
    switch (unit) {
    case ProjectUnit::Money:
        return std::abs(value) < kSmall && std::abs(value - std::round(value)) > kHalfCent ? Fmt::money(value) : money(value);
    case ProjectUnit::Percent: return percent(value);
    case ProjectUnit::Months: return ProjectController::tr("%1 months").arg(french.toString(value, 'g', 4));
    case ProjectUnit::Number: break;
    }
    return french.toString(std::round(value * kPercent) / kPercent, 'g', QLocale::FloatingPointShortest);
}

// A number typed by the user, with its unit or not. Nothing for another text.
std::optional<double> typedNumber(const QString& text)
{
    static const QRegularExpression ignored(QStringLiteral("[\\s\\x{00a0}\\x{202f}%\\x{20ac}$]"));
    QString number = text;
    number.remove(ignored).replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    const double value = number.toDouble(&ok);
    return ok && std::isfinite(value) ? std::optional(value) : std::nullopt;
}

// "3,9" in a field of a rate is 3.9 %, not 390 %.
QString withPercent(const QString& formula)
{
    return ProjectSheet::isPlainNumber(formula) && !formula.contains(QLatin1Char('%')) ? formula + QStringLiteral(" %") : formula;
}

struct LoanFieldEntry {
    const char* key;
    LoanKey script;
    QString ProjectLoan::* text;
    ProjectUnit unit;
    std::optional<LoanUnknown> unknown;
};
const std::array<LoanFieldEntry, 8>& loanFields()
{
    static const std::array<LoanFieldEntry, 8> fields = {{
        {"amount", LoanKey::Amount, &ProjectLoan::amount, ProjectUnit::Money, LoanUnknown::Amount},
        {"own", LoanKey::Own, &ProjectLoan::own, ProjectUnit::Money, std::nullopt},
        {"rate", LoanKey::Rate, &ProjectLoan::rate, ProjectUnit::Percent, LoanUnknown::Rate},
        {"insurance", LoanKey::Insurance, &ProjectLoan::insurance, ProjectUnit::Percent, std::nullopt},
        {"months", LoanKey::Months, &ProjectLoan::months, ProjectUnit::Months, LoanUnknown::Duration},
        {"payment", LoanKey::Payment, &ProjectLoan::payment, ProjectUnit::Money, LoanUnknown::Payment},
        {"fees", LoanKey::Fees, &ProjectLoan::fees, ProjectUnit::Money, std::nullopt},
        {"maxPayment", LoanKey::MaxPayment, &ProjectLoan::maxPayment, ProjectUnit::Money, std::nullopt},
    }};
    return fields;
}

double solvedField(const LoanCalc::Loan& loan, LoanUnknown unknown)
{
    switch (unknown) {
    case LoanUnknown::Payment: return loan.payment;
    case LoanUnknown::Duration: return loan.months;
    case LoanUnknown::Rate: return loan.rate;
    case LoanUnknown::Amount: return loan.amount;
    }
    return 0;
}

QString capitalized(QString text)
{
    if (!text.isEmpty()) {
        text[0] = text.at(0).toUpper();
    }
    return text;
}

QString shortMonth(const QDate& date)
{
    return QLocale().toString(date, QStringLiteral("MMM yy"));
}

// Parts of a bar, the largest first. The small ones make one part.
QVariantList partsOf(QVector<std::pair<QString, double>> parts, bool sorted)
{
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const auto& part) { return part.second < kHalfCent; }), parts.end());
    if (sorted) {
        std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    }
    if (parts.size() > ProjectController::kColors) {
        double rest = 0;
        for (qsizetype i = ProjectController::kColors - 1; i < parts.size(); ++i) {
            rest += parts.at(i).second;
        }
        parts.resize(ProjectController::kColors - 1);
        parts.append({ProjectController::tr("Others"), rest});
    }
    QVariantList result;
    for (const auto& [label, value] : std::as_const(parts)) {
        result.append(QVariantMap{{"label", label}, {"value", value}, {"text", money(value)}, {"color", result.size()}});
    }
    return result;
}

} // namespace

ProjectController::ProjectController(QObject* parent)
    : QObject(parent)
{
    m_sliderTimer.setSingleShot(true);
    m_sliderTimer.setInterval(kSliderMs);
    connect(&m_sliderTimer, &QTimer::timeout, this, [this]() {
        store();
        emit changed();
    });
    refresh(true);
}

ProjectController::~ProjectController()
{
    if (m_sliderTimer.isActive()) {
        store();
    }
}

// ── The project ──────────────────────────────────────────────────────────────

void ProjectController::setProjectId(int id)
{
    if (m_sliderTimer.isActive()) {
        m_sliderTimer.stop();
        store();
    }
    m_undo.clear();
    m_error.clear();
    m_writing = false;
    m_project = {};
    m_project.id = id;
    m_situation = 0;
    reload();
}

void ProjectController::reload()
{
    if (m_sliderTimer.isActive()) {
        m_sliderTimer.stop();
        store();
    }
    m_context = ProjectContext::load();
    m_others = Database::instance().loadProjects();
    const int id = m_project.id;
    const auto found = std::find_if(m_others.begin(), m_others.end(), [id](const Data::Project& project) { return project.id == id; });
    if (found == m_others.end()) {
        m_project = {};
    } else {
        m_project = *found;
        m_others.erase(found);
    }
    refresh(true);
}

void ProjectController::refresh(bool reset)
{
    if (!m_context.today.isValid()) {
        m_context.today = QDate::currentDate();
    }
    m_situation = std::clamp<int>(m_situation, 0, std::max<int>(0, static_cast<int>(m_project.situations.size()) - 1));
    m_case.emplace(ProjectCase::inSituation(m_project, m_situation), m_context);
    const QVariantList layout{eventGroups(), otherGroups(), loanIds(), usedAccounts()};
    if (std::exchange(m_layout, layout) != layout || reset) {
        emit layoutChanged();
    }
    emit changed();
}

void ProjectController::store()
{
    Database& db = Database::instance();
    m_error = db.saveProject(m_project) < 0 ? db.lastError() : QString();
}

void ProjectController::keepForUndo(const Data::Project& before)
{
    m_undo.append(before);
    if (m_undo.size() > kMaxUndo) {
        m_undo.removeFirst();
    }
}

bool ProjectController::apply(const std::function<bool(Data::Project&)>& change)
{
    if (m_project.id < 0) {
        return false;
    }
    Data::Project next = m_project;
    if (!change(next)) {
        return false;
    }
    m_writing = false;
    if (next == m_project) {
        return true;
    }
    m_sliderTimer.stop();
    keepForUndo(std::exchange(m_project, next));
    store();
    refresh(false);
    return true;
}

void ProjectController::undo()
{
    if (m_undo.isEmpty()) {
        return;
    }
    m_sliderTimer.stop();
    m_writing = false;
    m_project = m_undo.takeLast();
    store();
    refresh(true);
}

QString ProjectController::summary() const { return ProjectText::summary(m_project); }

QVariantList ProjectController::resources() const { return ProjectResources::subjects(); }

QString ProjectController::resourceSubject() const { return ProjectResources::subjectOf(m_project); }

QString ProjectController::resourcesCheckedOn() const { return ProjectResources::checkedOn(); }

void ProjectController::openResource(const QString& url) const
{
    const QUrl page(url);
    if (!ProjectResources::contains(page)) {
        qWarning().noquote() << "[ProjectController] not a page of the resources, not opened:" << url;
        return;
    }
    QDesktopServices::openUrl(page);
}

QString ProjectController::dateText() const { return ProjectText::month(dateOf(m_case->months())); }

QDate ProjectController::dateOf(int monthsFromToday) const
{
    return QDate(m_context.today.year(), m_context.today.month(), 1).addMonths(monthsFromToday);
}

QDate ProjectController::dateOfStep(int step) const { return dateOf(static_cast<int>(sheet().month(step).number)); }

bool ProjectController::setName(const QString& name)
{
    return apply([&name](Data::Project& project) { return ProjectScript::setProjectName(project, name); });
}

bool ProjectController::setScript(const QString& script, bool writing)
{
    if (m_project.id < 0 || script.size() > Data::kMaxProjectScript || script.trimmed().isEmpty()) {
        return false;
    }
    Data::Project next = ProjectScript::make(script);
    if (!writing) {
        ProjectScript::fixDates(next, m_context.today);
    }
    next.id = m_project.id;
    next.incomeCents = m_project.incomeCents;
    next.accounts = m_project.accounts;
    if (next == m_project) {
        m_writing = writing && m_writing;
        return true;
    }
    m_sliderTimer.stop();
    // One step of undo for all of the text typed.
    if (!m_writing) {
        keepForUndo(m_project);
    }
    m_writing = writing;
    m_project = next;
    store();
    refresh(false);
    return true;
}

QVariantMap ProjectController::income() const
{
    const QString computed = money(m_context.monthlyIncome);
    const bool custom = m_project.incomeCents.has_value();
    return {{"text", money(m_case->monthlyIncome())},
            {"custom", custom},
            {"note", custom ? tr("Your amount for this project. Your average today: %1.").arg(computed)
                            : tr("The average of your last months. Write another amount if it will change before the project.")}};
}

bool ProjectController::setIncome(const QString& text)
{
    std::optional<qint64> cents;
    if (!text.trimmed().isEmpty()) {
        const std::optional<double> value = typedNumber(text);
        if (!value || *value < 0 || !Money::isValid(*value)) {
            return false;
        }
        cents = Money::toCents(*value);
    }
    return apply([&cents](Data::Project& project) {
        project.incomeCents = cents;
        return true;
    });
}

// ── Purchases, lines and loans ──────────────────────────────────────────────────────────

const ProjectLine* ProjectController::line(int id) const
{
    const auto found = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(), [id](const ProjectLine& entry) { return entry.id == id; });
    return found == m_project.lines.cend() ? nullptr : &*found;
}

const ProjectLoan* ProjectController::loan(int id) const
{
    const auto found = std::find_if(m_project.loans.cbegin(), m_project.loans.cend(), [id](const ProjectLoan& entry) { return entry.id == id; });
    return found == m_project.loans.cend() ? nullptr : &*found;
}

const ProjectEvent* ProjectController::event(int step) const
{
    return step < 1 || step > m_project.events.size() ? nullptr : &m_project.events.at(step - 1);
}

void ProjectController::setShownSituation(int index)
{
    if (index != m_situation && index >= 0 && index < m_project.situations.size()) {
        m_situation = index;
        refresh(false);
    }
}

QStringList ProjectController::situationNames() const
{
    QStringList names;
    for (const Data::ProjectSituation& entry : m_project.situations) {
        names.append(entry.name);
    }
    return names;
}

QVector<ProjectLoan> ProjectController::shownLoans() const
{
    QVector<ProjectLoan> loans;
    std::copy_if(m_project.loans.cbegin(), m_project.loans.cend(), std::back_inserter(loans), [this](const ProjectLoan& entry) { return !sheet().isSkipped(entry.step); });
    return loans;
}

QVector<int> ProjectController::purchases() const
{
    QVector<int> steps;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        if (!event(step)->sale && !sheet().isSkipped(step)) {
            steps.append(step);
        }
    }
    return steps;
}

double ProjectController::sumOf(ProjectSection section) const
{
    double sum = 0;
    for (const int step : purchases()) {
        sum += sheet().total(section, step).number;
    }
    return sum;
}

QString ProjectController::freeName(const QString& base) const
{
    const auto taken = [this](const QString& name) {
        const QString wanted = ProjectSheet::normalized(name);
        const auto same = [&wanted](const auto& entry) { return ProjectSheet::normalized(entry.name) == wanted; };
        return std::any_of(m_project.lines.cbegin(), m_project.lines.cend(), same)
            || std::any_of(m_project.loans.cbegin(), m_project.loans.cend(), same)
            || std::any_of(m_project.events.cbegin(), m_project.events.cend(), same);
    };
    QString name = base;
    for (int number = 2; taken(name); ++number) {
        name = QStringLiteral("%1 %2").arg(base).arg(number);
    }
    return name;
}

int ProjectController::addPurchase()
{
    // A year after what is already there.
    int months = 0;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        months = std::max(months, static_cast<int>(sheet().month(step).number));
    }
    const QDate month = dateOf(std::min(months + kMonthsPerYear, ProjectCase::kMaxMonths));
    const QString name = freeName(tr("New purchase"));
    const bool ok = apply([&](Data::Project& project) { return ProjectScript::addPurchase(project, name, month) > 0; });
    return ok ? static_cast<int>(m_project.events.size()) : -1;
}

int ProjectController::addSale(int step)
{
    const bool ok = apply([step](Data::Project& project) { return ProjectScript::addSale(project, step) > 0; });
    return ok ? static_cast<int>(m_project.events.size()) : -1;
}

bool ProjectController::removeEvent(int step)
{
    const ProjectEvent* entry = event(step);
    return entry != nullptr && apply([id = entry->id](Data::Project& project) { return ProjectScript::removeEvent(project, id); });
}

bool ProjectController::setEventName(int step, const QString& name)
{
    const ProjectEvent* entry = event(step);
    return entry != nullptr && apply([id = entry->id, &name](Data::Project& project) { return ProjectScript::setEventName(project, id, name); });
}

bool ProjectController::setEventDate(int step, int year, int month)
{
    const ProjectEvent* entry = event(step);
    const QDate date(year, month, 1);
    if (entry == nullptr || !date.isValid() || date < dateOf(0) || date > dateOf(ProjectCase::kMaxMonths)) {
        return false;
    }
    return apply([id = entry->id, &date](Data::Project& project) { return ProjectScript::setEventDate(project, id, date); });
}

bool ProjectController::setEventMonths(int step, int monthsFromToday)
{
    const QDate date = dateOf(monthsFromToday);
    return setEventDate(step, date.year(), date.month());
}

bool ProjectController::setEventDelay(int step, const QString& delay)
{
    const ProjectEvent* entry = event(step);
    if (entry == nullptr) {
        return false;
    }
    const std::optional<double> number = typedNumber(delay);
    const QString typed = number && *number >= 0 && *number <= ProjectCase::kMaxMonths
        ? ProjectScript::monthsText(static_cast<int>(std::lround(*number))) : delay;
    return apply([id = entry->id, &typed](Data::Project& project) { return ProjectScript::setEventDelay(project, id, typed); });
}

int ProjectController::addLine(int section, int step)
{
    if (section < 0 || section > static_cast<int>(ProjectSection::Value)) {
        return -1;
    }
    int id = -1;
    const QString name = freeName(tr("New line"));
    apply([&](Data::Project& project) {
        id = ProjectScript::addLine(project, static_cast<ProjectSection>(section), step, name);
        return id > 0;
    });
    return id;
}

int ProjectController::addLineTo(int part)
{
    int id = -1;
    const QString name = freeName(tr("New line"));
    apply([&](Data::Project& project) {
        id = ProjectScript::addLineTo(project, part, name);
        return id > 0;
    });
    return id;
}

bool ProjectController::removeLine(int id)
{
    return apply([id](Data::Project& project) { return ProjectScript::removeLine(project, id); });
}

bool ProjectController::setLineName(int id, const QString& name)
{
    return apply([id, &name](Data::Project& project) { return ProjectScript::setLineName(project, id, name); });
}

bool ProjectController::setLineFormula(int id, const QString& formula)
{
    const ProjectLine* entry = line(id);
    if (entry == nullptr) {
        return false;
    }
    QString typed = formula.trimmed().isEmpty() ? QStringLiteral("0") : formula.trimmed();
    const std::optional<double> number = typedNumber(typed);
    if (entry->unit == ProjectUnit::Percent) {
        typed = withPercent(typed);
    } else if (entry->unit == ProjectUnit::Months && number && *number >= 0 && *number <= ProjectCase::kMaxMonths) {
        typed = ProjectScript::monthsText(static_cast<int>(std::lround(*number)));
    }
    return apply([id, &typed](Data::Project& project) { return ProjectScript::setFormula(project, id, typed); });
}

bool ProjectController::setLineUnit(int id, int unit)
{
    return unit >= 0 && unit <= static_cast<int>(ProjectUnit::Number)
        && apply([id, unit](Data::Project& project) { return ProjectScript::setUnit(project, id, static_cast<ProjectUnit>(unit)); });
}

void ProjectController::setHolding(int months)
{
    const int sale = sheet().comparison().sale;
    if (sale == 0) {
        return;
    }
    const QString text = ProjectScript::monthsText(std::clamp(months, kMinHolding, kMaxHolding));
    Data::Project next = m_project;
    const int id = sheet().holdingLine();
    const bool ok = id > 0 ? ProjectScript::setFormula(next, id, text) : ProjectScript::setEventDelay(next, event(sale)->id, text);
    if (!ok || next == m_project) {
        return;
    }
    if (!m_sliderTimer.isActive()) {
        keepForUndo(m_project);
    }
    m_writing = false;
    m_project = next;
    m_sliderTimer.start();
    refresh(false);
}

int ProjectController::addLoan(int step)
{
    int id = -1;
    const QString name = freeName(tr("Loan"));
    apply([&](Data::Project& project) {
        id = ProjectScript::addLoan(project, step, name);
        return id > 0;
    });
    return id;
}

bool ProjectController::removeLoan(int id)
{
    return apply([id](Data::Project& project) { return ProjectScript::removeLoan(project, id); });
}

bool ProjectController::setLoanName(int id, const QString& name)
{
    return apply([id, &name](Data::Project& project) { return ProjectScript::setLoanName(project, id, name); });
}

bool ProjectController::setLoanField(int id, const QString& field, const QString& text)
{
    const auto& fields = loanFields();
    const auto found = std::find_if(fields.cbegin(), fields.cend(), [&field](const LoanFieldEntry& entry) { return field == QLatin1String(entry.key); });
    const ProjectLoan* current = loan(id);
    if (found == fields.cend() || current == nullptr || found->unknown == current->unknown) {
        return false;
    }
    QString typed = found->unit == ProjectUnit::Percent ? withPercent(text.trimmed()) : text.trimmed();
    // A missing field is the one that the app finds: these ones keep a value.
    if (typed.isEmpty() && found->unknown && *found->unknown != LoanUnknown::Amount) {
        typed = QStringLiteral("0");
    }
    return apply([id, found, &typed](Data::Project& project) { return ProjectScript::setLoanField(project, id, found->script, typed); });
}

bool ProjectController::setLoanUnknown(int id, int unknown)
{
    const ProjectLoan* current = loan(id);
    if (current == nullptr || unknown < 0 || unknown > static_cast<int>(LoanUnknown::Amount)) {
        return false;
    }
    const auto wanted = static_cast<LoanUnknown>(unknown);
    const LoanUnknown before = current->unknown;
    if (wanted == before) {
        return true;
    }
    const double value = solvedField(sheet().loan(id).loan, before);
    const auto entryOf = [](LoanUnknown key) {
        return std::find_if(loanFields().cbegin(), loanFields().cend(), [key](const LoanFieldEntry& entry) { return entry.unknown == key; });
    };
    // The field that the app found keeps its value. With nothing found, an example.
    const QLocale french(QLocale::French);
    QString text;
    switch (before) {
    case LoanUnknown::Payment: text = value > 0 ? french.toString(value, 'f', 2) : QStringLiteral("500"); break;
    case LoanUnknown::Amount: text = value > 0 ? french.toString(value, 'f', 2) : QString(); break; // empty: automatic
    case LoanUnknown::Rate: text = value > 0 ? french.toString(value * kPercent, 'f', 3) + QStringLiteral(" %") : QStringLiteral("3,9 %"); break;
    case LoanUnknown::Duration: text = ProjectScript::monthsText(value > 0 ? static_cast<int>(value) : kDefaultLoanMonths); break;
    }
    const auto from = entryOf(before);
    const auto to = entryOf(wanted);
    return apply([&](Data::Project& project) {
        return ProjectScript::setLoanField(project, id, from->script, text) && ProjectScript::setLoanField(project, id, to->script, QString());
    });
}

bool ProjectController::setLoanEnd(int id, int year, int month)
{
    const QDate date = year > 0 ? QDate(year, month, 1) : QDate();
    if (year > 0 && !date.isValid()) {
        return false;
    }
    const QString text = date.isValid() ? date.toString(QStringLiteral("MM/yyyy")) : QString();
    return apply([id, &text](Data::Project& project) { return ProjectScript::setLoanField(project, id, LoanKey::LatestEnd, text); });
}

// ── The accounts ─────────────────────────────────────────────────────────────

bool ProjectController::setAccountUsed(int accountId, bool used)
{
    const ProjectContext::Account* account = m_context.account(accountId);
    if (account == nullptr) {
        return false;
    }
    return apply([account, used](Data::Project& project) {
        const auto same = [account](const Data::ProjectAccount& entry) { return entry.accountId == account->id; };
        if (!used) {
            project.accounts.removeIf(same);
        } else if (std::none_of(project.accounts.cbegin(), project.accounts.cend(), same)) {
            project.accounts.append({account->id, 0, std::clamp(account->percent, 0.0, Data::kMaxProjectPercent),
                                     Money::toCents(account->usualMonthly)});
        }
        return true;
    });
}

bool ProjectController::setAccountField(int accountId, const QString& field, const QString& text)
{
    const std::optional<double> value = text.trimmed().isEmpty() ? std::optional(0.0) : typedNumber(text);
    if (!value || *value < 0 || !Money::isValid(*value)
        || (field == QLatin1String("percent") && *value > Data::kMaxProjectPercent)) {
        return false;
    }
    return apply([accountId, &field, &value](Data::Project& project) {
        for (Data::ProjectAccount& entry : project.accounts) {
            if (entry.accountId != accountId) {
                continue;
            }
            if (field == QLatin1String("keep")) {
                entry.keepCents = Money::toCents(*value);
            } else if (field == QLatin1String("percent")) {
                entry.percent = *value;
            } else if (field == QLatin1String("monthly")) {
                entry.monthlyCents = Money::toCents(*value);
            }
        }
        return true;
    });
}

QStringList ProjectController::otherProjectsOf(int accountId) const
{
    QStringList names;
    for (const Data::Project& project : m_others) {
        if (std::any_of(project.accounts.cbegin(), project.accounts.cend(),
                        [accountId](const Data::ProjectAccount& entry) { return entry.accountId == accountId; })) {
            names.append(project.name);
        }
    }
    return names;
}

QVariantList ProjectController::accountIds() const
{
    QVariantList ids;
    for (const ProjectContext::Account& account : m_context.accounts) {
        ids.append(account.id);
    }
    return ids;
}

QVariantList ProjectController::usedAccounts() const
{
    QVariantList ids;
    for (const Data::ProjectAccount& entry : m_project.accounts) {
        if (m_context.account(entry.accountId) != nullptr) {
            ids.append(entry.accountId);
        }
    }
    return ids;
}

QVariantMap ProjectController::accounts() const
{
    QVariantMap result;
    const QVariantList used = usedAccounts();
    for (const ProjectContext::Account& account : m_context.accounts) {
        QVariantMap row{{"name", account.name}, {"balance", money(account.balance)}, {"used", false}};
        for (const Data::ProjectAccount& entry : m_project.accounts) {
            if (entry.accountId != account.id) {
                continue;
            }
            const double keep = Money::fromCents(entry.keepCents);
            row.insert({
                {"used", true},
                {"keep", money(keep)},
                {"percent", percent(entry.percent / kPercent)},
                {"monthly", money(Money::fromCents(entry.monthlyCents))},
                {"free", money(m_case->accountAt(account.id, 0))},
                {"atDate", money(m_case->accountAt(account.id, m_case->months()))},
                {"alsoIn", otherProjectsOf(account.id).join(QStringLiteral(", "))},
                // As the layers of savingsChart().
                {"color", used.size() > kColors ? std::min<qsizetype>(used.indexOf(account.id), kColors - 1) : used.indexOf(account.id)},
            });
        }
        result.insert(key(account.id), row);
    }
    return result;
}

// ── Calculations ─────────────────────────────────────────────────────────────

QVariantMap ProjectController::partMap(int part, ProjectSection section, int step, const QString& title, const QString& hint) const
{
    QVariantList ids;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.part == part) {
            ids.append(entry.id);
        }
    }
    return {{"section", static_cast<int>(section)}, {"step", step}, {"part", part}, {"title", title}, {"hint", hint}, {"ids", ids}};
}

QVariantList ProjectController::eventGroups() const
{
    const auto ids = [this](ProjectSection section, int step) {
        QVariantList result;
        for (const ProjectLine& entry : m_project.lines) {
            if (entry.section == section && entry.step == step && entry.part == 0) {
                result.append(entry.id);
            }
        }
        return result;
    };
    QVariantList groups;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        const bool sale = event(step)->sale;
        QVariantList sections;
        const auto add = [&](ProjectSection section, const QString& title) {
            sections.append(QVariantMap{{"section", static_cast<int>(section)}, {"step", step}, {"part", 0}, {"title", title}, {"ids", ids(section, step)}});
        };
        QVariantList loans;
        if (sale) {
            add(ProjectSection::Sale, tr("The price first, then its costs"));
        } else {
            add(ProjectSection::Cost, tr("Costs"));
            add(ProjectSection::Funding, tr("Other funding"));
            add(ProjectSection::Monthly, tr("Then each month"));
            add(ProjectSection::Yearly, tr("Then each year"));
            if (m_project.outlook.exists()) {
                add(ProjectSection::Value, tr("Value in the outlook"));
            }
            for (const Data::ProjectPeriod& period : m_project.periods) {
                if (period.step == step) {
                    sections.append(partMap(period.id, ProjectSection::Timeline, step, capitalized(period.text), {}));
                }
            }
            for (const ProjectLoan& entry : m_project.loans) {
                if (entry.step == step) {
                    loans.append(entry.id);
                }
            }
        }
        groups.append(QVariantMap{{"step", step}, {"sale", sale}, {"sections", sections}, {"loanIds", loans}});
    }
    return groups;
}

QVariantList ProjectController::eventOrder() const
{
    QVariantList steps;
    for (const int step : sheet().order()) {
        steps.append(step);
    }
    // A date has an error: the order of the script.
    // The purchases of the other situations come last.
    for (int step = 1; step <= m_project.events.size(); ++step) {
        if (!steps.contains(step)) {
            steps.append(step);
        }
    }
    return steps;
}

QVariantList ProjectController::otherGroups() const
{
    struct Group {
        ProjectSection section;
        QString title;
        QString hint;
    };
    const std::array<Group, 4> groups = {{
        {ProjectSection::Assumption, tr("Assumptions"), tr("what you suppose, in no total")},
        {ProjectSection::Result, tr("Other calculations"), tr("results, in no total")},
        {ProjectSection::Alternative, tr("The other solution"), tr("each month, to compare with a purchase that you sell")},
        {ProjectSection::ExtraSavings, tr("Extra savings"), tr("money that is on none of your accounts")},
    }};
    QVariantList result;
    for (const Group& group : groups) {
        QVariantList ids;
        for (const ProjectLine& entry : m_project.lines) {
            if (entry.section == group.section && entry.part == 0) {
                ids.append(entry.id);
            }
        }
        result.append(QVariantMap{{"section", static_cast<int>(group.section)}, {"step", 0}, {"part", 0}, {"title", group.title}, {"hint", group.hint}, {"ids", ids}});
    }
    for (const Data::ProjectPeriod& period : m_project.periods) {
        if (period.step > 0) {
            continue;
        }
        const auto owner = std::find_if(m_project.situations.cbegin(), m_project.situations.cend(),
                                        [&period](const Data::ProjectSituation& entry) { return entry.id == period.situation; });
        const auto section = period.flow == Data::ProjectPeriod::Flow::Savings ? ProjectSection::ExtraSavings : ProjectSection::Timeline;
        result.append(partMap(period.id, section, 0, capitalized(period.text),
                              owner != m_project.situations.cend() ? tr("only in \"%1\"").arg(owner->name) : tr("in each situation")));
    }
    for (const Data::ProjectGraph& graph : m_project.graphs) {
        result.append(partMap(graph.id, ProjectSection::Graph, 0, tr("Graph: %1").arg(graph.name),
                              graph.bars ? tr("a bar for each line, in the presentation") : tr("a curve for each line, in the presentation")));
    }
    return result;
}

QVariantList ProjectController::loanIds() const
{
    QVariantList ids;
    for (const ProjectLoan& entry : m_project.loans) {
        ids.append(entry.id);
    }
    return ids;
}

QVariantMap ProjectController::lines() const
{
    QVariantMap result;
    QHash<int, QString> errors; // of the periods
    for (const Data::ProjectPeriod& period : m_project.periods) {
        errors.insert(period.id, sheet().periodError(period));
    }
    for (const ProjectLine& entry : m_project.lines) {
        const ProjectSheet::Value value = sheet().line(entry.id);
        QString share;
        if (entry.section == ProjectSection::Cost && value.ok()) {
            const ProjectSheet::Value total = sheet().total(ProjectSection::Cost, entry.step);
            if (total.ok() && total.number > 0) {
                share = QStringLiteral("%1 %").arg(QLocale().toString(value.number / total.number * kPercent, 'f', 1));
            }
        }
        result.insert(key(entry.id), QVariantMap{
            {"name", entry.name},
            {"formula", entry.formula},
            {"plain", ProjectSheet::isPlainNumber(entry.formula)},
            {"unit", static_cast<int>(entry.unit)},
            {"value", value.ok() ? valueText(value.number, entry.unit) : tr("error")},
            {"share", share},
            {"note", entry.note},
            {"error", value.ok() ? errors.value(entry.part) : value.error},
        });
    }
    return result;
}

QVariantMap ProjectController::eventMap(int step) const
{
    const ProjectEvent& entry = *event(step);
    const QString wrong = tr("To correct");
    const auto text = [&wrong](const ProjectSheet::Value& value) { return value.ok() ? money(value.number) : wrong; };
    const QDate date = dateOfStep(step);
    const ProjectSheet::Value total = entry.sale ? sheet().saleMoney(step) : sheet().total(ProjectSection::Cost, step);
    const ProjectSheet::Value available = sheet().available(step);
    const ProjectSheet::Value left = sheet().left(step);

    QVariantList figures;
    QVariantList notes;
    if (entry.sale) {
        const ProjectSheet::Value debt = sheet().saleDebt(step);
        figures = {pair(tr("Loan to pay back"), text(debt)), pair(tr("Money back"), text(total)), pair(tr("Savings after"), text(left))};
        if (total.ok() && total.number < 0) {
            notes.append(note(-1, tr("The price does not pay the rest of the loan: %1 is missing.").arg(money(-total.number))));
        }
    } else {
        const ProjectSheet::Value own = sheet().ownMoney(step);
        double borrowed = 0;
        bool nothing = false; // a loan that the app finds useless
        bool loansOk = true;
        for (const ProjectLoan& loan : m_project.loans) {
            if (loan.step == step) {
                const ProjectSheet::LoanValue value = sheet().loan(loan.id);
                loansOk = loansOk && value.ok();
                borrowed += value.loan.amount;
                nothing = nothing || (value.ok() && loan.automatic() && value.loan.amount < kHalfCent);
            }
        }
        figures = {pair(tr("Savings before"), text(available)), pair(tr("Own money"), text(own)),
                   pair(tr("To borrow"), loansOk ? money(borrowed) : wrong), pair(tr("Left after"), text(left))};
        if (own.ok() && available.ok()) {
            const double missing = own.number - std::max(0.0, available.number);
            if (missing > 1) {
                notes.append(note(-1, tr("%1 will be missing at this date.").arg(money(missing))));
            } else if (nothing) {
                notes.append(note(1, tr("No loan is needed: your savings pay for all of it, and %1 is left.").arg(money(left.number))));
            } else if (borrowed < kHalfCent) {
                notes.append(note(1, tr("Your savings pay for all of it, and %1 is left.").arg(money(left.number))));
            }
        }
    }
    const bool skipped = sheet().isSkipped(step);
    if (skipped) {
        notes = {note(0, tr("Not in the situation \"%1\".").arg(m_project.situations.at(m_situation).name))};
    }
    const QString after = entry.after.isEmpty() ? QString() : tr("after the purchase of \"%1\"").arg(entry.after);
    return {{"name", entry.name}, {"sale", entry.sale}, {"month", ProjectText::month(date)}, {"year", date.year()},
            {"monthNumber", date.month()}, {"after", after}, {"delay", entry.delay}, {"total", text(total)},
            {"skipped", skipped}, {"canSell", !entry.sale && sheet().otherSide(step) == 0}, {"figures", figures}, {"notes", notes}};
}

QVariantMap ProjectController::events() const
{
    QVariantMap result;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        result.insert(key(step), eventMap(step));
    }
    return result;
}

QVariantList ProjectController::loanNotes(const ProjectLoan& loan, const ProjectSheet::LoanValue& value) const
{
    if (!value.ok()) {
        return {note(-1, value.error)};
    }
    if (value.loan.amount < kHalfCent) {
        const ProjectSheet::Value left = sheet().left(loan.step);
        const bool enough = left.ok() && left.number >= 0;
        return {note(enough ? 1 : 0, enough ? tr("No loan is needed: your savings pay for all of it, and %1 is left.").arg(money(left.number))
                                            : tr("This loan is not needed: the own money and the funding pay for all of it."))};
    }
    QVariantList notes;
    const LoanCalc::Loan& solved = value.loan;
    const ProjectSheet::Value maximum = sheet().cell(loan.id, loan.maxPayment);
    if (!maximum.ok()) {
        notes.append(note(-1, tr("Maximum: %1").arg(maximum.error)));
    } else if (maximum.number > 0 && solved.payment <= maximum.number + kHalfCent) {
        notes.append(note(1, tr("Under the maximum of %1 a month, with %2 left.")
                                 .arg(money(maximum.number), money(maximum.number - solved.payment))));
    } else if (maximum.number > 0) {
        LoanCalc::Terms terms{LoanUnknown::Amount, solved.amount, solved.rate, solved.insuranceRate,
                              static_cast<double>(solved.months), maximum.number};
        const double amount = std::floor(LoanCalc::solve(terms).amount);
        terms.unknown = LoanUnknown::Duration;
        const LoanCalc::Loan longer = LoanCalc::solve(terms);
        const QString over = tr("%1 above the maximum of %2 a month.").arg(money(solved.payment - maximum.number), money(maximum.number));
        notes.append(note(-1, over + QLatin1Char(' ')
                                  + (longer.problem == LoanCalc::Problem::None
                                         ? tr("To stay under it, borrow for %1, or borrow %2 at most.").arg(duration(longer.months), money(amount))
                                         : tr("To stay under it, borrow %1 at most.").arg(money(amount)))));
    }
    const QDate end = dateOfStep(loan.step).addMonths(solved.months);
    if (loan.latestEnd.isValid() && end > loan.latestEnd) {
        notes.append(note(-1, tr("The loan ends in %1, after the limit of %2.").arg(ProjectText::month(end), ProjectText::month(loan.latestEnd))));
    }
    if (solved.months > kBankMaxMonths) {
        notes.append(note(0, tr("The banks usually lend for 25 years at most.")));
    }
    return notes;
}

QVariantMap ProjectController::loanMap(const ProjectLoan& loan) const
{
    const ProjectSheet::LoanValue value = sheet().loan(loan.id);
    QVariantMap row{
        {"name", loan.name},
        {"forStep", purchases().size() > 1 && event(loan.step) != nullptr ? event(loan.step)->name : QString()},
        {"unknown", static_cast<int>(loan.unknown)},
        {"endYear", loan.latestEnd.isValid() ? loan.latestEnd.year() : 0},
        {"endMonth", loan.latestEnd.isValid() ? loan.latestEnd.month() : 1},
        {"notes", loanNotes(loan, value)},
    };
    QVariantMap hints;
    QVariantMap errors;
    for (const LoanFieldEntry& field : loanFields()) {
        const QString name = QLatin1String(field.key);
        if (field.unknown == loan.unknown) {
            row.insert(name, value.ok() ? valueText(solvedField(value.loan, loan.unknown), field.unit) : QStringLiteral("—"));
            QString hint = loan.unknown == LoanUnknown::Payment ? tr("calculated, with the insurance") : tr("calculated");
            if (value.ok() && loan.unknown == LoanUnknown::Duration) {
                hint = duration(value.loan.months); // the colour of the field says that it is calculated
            }
            hints.insert(name, value.ok() && value.loan.amount < kHalfCent && loan.unknown != LoanUnknown::Amount ? tr("no loan is needed") : hint);
            continue;
        }
        const QString text = loan.*(field.text);
        row.insert(name, text);
        const ProjectSheet::Value cell = sheet().cell(loan.id, text);
        if (!cell.ok()) {
            errors.insert(name, cell.error);
        } else if (text.isEmpty() && field.text == &ProjectLoan::amount) {
            hints.insert(name, value.ok() ? tr("%1: what is missing").arg(money(value.loan.amount)) : tr("what is missing"));
        } else if (text.isEmpty() && field.text == &ProjectLoan::own) {
            const ProjectSheet::Value all = sheet().available(loan.step);
            hints.insert(name, all.ok() ? tr("all the savings: %1").arg(money(std::max(0.0, all.number))) : tr("all the savings"));
        } else if (text.isEmpty()) {
            hints.insert(name, field.text == &ProjectLoan::maxPayment ? tr("no maximum")
                             : field.unknown ? tr("to fill") : tr("none"));
        } else if (field.text == &ProjectLoan::fees && value.ok() && cell.number <= 1) {
            hints.insert(name, QStringLiteral("= %1").arg(money(value.fees)));
        } else if (field.unit == ProjectUnit::Months) {
            hints.insert(name, duration(static_cast<int>(std::lround(std::clamp(cell.number, 0.0, static_cast<double>(LoanCalc::kMaxMonths))))));
        } else if (!ProjectSheet::isPlainNumber(text)) {
            hints.insert(name, QStringLiteral("= %1").arg(valueText(cell.number, field.unit)));
        }
    }
    row.insert(QStringLiteral("hints"), hints);
    row.insert(QStringLiteral("errors"), errors);
    if (value.ok() && value.loan.amount >= kHalfCent) {
        const ProjectCase::Span span = m_case->paidMonths(loan);
        const bool sold = span.last - span.first + 1 < value.loan.months;
        row.insert(QStringLiteral("results"), QVariantList{
            pair(tr("Monthly payment"), Fmt::money(value.loan.payment)),
            pair(tr("Interest"), money(value.loan.totalInterest)),
            pair(tr("Insurance"), money(value.loan.totalInsurance)),
            pair(tr("Total cost"), money(value.cost)),
            pair(sold ? tr("Paid back at the sale") : tr("Last payment"), ProjectText::month(dateOf(span.last))),
        });
    }
    return row;
}

QVariantMap ProjectController::loans() const
{
    QVariantMap result;
    for (const ProjectLoan& entry : m_project.loans) {
        result.insert(key(entry.id), loanMap(entry));
    }
    return result;
}

QVariantList ProjectController::references() const
{
    using Figure = ProjectSheet::Figure;
    using Function = ProjectSheet::Function;
    QVariantList result;
    const auto add = [&result](const QString& label, const QString& text) {
        result.append(QVariantMap{{"label", label}, {"text", text}});
    };
    const auto figure = [&add](Figure entry, const QString& value) {
        const QString name = ProjectSheet::nameOf(entry);
        add(QStringLiteral("%1 · %2").arg(name, value), QStringLiteral("[#%1]").arg(name));
    };
    // The lines first. A name that is there twice needs the name of its purchase.
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::Graph) {
            continue;
        }
        const auto same = std::count_if(m_project.lines.cbegin(), m_project.lines.cend(), [&entry](const ProjectLine& other) {
            return ProjectSheet::normalized(other.name) == ProjectSheet::normalized(entry.name);
        });
        const ProjectEvent* of = event(entry.step);
        QString name = entry.name;
        if (same > 1 && of != nullptr) {
            name = (of->sale ? tr("sale %1.%2") : QStringLiteral("%1.%2")).arg(of->name, entry.name);
        }
        const ProjectSheet::Value value = sheet().line(entry.id);
        add(QStringLiteral("%1 · %2").arg(name, value.ok() ? valueText(value.number, entry.unit) : tr("error")), QStringLiteral("[%1]").arg(name));
    }
    using EventField = ProjectSheet::EventField;
    for (const int step : purchases()) {
        const QString name = QStringLiteral("%1.%2").arg(event(step)->name, ProjectSheet::nameOf(EventField::Total));
        const ProjectSheet::Value costs = sheet().total(ProjectSection::Cost, step);
        add(QStringLiteral("%1 · %2").arg(name, costs.ok() ? money(costs.number) : QStringLiteral("—")), QStringLiteral("[%1]").arg(name));
    }
    figure(Figure::SavingsAtDate, money(m_case->savingsAt(m_case->months())));
    figure(Figure::SavingsToday, money(m_case->savingsAt(0)));
    for (const ProjectLoan& entry : m_project.loans) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        const auto field = [&](ProjectSheet::LoanField key, double number) {
            const QString name = QStringLiteral("%1.%2").arg(entry.name, ProjectSheet::nameOf(key));
            add(QStringLiteral("%1 · %2").arg(name, value.ok() ? money(number) : QStringLiteral("—")), QStringLiteral("[%1]").arg(name));
        };
        field(ProjectSheet::LoanField::Payment, value.loan.payment);
        field(ProjectSheet::LoanField::Cost, value.cost);
    }
    figure(Figure::MonthlyIncome, money(m_case->monthlyIncome()));
    figure(Figure::MonthlySpending, money(m_context.monthlySpending));
    figure(Figure::NetWorth, money(m_context.netWorth));
    for (const ProjectContext::Account& account : m_context.accounts) {
        add(QStringLiteral("%1 · %2").arg(account.name, money(account.balance)),
            QStringLiteral("[@%1]").arg(ProjectSheet::cleanName(account.name)));
    }
    if (m_project.outlook.exists()) {
        using OutlookField = ProjectSheet::OutlookField;
        const auto outlook = [&add](const QString& owner, OutlookField field) {
            const QString name = QStringLiteral("%1.%2").arg(owner, ProjectSheet::nameOf(field));
            add(name, QStringLiteral("[%1]").arg(name));
        };
        for (const OutlookField field : {OutlookField::NetWorth, OutlookField::Savings, OutlookField::Goods, OutlookField::Debt, OutlookField::Paid,
                                         OutlookField::Cost, OutlookField::PutAside, OutlookField::Gains}) {
            outlook(tr("outlook"), field);
        }
        for (const Data::ProjectSituation& entry : m_project.situations) {
            outlook(entry.name, OutlookField::NetWorth);
        }
    }
    for (const Function function : {Function::Min, Function::Max, Function::If, Function::Round, Function::Growth}) {
        const QString name = ProjectSheet::nameOf(function);
        add(name + QStringLiteral("(…)"), name + QLatin1Char('('));
    }
    return result;
}

QVariantMap ProjectController::priceTable() const
{
    const int step = m_case->firstPurchase();
    const auto price = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(), [step](const ProjectLine& entry) {
        return entry.section == ProjectSection::Cost && entry.step == step;
    });
    if (step == 0 || price == m_project.lines.cend()) {
        return {};
    }
    const ProjectSheet::Value base = sheet().line(price->id);
    if (!base.ok() || base.number <= 0) {
        return {};
    }
    const auto first = std::find_if(m_project.loans.cbegin(), m_project.loans.cend(), [step](const ProjectLoan& entry) { return entry.step == step; });
    const bool withLoan = first != m_project.loans.cend();
    QStringList header{tr("Amount"), tr("Other costs"), tr("Total")};
    if (withLoan) {
        header.append(tr("Monthly payment"));
    }
    QVariantList rows;
    ProjectCase other(m_case->project(), m_context);
    for (const int share : {80, 90, 100, 110, 120}) {
        const double amount = base.number * share / kPercent;
        other.sheet().setOverride(price->id, amount);
        const ProjectSheet::Value total = other.sheet().total(ProjectSection::Cost, step);
        QStringList cells{money(amount), total.ok() ? money(total.number - amount) : QStringLiteral("—"),
                          total.ok() ? money(total.number) : QStringLiteral("—")};
        if (withLoan) {
            const ProjectSheet::LoanValue loan = other.sheet().loan(first->id);
            cells.append(loan.ok() ? money(loan.loan.payment) : QStringLiteral("—"));
        }
        rows.append(QVariantMap{{"current", share == 100}, {"cells", cells}});
    }
    return {{"title", tr("And if \"%1\" of \"%2\" changed?").arg(price->name, event(step)->name)}, {"header", header}, {"rows", rows}};
}

QVariantMap ProjectController::dateTable() const
{
    if (shownLoans().isEmpty()) {
        return {};
    }
    const int loanId = shownLoans().first().id;
    const int step = shownLoans().first().step;
    const int current = static_cast<int>(sheet().month(step).number);
    ProjectCase other(m_case->project(), m_context);
    QVariantList rows;
    double first = 0;
    bool same = true;
    for (const int shift : {-12, 0, 12, 24, 36}) {
        const int months = current + shift;
        if ((shift < 0 && months <= 0) || months > ProjectCase::kMaxMonths) {
            continue;
        }
        other.sheet().setMonth(step, months);
        const ProjectSheet::LoanValue loan = other.sheet().loan(loanId);
        const auto cell = [&loan](double value) { return loan.ok() ? money(value) : QStringLiteral("—"); };
        if (rows.isEmpty()) {
            first = loan.loan.amount;
        }
        same = same && std::abs(loan.loan.amount - first) < kHalfUnit;
        rows.append(QVariantMap{
            {"current", shift == 0},
            {"months", months},
            {"cells", QStringList{QLocale().toString(dateOf(months), QStringLiteral("MMM yyyy")), money(other.sheet().available(step).number), cell(loan.loan.amount),
                                  cell(loan.loan.payment), cell(loan.cost)}},
        });
    }
    const bool usesSavings = shownLoans().first().automatic() && shownLoans().first().own.isEmpty();
    const QString note = usedAccounts().isEmpty()
        ? tr("The loan does not follow the date while no account pays for the project.")
        : same && rows.size() > 1 && !usesSavings
        ? tr("The loan does not follow the date: its amount does not use the savings. To link them, leave the amount and the own money of the loan empty.")
        : tr("Click a date to choose it. The prices of the project stay the same.");
    return {{"title", tr("And if \"%1\" were at another date?").arg(event(step)->name)},
            {"step", step},
            {"header", QStringList{tr("Purchase"), tr("Savings"), tr("Loan"), tr("Monthly payment"), tr("Cost of the loan")}},
            {"rows", rows},
            {"note", note}};
}

QVariantMap ProjectController::savings() const
{
    const int months = m_case->months();
    const double total = m_case->savingsAt(months);
    const bool planned = sheet().fromToday();
    const double gains = planned ? m_case->gainsAt(months) : total - m_case->savingsAt(0) - (m_case->monthlyPayments() * months);
    const double paid = total - m_case->savingsAt(0) - gains;
    QVariantList notes;
    if (usedAccounts().isEmpty()) {
        notes.append(note(0, tr("No account pays for this project yet. Choose the accounts on the Home page of the project.")));
    } else if (planned) {
        notes.append(note(0, tr("The budget of the outlook replaces the monthly payments of the accounts. With no return, you would have %1.").arg(money(total - gains))));
    } else {
        const ProjectCase flat(m_case->project(), m_context, false);
        QString text = tr("A return is never guaranteed. With no return, you would have %1.").arg(money(flat.savingsAt(months)));
        if (!shownLoans().isEmpty()) {
            const int id = shownLoans().first().id;
            const ProjectSheet::LoanValue with = sheet().loan(id);
            const ProjectSheet::LoanValue without = flat.sheet().loan(id);
            if (with.ok() && without.ok() && std::abs(with.loan.amount - without.loan.amount) > 1) {
                text += QLatin1Char(' ') + tr("The loan would be %1, not %2.").arg(money(without.loan.amount), money(with.loan.amount));
            }
        }
        notes.append(note(0, text));
        for (const Data::ProjectAccount& entry : m_project.accounts) {
            const double outside = m_case->outsideAt(entry.accountId, months);
            if (outside > kHalfCent) {
                notes.append(note(-1, tr("%1 reaches its ceiling: %2 of your payments do not fit. They count without interest.")
                                          .arg(m_context.account(entry.accountId)->name, money(outside))));
            }
        }
    }
    return {{"results", QVariantList{
                 pair(tr("In %1").arg(dateText()), money(total)),
                 pair(tr("Paid in until then"), money(paid)),
                 pair(tr("Estimated gains"), money(gains)),
             }},
            {"notes", notes}};
}

// ── Home ─────────────────────────────────────────────────────────────────────

QVariantList ProjectController::kpis() const
{
    const auto figure = [](const QString& label, const QString& value, const QString& sub, int tone = 0) {
        return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", tone}};
    };
    const auto text = [](bool ok, double value) { return ok ? money(value) : tr("To correct"); };
    const QVector<int> bought = purchases();
    const bool costsOk = std::all_of(bought.cbegin(), bought.cend(), [this](int step) { return sheet().total(ProjectSection::Cost, step).ok(); });
    QVariantList result;
    if (!bought.isEmpty() || !m_project.outlook.exists()) {
        result.append(figure(tr("Total cost"), text(costsOk, sumOf(ProjectSection::Cost)), summary()));
    }
    if (!shownLoans().isEmpty()) {
        double borrowed = 0;
        double cost = 0;
        int count = 0;
        int months = 0;
        bool ok = true;
        for (const ProjectLoan& entry : shownLoans()) {
            const ProjectSheet::LoanValue value = sheet().loan(entry.id);
            ok = ok && value.ok();
            borrowed += value.loan.amount;
            cost += value.cost;
            if (value.loan.amount >= kHalfCent) {
                ++count;
                months = value.loan.months;
            }
        }
        const double payment = m_case->highestPayment();
        const double income = m_case->monthlyIncome();
        result.append(figure(tr("To borrow"), text(ok, borrowed), ok && count == 0 ? tr("no loan is needed")
                                                                 : count == 1 ? tr("for %1").arg(duration(months)) : tr("%1 loans").arg(count)));
        result.append(figure(tr("Highest monthly payment"), text(ok, payment),
                             ok && income > 0 ? tr("%1 of your income").arg(percent(payment / income)) : tr("with the insurance")));
        result.append(figure(tr("Cost of the loans"), text(ok, cost), tr("interest, insurance and fees")));
    }
    if (const ProjectSheet::Outlook outlook = sheet().outlook(); !outlook.months.isEmpty()) {
        const ProjectSheet::Wealth& last = outlook.months.last();
        const int end = outlook.start + static_cast<int>(outlook.months.size()) - 1;
        result.append(figure(tr("Net worth"), money(last.net()), tr("in %1, with %2 of savings").arg(ProjectText::month(dateOf(end)), money(last.savings))));
    } else if (const QVector<int> order = sheet().order(); !order.isEmpty()) {
        const ProjectSheet::Value left = sheet().left(order.last());
        result.append(figure(tr("Left at the end"), text(left.ok(), left.number), tr("savings in %1").arg(ProjectText::month(dateOfStep(order.last()))),
                             left.ok() && left.number < -1 ? -1 : 0));
    }
    return result;
}

QVariantMap ProjectController::progress() const
{
    const double have = m_case->savingsAt(m_case->months());
    const int step = m_case->firstPurchase();
    const ProjectSheet::Value cost = sheet().total(ProjectSection::Cost, step);
    const double share = cost.ok() && cost.number > 0 ? std::clamp(have / cost.number, 0.0, 1.0) : 0.0;
    return {{"share", share},
            {"text", tr("%1 today and %2 a month: %3 in %4, or %5 % of the cost of \"%6\".")
                         .arg(money(m_case->savingsAt(0)), money(m_case->monthlyPayments()), money(have), dateText(),
                              QString::number(std::lround(share * kPercent)), step > 0 ? event(step)->name : m_project.name)}};
}

QString ProjectController::availableText() const { return money(m_case->savingsAt(0)); }

QVariantList ProjectController::alerts() const
{
    QVariantList result;
    if (const qsizetype wrong = m_case->problems().size(); wrong > 0) {
        result.append(note(-1, wrong == 1 ? tr("1 line to correct in Script.") : tr("%1 lines to correct in Script.").arg(wrong)));
    }
    if (m_project.events.isEmpty()) {
        result.append(note(0, tr("This project has no purchase yet. Add one in Calculations.")));
        return result;
    }
    if (usedAccounts().isEmpty()) {
        result.append(note(0, tr("No account pays for this project yet. Check the ones to use.")));
    }
    for (const int step : purchases()) {
        const ProjectEvent& entry = *event(step);
        if (entry.date.isValid() && entry.date < dateOf(0)) {
            result.append(note(-1, tr("%1: the date is past. Choose another one.").arg(entry.name)));
        }
        const ProjectSheet::Value own = sheet().ownMoney(step);
        const ProjectSheet::Value available = sheet().available(step);
        if (!own.ok() || !available.ok()) {
            continue;
        }
        const bool withLoan = std::any_of(m_project.loans.cbegin(), m_project.loans.cend(), [this, step](const ProjectLoan& loan) {
            return loan.step == step && sheet().loan(loan.id).loan.amount >= kHalfCent;
        });
        const double left = available.number - own.number;
        const double missing = own.number - std::max(0.0, available.number);
        if (missing > 1) {
            const std::optional<int> ready = step == m_case->firstPurchase() ? m_case->readyMonth() : std::nullopt;
            QString text = ready ? tr("%1: %2 will be missing at this date. You have it in %3.")
                                       .arg(entry.name, money(missing), ProjectText::month(dateOf(*ready)))
                                 : tr("%1: %2 will be missing at this date.").arg(entry.name, money(missing));
            if (!withLoan) {
                text += QLatin1Char(' ') + tr("A loan can pay the difference.");
            }
            result.append(note(-1, text));
        } else if (withLoan) {
            result.append(note(1, tr("%1: your savings and the loan pay for all of it. %2 is left.").arg(entry.name, money(std::max(0.0, left)))));
        } else {
            result.append(note(1, tr("%1: no loan is needed, and %2 is left.").arg(entry.name, money(left))));
        }
    }
    for (const ProjectLoan& entry : shownLoans()) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        const ProjectSheet::Value maximum = sheet().cell(entry.id, entry.maxPayment);
        if (value.ok() && value.loan.amount >= kHalfCent && maximum.ok() && maximum.number > 0) {
            const bool over = value.loan.payment > maximum.number + kHalfCent;
            result.append(over ? note(-1, tr("%1: %2 a month, %3 above your maximum.")
                                              .arg(entry.name, money(value.loan.payment), money(value.loan.payment - maximum.number)))
                               : note(1, tr("%1: %2 a month, under your maximum of %3.")
                                             .arg(entry.name, money(value.loan.payment), money(maximum.number))));
        }
    }
    for (const QVariantMap& answer : {comparison(), situations()}) {
        if (const QString verdict = answer.value(QStringLiteral("verdict")).toString(); !verdict.isEmpty()) {
            result.append(note(0, verdict));
        }
    }
    return result;
}

QVariantList ProjectController::calendar() const
{
    QVector<std::pair<QDate, QString>> steps{{dateOf(0), tr("%1 available for the project").arg(availableText())}};
    const std::optional<int> ready = m_case->readyMonth();
    if (ready && *ready > 0 && *ready < m_case->months()) {
        steps.append({dateOf(*ready), tr("You have the savings that the first purchase needs")});
    }
    for (const int step : sheet().order()) {
        const QString& name = event(step)->name;
        if (event(step)->sale) {
            const ProjectSheet::Value value = sheet().saleMoney(step);
            steps.append({dateOfStep(step), value.ok() && value.number >= 0 ? tr("Sale of \"%1\": %2 back").arg(name, money(value.number)) : tr("Sale of \"%1\"").arg(name)});
        } else {
            const ProjectSheet::Value value = sheet().total(ProjectSection::Cost, step);
            steps.append({dateOfStep(step), value.ok() ? tr("Purchase of \"%1\": %2").arg(name, money(value.number)) : tr("Purchase of \"%1\"").arg(name)});
        }
    }
    for (const ProjectLoan& entry : shownLoans()) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        const ProjectCase::Span span = m_case->paidMonths(entry);
        // A sale pays its loan back.
        if (value.ok() && value.loan.amount >= kHalfCent && span.last - span.first + 1 == value.loan.months) {
            steps.append({dateOf(span.last), tr("End of \"%1\"").arg(entry.name)});
        }
    }
    std::stable_sort(steps.begin(), steps.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    QVariantList result;
    for (const auto& [date, text] : std::as_const(steps)) {
        QString month = ProjectText::month(date);
        month[0] = month.at(0).toUpper();
        result.append(QVariantMap{{"date", month}, {"text", text}});
    }
    return result;
}

// ── Presentation ─────────────────────────────────────────────────────────────

QVariantMap ProjectController::presentation() const
{
    const QVector<int> bought = purchases();
    if (m_project.events.isEmpty() || !m_case->problems().isEmpty()) {
        return {};
    }
    const bool one = bought.size() == 1;
    QVector<std::pair<QString, double>> uses;
    double own = 0;
    for (const int step : bought) {
        own += sheet().ownMoney(step).number;
        if (!one) {
            uses.append({event(step)->name, sheet().total(ProjectSection::Cost, step).number});
        }
    }
    double sold = 0;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        sold += event(step)->sale && !sheet().isSkipped(step) ? sheet().saleMoney(step).number : 0;
    }
    if (one) {
        for (const ProjectLine& entry : m_project.lines) {
            if (entry.section == ProjectSection::Cost && entry.step == bought.first()) {
                uses.append({entry.name, sheet().line(entry.id).number});
            }
        }
    }
    QVector<std::pair<QString, double>> sources{{sold > 0 && !one ? tr("Savings and money of the sales") : tr("Savings"), own}};
    QVariantList credits;
    double fees = 0;
    double borrowed = 0;
    for (const ProjectLoan& entry : shownLoans()) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        if (value.loan.amount < kHalfCent) {
            continue;
        }
        sources.append({entry.name, value.loan.amount});
        fees += value.fees;
        borrowed += value.loan.amount;
        credits.append(QVariantMap{
            {"title", tr("%1, %2 at %3").arg(entry.name, duration(value.loan.months), percent(value.loan.rate))},
            {"parts", partsOf({{tr("Interest"), value.loan.totalInterest}, {tr("Insurance"), value.loan.totalInsurance}, {tr("Fees"), value.fees}}, false)},
        });
    }
    sources.append({tr("Other funding"), sumOf(ProjectSection::Funding)});

    const QString cost = money(sumOf(ProjectSection::Cost));
    const QString payment = money(m_case->highestPayment());
    const QString headline = bought.isEmpty() ? tr("%1: no purchase in this situation.").arg(m_project.name)
        : credits.isEmpty() ? tr("%1: %2, with no loan.").arg(m_project.name, cost)
        : credits.size() == 1 ? tr("%1: %2, with a loan of %3 at %4 a month.").arg(m_project.name, cost, money(borrowed), payment)
                              : tr("%1: %2, with %3 of loans and at most %4 a month.").arg(m_project.name, cost, money(borrowed), payment);

    QStringList plan;
    for (const Data::ProjectAccount& entry : m_project.accounts) {
        if (const ProjectContext::Account* account = m_context.account(entry.accountId)) {
            plan.append(QStringLiteral("%1 %2").arg(account->name, money(m_case->accountAt(entry.accountId, m_case->months()))));
        }
    }
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::ExtraSavings) {
            plan.append(QStringLiteral("%1 %2").arg(entry.name, money(sheet().line(entry.id).number)));
        }
    }
    QString sourceNote = sheet().fromToday()
        ? tr("Expected savings in %1: %2.").arg(dateText(), money(m_case->savingsAt(m_case->months())))
        : plan.isEmpty() ? tr("No account is chosen.")
                                        : tr("Expected savings in %1: %2.").arg(dateText(), plan.join(QStringLiteral(", ")));
    if (fees > kHalfCent) {
        sourceNote += QLatin1Char(' ') + tr("The %1 of loan fees are included.").arg(money(fees));
    }
    QVariantList results;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::Result) {
            results.append(QVariantMap{{"label", entry.name}, {"value", valueText(sheet().line(entry.id).number, entry.unit)}, {"note", entry.note}});
        }
    }
    for (const int step : sheet().order()) {
        const QString name = event(step)->name;
        results.append(pair(event(step)->sale ? tr("Left after the sale of \"%1\"").arg(name) : tr("Left after \"%1\"").arg(name),
                            money(sheet().left(step).number)));
    }
    return {{"headline", headline},
            {"uses", partsOf(uses, one)},
            {"sources", bought.isEmpty() ? QVariantList{} : partsOf(sources, false)},
            {"sourceNote", sourceNote},
            {"credits", credits},
            {"figures", results}};
}

QVariantMap ProjectController::comparison() const
{
    const ProjectSheet::Comparison found = sheet().comparison();
    if (found.sale == 0) {
        return {};
    }
    if (!found.error.isEmpty()) {
        return {{"error", found.error}};
    }
    QVector<ProjectSheet::Part> parts = found.parts;
    double positive = 0;
    for (const ProjectSheet::Part& part : std::as_const(parts)) {
        positive += std::max(0.0, part.value);
    }
    std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.value > b.value; });

    std::optional<int> breakEven;
    ProjectCase other(m_case->project(), m_context);
    for (int months = 1; months <= kBreakEvenMonths && !breakEven; ++months) {
        other.sheet().setHolding(months);
        const ProjectSheet::Comparison at = other.sheet().comparison();
        if (at.error.isEmpty() && at.buy <= at.other) {
            breakEven = months;
        }
    }

    const QString& choice = m_project.alternative;
    const QString& name = event(found.sale)->name;
    const double gap = found.buy - found.other;
    const QString verdict = gap > 0
        ? tr("Over %1, buying then selling \"%2\" costs %3 more than \"%4\".").arg(duration(found.months), name, money(gap), choice)
        : tr("Over %1, buying then selling \"%2\" costs %3 less than \"%4\".").arg(duration(found.months), name, money(-gap), choice);
    QString detail;
    if (positive > 0) {
        detail = tr("The largest part is \"%1\": %2 % of the cost of buying.")
                     .arg(parts.first().name).arg(std::lround(parts.first().value / positive * kPercent)) + QLatin1Char(' ');
    }
    if (found.months > 0) {
        detail += tr("That is %1 a month, and %2 for \"%3\".").arg(money(found.buy / found.months), money(found.other / found.months), choice) + QLatin1Char(' ');
    }
    detail += breakEven ? tr("Buying becomes cheaper from %1.").arg(duration(*breakEven))
                        : tr("\"%1\" stays cheaper, even after 15 years.").arg(choice);

    const double most = std::max({found.buy, found.other, 1.0});
    const auto bar = [most](const QString& label, double value, const QString& kind) {
        return QVariantMap{{"label", label}, {"share", std::clamp(value / most, 0.0, 1.0)}, {"text", money(value)}, {"kind", kind}};
    };
    QVariantList bars{bar(tr("Buy, then sell"), found.buy, QStringLiteral("buy"))};
    for (const ProjectSheet::Part& part : std::as_const(parts)) {
        if (std::abs(part.value) >= kHalfUnit) {
            bars.append(bar(part.name, part.value, QStringLiteral("part")));
        }
    }
    bars.append(bar(choice, found.other, QStringLiteral("rent")));
    return {{"verdict", verdict}, {"detail", detail}, {"months", found.months}, {"monthsText", duration(found.months)}, {"other", choice}, {"bars", bars}};
}

// ── The outlook ──────────────────────────────────────────────────────────────

QVector<ProjectController::Situation> ProjectController::outlooks() const
{
    QVector<Situation> result;
    if (!m_project.outlook.exists()) {
        return result;
    }
    // Without a situation in the script: the project itself.
    if (m_project.situations.isEmpty()) {
        result.append({m_project.name, sheet().outlook()});
    }
    for (qsizetype i = 0; i < m_project.situations.size(); ++i) {
        result.append({m_project.situations.at(i).name, sheet().situation(static_cast<int>(i)).outlook()});
    }
    return result;
}

QVariantMap ProjectController::situations() const
{
    const QVector<Situation> found = outlooks();
    if (found.isEmpty()) {
        return {};
    }
    const Situation* best = nullptr;
    const Situation* second = nullptr;
    const auto net = [](const Situation& entry) { return entry.outlook.months.last().net(); };
    for (const Situation& entry : found) {
        if (!entry.outlook.error.isEmpty()) {
            continue;
        }
        if (best == nullptr || net(entry) > net(*best)) {
            second = std::exchange(best, &entry);
        } else if (second == nullptr || net(entry) > net(*second)) {
            second = &entry;
        }
    }
    if (best == nullptr) {
        return {{"error", found.first().outlook.error}};
    }
    const int start = best->outlook.start;
    const int months = static_cast<int>(best->outlook.months.size()) - 1;
    const QString month = ProjectText::month(dateOf(start + months));

    QVariantList rows;
    QVariantList notes;
    for (const Situation& entry : found) {
        if (!entry.outlook.error.isEmpty()) {
            notes.append(note(-1, QStringLiteral("%1: %2").arg(entry.name, entry.outlook.error)));
            continue;
        }
        const ProjectSheet::Wealth& last = entry.outlook.months.last();
        const double gap = net(entry) - net(*best);
        rows.append(QVariantMap{
            {"current", &entry == best && second != nullptr},
            {"cells", QStringList{entry.name, money(last.paid), money(last.cost), money(last.saved), money(last.savings), money(last.goods),
                                  money(last.debt), money(last.net()), &entry == best ? QStringLiteral("—") : money(gap)}},
        });
        if (entry.outlook.lowest < -1) {
            notes.append(note(-1, tr("%1: the savings go down to %2 in %3. This situation needs a loan, or more savings.")
                                      .arg(entry.name, money(entry.outlook.lowest), ProjectText::month(dateOf(entry.outlook.lowestMonth)))));
        }
    }
    notes.append(note(0, tr("The budget is %1 a month for the home and the savings. What the home does not cost is put aside, at %2 a year.")
                             .arg(money(best->outlook.budget), percent(best->outlook.rate))));
    notes.append(note(0, tr("Paid in all: the own money of the purchases, the loan payments and the costs, less the income and the money of the sales. "
                            "Lost for good: the rent, the interest, the fees, the charges, and the loss on the prices.")));
    QString verdict;
    if (second != nullptr) {
        verdict = net(*best) - net(*second) < kHalfUnit
            ? tr("In %1, \"%2\" and \"%3\" leave the same: %4.").arg(month, best->name, second->name, money(net(*best)))
            : tr("In %1, \"%2\" leaves the most: %3, or %4 more than \"%5\".")
                  .arg(month, best->name, money(net(*best)), money(net(*best) - net(*second)), second->name);
    }
    return {{"title", tr("What do you have in %1?").arg(month)},
            {"verdict", verdict},
            {"notes", notes},
            {"header", QStringList{tr("Situation"), tr("Paid in all"), tr("Lost for good"), tr("Put aside"), tr("Savings at the end"),
                                   tr("Value of the purchases"), tr("Left to pay back"), tr("Net worth"), tr("Difference")}},
            {"rows", rows}};
}

QVariantMap ProjectController::phases() const
{
    const ProjectSheet::Outlook outlook = sheet().outlook();
    const int end = outlook.start + static_cast<int>(outlook.months.size()) - 1;
    if (!outlook.error.isEmpty() || end <= outlook.start) {
        return {};
    }
    QVector<int> marks = outlook.marks;
    marks.append(end);
    QVariantList rows;
    int from = outlook.start;
    for (const int mark : std::as_const(marks)) {
        const ProjectSheet::Wealth& before = outlook.months.at(from - outlook.start);
        const ProjectSheet::Wealth& after = outlook.months.at(mark - outlook.start);
        const double months = mark - from;
        const double once = after.once - before.once;
        const double monthly = after.monthly - before.monthly;
        rows.append(QVariantMap{
            {"current", false},
            {"cells", QStringList{tr("%1 – %2").arg(shortMonth(dateOf(from)), shortMonth(dateOf(mark))), money(monthly / months),
                                  money((after.saved - before.saved + once) / months), money(once), money(after.savings), money(after.net())}},
        });
        from = mark;
    }
    return {{"title", m_project.situations.isEmpty() ? tr("Before and after each purchase")
                                                     : tr("Before and after each purchase: %1").arg(m_project.situations.at(m_situation).name)},
            {"header", QStringList{tr("Period"), tr("Costs a month"), tr("Put aside a month"), tr("Other costs"), tr("Savings at the end"), tr("Net worth")}},
            {"rows", rows},
            {"note", tr("The amounts of a month are averages. The costs of a month have the loan payments, less the income. "
                        "The other costs do not come each month. The purchases are not in this table.")}};
}

// ── The graphs of the script ─────────────────────────────────────────────────

QVariantList ProjectController::graphs() const
{
    QVariantList result;
    for (const Data::ProjectGraph& graph : m_project.graphs) {
        QVariantMap map{{"id", graph.id}, {"name", graph.name}, {"isBars", graph.bars}};
        QVector<std::pair<const ProjectLine*, ProjectSheet::Value>> values;
        double most = 1;
        for (const ProjectLine& entry : m_project.lines) {
            if (entry.part == graph.id) {
                values.append({&entry, sheet().line(entry.id)});
                most = std::max(most, std::abs(values.last().second.number));
            }
        }
        QStringList errors;
        QVariantList bars;
        for (const auto& [entry, value] : std::as_const(values)) {
            if (!value.ok()) {
                errors.append(QStringLiteral("%1: %2").arg(entry->name, value.error));
            } else if (graph.bars) {
                bars.append(QVariantMap{{"label", entry->name}, {"share", std::abs(value.number) / most}, {"negative", value.number < 0},
                                        {"text", valueText(value.number, entry->unit)}, {"note", entry->note}});
            }
        }
        if (!graph.bars && values.size() > kCurves) {
            errors.append(tr("A graph shows %1 curves at most. The other lines are not there.").arg(kCurves));
        }
        map.insert(QStringLiteral("error"), errors.join(QLatin1Char('\n')));
        map.insert(QStringLiteral("bars"), bars);
        result.append(map);
    }
    return result;
}

QVariantMap ProjectController::graphChart(int id) const
{
    constexpr int kMaxPoints = 120;
    const ProjectSheet::Outlook outlook = sheet().outlook();
    const int start = outlook.months.isEmpty() ? 0 : outlook.start;
    const int end = outlook.months.isEmpty() ? kMaxHolding : start + static_cast<int>(outlook.months.size()) - 1;
    const int step = std::max(1, (end - start + kMaxPoints - 1) / kMaxPoints);
    QVariantList series;
    double least = 0;
    double most = 0;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.part != id || series.size() == kCurves || !sheet().line(entry.id).ok()) {
            continue;
        }
        QVariantList points;
        for (int month = start; month <= end; month = month < end ? std::min(month + step, end) : end + 1) {
            const double value = sheet().lineAt(entry.id, month).number;
            points.append(QVariantMap{{"x", msOf(dateOf(month))}, {"y", value}});
            least = std::min(least, value);
            most = std::max(most, value);
        }
        series.append(QVariantMap{{"name", entry.name}, {"points", points}});
    }
    if (series.isEmpty() || end <= start) {
        return {};
    }
    return {{"series", series}, {"min", msOf(dateOf(start))}, {"maxX", msOf(dateOf(end))}, {"minY", least * kHeadroom}, {"max", most > least ? most * kHeadroom : least + 1}};
}

// ── The charts ───────────────────────────────────────────────────────────────

QVariantMap ProjectController::savingsChart() const
{
    constexpr int kAfter = 24; // months after the last purchase or sale
    constexpr int kMaxPoints = 60;
    struct Source {
        QString name;
        int account; // -1: the extra savings
    };
    QVector<Source> used;
    for (const QVariant& id : usedAccounts()) {
        used.append({m_context.account(id.toInt())->name, id.toInt()});
    }
    const bool planned = sheet().fromToday();
    const int months = m_case->months();
    if (planned) {
        used = {{tr("Savings"), -1}};
    } else if (m_case->extraAt(ProjectCase::kMaxMonths) >= kHalfCent) {
        used.append({tr("Extra savings"), -1});
    }
    if (used.isEmpty()) {
        return {};
    }
    int last = months;
    for (int step = 1; step <= m_project.events.size(); ++step) {
        last = std::max(last, static_cast<int>(sheet().month(step).number));
    }
    // With a budget, the savings after a purchase are in the outlook.
    const int end = planned ? (months > 0 ? months : static_cast<int>(sheet().outlookEnd().number)) : std::min(last + kAfter, ProjectCase::kMaxMonths);
    if (end == 0) {
        return {};
    }
    const int step = std::max(1, (end + kMaxPoints - 1) / kMaxPoints);
    QVector<int> at;
    for (int month = 0; month < end; month += step) {
        at.append(month);
    }
    at.append(end);

    QVector<double> under(at.size(), 0.0);
    QVariantList layers;
    const qsizetype count = std::min<qsizetype>(used.size(), kColors);
    for (qsizetype layer = 0; layer < count; ++layer) {
        // The last layer has the rest of the accounts.
        const qsizetype lastOf = layer == kColors - 1 ? used.size() - 1 : layer;
        QVariantList points;
        QVariantList own;
        for (qsizetype i = 0; i < at.size(); ++i) {
            double value = 0;
            for (qsizetype index = layer; index <= lastOf; ++index) {
                value += used.at(index).account < 0 ? (planned ? m_case->savingsAt(at.at(i)) : m_case->extraAt(at.at(i))) : m_case->accountAt(used.at(index).account, at.at(i));
            }
            under[i] += value;
            own.append(value);
            points.append(QVariantMap{{"x", msOf(dateOf(at.at(i)))}, {"y", under.at(i)}});
        }
        layers.append(QVariantMap{
            {"name", lastOf > layer ? tr("Others") : used.at(layer).name}, {"own", own}, {"points", points}});
    }
    return {{"layers", layers},
            {"min", msOf(dateOf(0))},
            {"maxX", msOf(dateOf(end))},
            {"max", std::max(1.0, m_case->savingsAt(end)) * kHeadroom},
            {"markerX", msOf(dateOf(months))},
            {"markerY", m_case->savingsAt(months)}};
}

QVariantMap ProjectController::debtChart() const
{
    constexpr int kMaxPoints = 80;
    QVariantList series;
    double most = 0;
    QDate first;
    QDate last;
    for (const ProjectLoan& entry : shownLoans()) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        if (!value.ok() || value.loan.amount <= 0) {
            continue;
        }
        const QDate start = dateOfStep(entry.step);
        const ProjectCase::Span span = m_case->paidMonths(entry); // a sale pays its loan back
        const int end = span.last - span.first + 1;
        const int step = std::max(1, (end + kMaxPoints - 1) / kMaxPoints);
        QVariantList points;
        for (int month = 0; month < end; month += step) {
            points.append(QVariantMap{{"x", msOf(start.addMonths(month))}, {"y", value.loan.balanceAfter(month)}});
        }
        points.append(QVariantMap{{"x", msOf(start.addMonths(end))}, {"y", value.loan.balanceAfter(end)}});
        series.append(QVariantMap{{"name", entry.name}, {"points", points}});
        most = std::max(most, value.loan.amount);
        first = first.isValid() ? std::min(first, start) : start;
        last = last.isValid() ? std::max(last, start.addMonths(end)) : start.addMonths(end);
    }
    if (series.isEmpty()) {
        return {};
    }
    return {{"loans", series}, {"max", most * kHeadroom}, {"min", msOf(first)}, {"maxX", msOf(last)}};
}

QVariantMap ProjectController::comparisonChart() const
{
    constexpr int kStep = 6; // months
    if (sheet().comparison().sale == 0) {
        return {};
    }
    QVariantList buy;
    QVariantList rent;
    double most = 1;
    ProjectCase other(m_case->project(), m_context);
    for (int months = kMinHolding; months <= kMaxHolding; months += kStep) {
        other.sheet().setHolding(months);
        const ProjectSheet::Comparison at = other.sheet().comparison();
        if (!at.error.isEmpty()) {
            return {};
        }
        const double years = static_cast<double>(months) / kMonthsPerYear;
        buy.append(QVariantMap{{"x", years}, {"y", std::max(0.0, at.buy)}});
        rent.append(QVariantMap{{"x", years}, {"y", std::max(0.0, at.other)}});
        most = std::max({most, at.buy, at.other});
    }
    return {{"buy", buy}, {"rent", rent}, {"max", most * kHeadroom}};
}

QVariantMap ProjectController::situationsChart() const
{
    constexpr int kMaxPoints = 120;
    QVariantList series;
    double least = 0;
    double most = 1;
    int start = 0;
    qsizetype last = 0;
    for (const Situation& entry : outlooks()) {
        if (entry.outlook.months.isEmpty() || series.size() == kCurves) {
            continue;
        }
        start = entry.outlook.start;
        last = entry.outlook.months.size() - 1;
        const qsizetype step = std::max<qsizetype>(1, (last + kMaxPoints - 1) / kMaxPoints);
        QVariantList points;
        for (qsizetype month = 0; month <= last; month = month < last ? std::min(month + step, last) : last + 1) {
            const double value = entry.outlook.months.at(month).net();
            points.append(QVariantMap{{"x", msOf(dateOf(start + static_cast<int>(month)))}, {"y", value}});
            least = std::min(least, value);
            most = std::max(most, value);
        }
        series.append(QVariantMap{{"name", entry.name}, {"points", points}});
    }
    if (series.isEmpty() || last == 0) {
        return {};
    }
    return {{"series", series}, {"min", msOf(dateOf(start))}, {"maxX", msOf(dateOf(start + static_cast<int>(last)))}, {"minY", least * kHeadroom}, {"max", most * kHeadroom}};
}
