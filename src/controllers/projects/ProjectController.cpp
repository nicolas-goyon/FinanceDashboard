#include "ProjectController.h"

#include "ProjectResources.h"
#include "ProjectTemplates.h"
#include "ProjectText.h"
#include "calc/LoanCalc.h"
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
#include <utility>

using Data::LoanUnknown;
using Data::ProjectLine;
using Data::ProjectLoan;
using Data::ProjectSection;
using Data::ProjectUnit;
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
constexpr int kDefaultLoanMonths = 60;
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
    QString ProjectLoan::* text;
    ProjectUnit unit;
    std::optional<LoanUnknown> unknown;
};
const std::array<LoanFieldEntry, 7>& loanFields()
{
    static const std::array<LoanFieldEntry, 7> fields = {{
        {"amount", &ProjectLoan::amount, ProjectUnit::Money, LoanUnknown::Amount},
        {"rate", &ProjectLoan::rate, ProjectUnit::Percent, LoanUnknown::Rate},
        {"insurance", &ProjectLoan::insurance, ProjectUnit::Percent, std::nullopt},
        {"months", &ProjectLoan::months, ProjectUnit::Months, LoanUnknown::Duration},
        {"payment", &ProjectLoan::payment, ProjectUnit::Money, LoanUnknown::Payment},
        {"fees", &ProjectLoan::fees, ProjectUnit::Money, std::nullopt},
        {"maxPayment", &ProjectLoan::maxPayment, ProjectUnit::Money, std::nullopt},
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
    refresh(false);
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
    m_project = {};
    m_project.id = id;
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

void ProjectController::refresh(bool layout)
{
    if (!m_context.today.isValid()) {
        m_context.today = QDate::currentDate();
    }
    if (!m_project.date.isValid()) {
        m_project.date = QDate(m_context.today.year(), m_context.today.month(), 1);
    }
    m_case.emplace(m_project, m_context);
    if (layout) {
        emit layoutChanged();
    }
    emit changed();
}

void ProjectController::store()
{
    Database& db = Database::instance();
    m_error = db.saveProject(m_project) < 0 ? db.lastError() : QString();
}

bool ProjectController::apply(bool layout, const std::function<void(Data::Project&)>& change)
{
    if (m_project.id < 0) {
        return false;
    }
    Data::Project next = m_project;
    change(next);
    if (next == m_project) {
        return true;
    }
    m_sliderTimer.stop();
    m_undo.append(std::exchange(m_project, next));
    if (m_undo.size() > kMaxUndo) {
        m_undo.removeFirst();
    }
    store();
    refresh(layout);
    return true;
}

void ProjectController::undo()
{
    if (m_undo.isEmpty()) {
        return;
    }
    m_sliderTimer.stop();
    m_project = m_undo.takeLast();
    store();
    refresh(true);
}

QString ProjectController::styleText() const { return ProjectTemplates::title(m_project.style); }

QVariantList ProjectController::resources() const { return ProjectResources::subjects(); }

QString ProjectController::resourceSubject() const { return ProjectResources::subjectOf(m_project.style); }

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
QString ProjectController::dateText() const { return ProjectText::month(m_project.date); }

QDate ProjectController::dateOf(int monthsFromToday) const
{
    return QDate(m_context.today.year(), m_context.today.month(), 1).addMonths(monthsFromToday);
}

bool ProjectController::setName(const QString& name)
{
    const QString clean = name.simplified();
    return !clean.isEmpty() && apply(false, [&clean](Data::Project& project) { project.name = clean; });
}

bool ProjectController::setDate(int year, int month)
{
    const QDate date(year, month, 1);
    if (!date.isValid() || date < dateOf(0) || date > dateOf(ProjectCase::kMaxMonths)) {
        return false;
    }
    return apply(false, [&date](Data::Project& project) { project.date = date; });
}

bool ProjectController::setMonthsFromToday(int months)
{
    const QDate date = dateOf(months);
    return setDate(date.year(), date.month());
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
    return apply(false, [&cents](Data::Project& project) { project.incomeCents = cents; });
}

// ── Lines and loans ──────────────────────────────────────────────────────────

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

const ProjectLine* ProjectController::holdingLine() const
{
    const auto found = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(), [](const ProjectLine& entry) { return entry.holding; });
    return found == m_project.lines.cend() ? nullptr : &*found;
}

int ProjectController::holdingMonths() const
{
    const ProjectLine* entry = holdingLine();
    if (entry == nullptr) {
        return 0;
    }
    const double months = sheet().line(entry->id).number;
    return static_cast<int>(std::lround(std::clamp(months, 0.0, static_cast<double>(ProjectCase::kMaxMonths))));
}

bool ProjectController::hasStep2() const
{
    return std::any_of(m_project.lines.cbegin(), m_project.lines.cend(),
                       [](const ProjectLine& entry) { return entry.section == ProjectSection::Cost && entry.step == 2; });
}

int ProjectController::newId() const
{
    int id = 0;
    for (const ProjectLine& entry : m_project.lines) { id = std::max(id, entry.id); }
    for (const ProjectLoan& entry : m_project.loans) { id = std::max(id, entry.id); }
    return id + 1;
}

bool ProjectController::isNameTaken(const QString& name, int exceptId) const
{
    const QString wanted = ProjectSheet::normalized(name);
    const auto same = [&wanted, exceptId](const auto& entry) {
        return entry.id != exceptId && ProjectSheet::normalized(entry.name) == wanted;
    };
    return std::any_of(m_project.lines.cbegin(), m_project.lines.cend(), same)
        || std::any_of(m_project.loans.cbegin(), m_project.loans.cend(), same);
}

QString ProjectController::freeName(const QString& base) const
{
    QString name = base;
    for (int number = 2; isNameTaken(name, -1); ++number) {
        name = QStringLiteral("%1 %2").arg(base).arg(number);
    }
    return name;
}

int ProjectController::addLine(int section, int step)
{
    if (section < 0 || section > static_cast<int>(ProjectSection::Rent) || step < 1 || step > 2) {
        return -1;
    }
    ProjectLine added;
    added.id = newId();
    added.section = static_cast<ProjectSection>(section);
    added.step = step;
    added.name = freeName(tr("New line"));
    added.formula = QStringLiteral("0");
    return apply(true, [&added](Data::Project& project) { project.lines.append(added); }) ? added.id : -1;
}

bool ProjectController::removeLine(int id)
{
    const ProjectLine* entry = line(id);
    // The comparison needs its duration.
    if (entry == nullptr || entry->holding) {
        return false;
    }
    return apply(true, [id](Data::Project& project) {
        project.lines.removeIf([id](const ProjectLine& candidate) { return candidate.id == id; });
    });
}

namespace {

void renameEverywhere(Data::Project& project, const QString& from, const QString& to)
{
    for (ProjectLine& entry : project.lines) {
        entry.formula = ProjectSheet::renamed(entry.formula, from, to);
    }
    for (ProjectLoan& entry : project.loans) {
        for (const LoanFieldEntry& field : loanFields()) {
            entry.*(field.text) = ProjectSheet::renamed(entry.*(field.text), from, to);
        }
    }
}

template<typename Entries>
void renameEntry(Data::Project& project, Entries& entries, int id, const QString& name)
{
    for (auto& entry : entries) {
        if (entry.id == id) {
            const QString from = std::exchange(entry.name, name);
            renameEverywhere(project, from, name);
            return;
        }
    }
}

} // namespace

bool ProjectController::setLineName(int id, const QString& name)
{
    const QString clean = ProjectSheet::cleanName(name);
    if (line(id) == nullptr || clean.isEmpty() || isNameTaken(clean, id)) {
        return false;
    }
    return apply(false, [id, &clean](Data::Project& project) { renameEntry(project, project.lines, id, clean); });
}

bool ProjectController::setLineFormula(int id, const QString& formula)
{
    return line(id) != nullptr && apply(false, [id, &formula](Data::Project& project) {
        for (ProjectLine& entry : project.lines) {
            if (entry.id == id) {
                const QString typed = formula.trimmed().isEmpty() ? QStringLiteral("0") : formula.trimmed();
                entry.formula = entry.unit == ProjectUnit::Percent ? withPercent(typed) : typed;
            }
        }
    });
}

bool ProjectController::setLineUnit(int id, int unit)
{
    if (line(id) == nullptr || unit < 0 || unit > static_cast<int>(ProjectUnit::Number)) {
        return false;
    }
    return apply(false, [id, unit](Data::Project& project) {
        for (ProjectLine& entry : project.lines) {
            if (entry.id == id) {
                entry.unit = static_cast<ProjectUnit>(unit);
            }
        }
    });
}

void ProjectController::setHolding(int months)
{
    const ProjectLine* entry = holdingLine();
    const QString formula = QString::number(std::clamp(months, kMinHolding, kMaxHolding));
    if (entry == nullptr || entry->formula == formula) {
        return;
    }
    if (!m_sliderTimer.isActive()) {
        m_undo.append(m_project);
        if (m_undo.size() > kMaxUndo) {
            m_undo.removeFirst();
        }
    }
    const int id = entry->id;
    for (ProjectLine& candidate : m_project.lines) {
        if (candidate.id == id) {
            candidate.formula = formula;
        }
    }
    m_sliderTimer.start();
    refresh(false);
}

int ProjectController::addLoan()
{
    using Figure = ProjectSheet::Figure;
    ProjectLoan added;
    added.id = newId();
    added.name = freeName(tr("Loan"));
    added.amount = QStringLiteral("[#%1] - [#%2] - [#%3]")
                       .arg(ProjectSheet::nameOf(Figure::TotalCosts), ProjectSheet::nameOf(Figure::TotalFunding),
                            ProjectSheet::nameOf(Figure::SavingsAtDate));
    added.rate = QStringLiteral("3,9 %");
    added.insurance = QStringLiteral("0,30 %");
    added.months = QString::number(kDefaultLoanMonths);
    added.fees = QStringLiteral("0");
    return apply(true, [&added](Data::Project& project) { project.loans.append(added); }) ? added.id : -1;
}

bool ProjectController::removeLoan(int id)
{
    return loan(id) != nullptr && apply(true, [id](Data::Project& project) {
        project.loans.removeIf([id](const ProjectLoan& candidate) { return candidate.id == id; });
    });
}

bool ProjectController::setLoanName(int id, const QString& name)
{
    const QString clean = ProjectSheet::cleanName(name);
    if (loan(id) == nullptr || clean.isEmpty() || isNameTaken(clean, id)) {
        return false;
    }
    return apply(false, [id, &clean](Data::Project& project) { renameEntry(project, project.loans, id, clean); });
}

bool ProjectController::setLoanField(int id, const QString& field, const QString& text)
{
    const auto& fields = loanFields();
    const auto found = std::find_if(fields.cbegin(), fields.cend(), [&field](const LoanFieldEntry& entry) { return field == QLatin1String(entry.key); });
    const ProjectLoan* current = loan(id);
    if (found == fields.cend() || current == nullptr || found->unknown == current->unknown) {
        return false;
    }
    return apply(false, [id, found, &text](Data::Project& project) {
        for (ProjectLoan& entry : project.loans) {
            if (entry.id == id) {
                const QString typed = text.trimmed();
                entry.*(found->text) = found->unit == ProjectUnit::Percent ? withPercent(typed) : typed;
            }
        }
    });
}

bool ProjectController::setLoanUnknown(int id, int unknown)
{
    const ProjectLoan* current = loan(id);
    if (current == nullptr || unknown < 0 || unknown > static_cast<int>(LoanUnknown::Amount)) {
        return false;
    }
    const ProjectSheet::LoanValue solved = sheet().loan(id);
    return apply(false, [id, unknown, &solved](Data::Project& project) {
        for (ProjectLoan& entry : project.loans) {
            if (entry.id != id || entry.unknown == static_cast<LoanUnknown>(unknown)) {
                continue;
            }
            for (const LoanFieldEntry& field : loanFields()) {
                if (solved.ok() && field.unknown == entry.unknown) {
                    const double value = solvedField(solved.loan, entry.unknown);
                    const QLocale french(QLocale::French);
                    entry.*(field.text) = field.unit == ProjectUnit::Percent
                        ? french.toString(value * kPercent, 'f', 3) + QStringLiteral(" %")
                        : (field.unit == ProjectUnit::Months ? QString::number(value) : french.toString(value, 'f', 2));
                }
            }
            entry.unknown = static_cast<LoanUnknown>(unknown);
        }
    });
}

bool ProjectController::setLoanEnd(int id, int year, int month)
{
    const QDate date = year > 0 ? QDate(year, month, 1) : QDate();
    if (loan(id) == nullptr || (year > 0 && !date.isValid())) {
        return false;
    }
    return apply(false, [id, &date](Data::Project& project) {
        for (ProjectLoan& entry : project.loans) {
            if (entry.id == id) {
                entry.latestEnd = date;
            }
        }
    });
}

// ── The accounts ─────────────────────────────────────────────────────────────

bool ProjectController::setAccountUsed(int accountId, bool used)
{
    const ProjectContext::Account* account = m_context.account(accountId);
    if (account == nullptr) {
        return false;
    }
    return apply(true, [account, used](Data::Project& project) {
        const auto same = [account](const Data::ProjectAccount& entry) { return entry.accountId == account->id; };
        if (!used) {
            project.accounts.removeIf(same);
        } else if (std::none_of(project.accounts.cbegin(), project.accounts.cend(), same)) {
            project.accounts.append({account->id, 0, std::clamp(account->percent, 0.0, Data::kMaxProjectPercent),
                                     Money::toCents(account->usualMonthly)});
        }
    });
}

bool ProjectController::setAccountField(int accountId, const QString& field, const QString& text)
{
    const std::optional<double> value = text.trimmed().isEmpty() ? std::optional(0.0) : typedNumber(text);
    if (!value || *value < 0 || !Money::isValid(*value)
        || (field == QLatin1String("percent") && *value > Data::kMaxProjectPercent)) {
        return false;
    }
    return apply(false, [accountId, &field, &value](Data::Project& project) {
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

QVariantList ProjectController::costGroups() const
{
    const bool two = hasStep2();
    QVariantList groups;
    for (int step = 1; step <= (two ? 2 : 1); ++step) {
        QVariantList ids;
        for (const ProjectLine& entry : m_project.lines) {
            if (entry.section == ProjectSection::Cost && entry.step == step) {
                ids.append(entry.id);
            }
        }
        groups.append(QVariantMap{
            {"step", step},
            {"title", !two ? tr("Cost of the project") : (step == 1 ? tr("First purchase") : tr("Second purchase"))},
            {"ids", ids},
        });
    }
    return groups;
}

QVariantList ProjectController::otherGroups() const
{
    struct Group {
        ProjectSection section;
        int step;
        QString title;
        QString hint;
        bool always;
    };
    const bool two = hasStep2();
    const std::array<Group, 5> groups = {{
        {ProjectSection::Assumption, 1, tr("Assumptions"), tr("what you suppose, in no total"), true},
        {ProjectSection::Result, 1, tr("Other calculations"), tr("results, in no total"), true},
        {ProjectSection::Funding, two ? 2 : 1, two ? tr("Funding of the second purchase") : tr("Other funding"),
         tr("what pays with no loan and no savings"), true},
        {ProjectSection::Buy, 1, tr("Cost of buying"), tr("what you do not get back"), false},
        {ProjectSection::Rent, 1, tr("Cost of renting"), QString(), false},
    }};
    QVariantList result;
    for (const Group& group : groups) {
        QVariantList ids;
        for (const ProjectLine& entry : m_project.lines) {
            // A line of funding of another step still shows.
            if (entry.section == group.section && (entry.step == group.step || group.section == ProjectSection::Funding)) {
                ids.append(entry.id);
            }
        }
        if (group.always || !ids.isEmpty()) {
            result.append(QVariantMap{{"section", static_cast<int>(group.section)}, {"step", group.step},
                                      {"title", group.title}, {"hint", group.hint}, {"ids", ids}});
        }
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
            {"error", value.error},
            {"fixed", entry.holding},
        });
    }
    return result;
}

QVariantMap ProjectController::costTotals() const
{
    QVariantMap result;
    for (int step = 1; step <= 2; ++step) {
        const ProjectSheet::Value total = sheet().total(ProjectSection::Cost, step);
        result.insert(key(step), total.ok() ? money(total.number) : tr("To correct"));
    }
    return result;
}

QDate ProjectController::loanStart(const ProjectLoan& loan) const
{
    return m_project.date.addMonths((loan.step > 1 ? holdingMonths() : 0) + 1);
}

QVariantList ProjectController::loanNotes(const ProjectLoan& loan, const ProjectSheet::LoanValue& value) const
{
    if (!value.ok()) {
        return {note(-1, value.error)};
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
    const QDate end = loanStart(loan).addMonths(solved.months - 1);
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
        {"forStep", loan.step > 1 ? tr("for the second purchase") : QString()},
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
                hint = tr("%1, calculated").arg(duration(value.loan.months)); // "80 months" is hard to picture
            }
            hints.insert(name, hint);
            continue;
        }
        const QString text = loan.*(field.text);
        row.insert(name, text);
        const ProjectSheet::Value cell = sheet().cell(loan.id, text);
        if (!cell.ok()) {
            errors.insert(name, cell.error);
        } else if (text.isEmpty()) {
            hints.insert(name, field.text == &ProjectLoan::maxPayment ? tr("no maximum") : tr("to fill"));
        } else if (field.unit == ProjectUnit::Months) {
            hints.insert(name, duration(static_cast<int>(std::lround(std::clamp(cell.number, 0.0, static_cast<double>(LoanCalc::kMaxMonths))))));
        } else if (!ProjectSheet::isPlainNumber(text)) {
            hints.insert(name, QStringLiteral("= %1").arg(valueText(cell.number, field.unit)));
        }
    }
    row.insert(QStringLiteral("hints"), hints);
    row.insert(QStringLiteral("errors"), errors);
    if (value.ok()) {
        row.insert(QStringLiteral("results"), QVariantList{
            pair(tr("Monthly payment"), Fmt::money(value.loan.payment)),
            pair(tr("Interest"), money(value.loan.totalInterest)),
            pair(tr("Insurance"), money(value.loan.totalInsurance)),
            pair(tr("Total cost"), money(value.cost)),
            pair(tr("Last payment"), ProjectText::month(loanStart(loan).addMonths(value.loan.months - 1))),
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
    const ProjectSheet::Value costs = sheet().total(ProjectSection::Cost);
    figure(Figure::TotalCosts, costs.ok() ? money(costs.number) : QStringLiteral("—"));
    figure(Figure::SavingsAtDate, money(m_case->savingsAt(m_case->months())));
    figure(Figure::SavingsToday, money(m_case->savingsAt(0)));
    for (const ProjectLoan& entry : m_project.loans) {
        const QString name = QStringLiteral("%1.%2").arg(entry.name, ProjectSheet::nameOf(ProjectSheet::LoanField::Payment));
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        add(QStringLiteral("%1 · %2").arg(name, value.ok() ? money(value.loan.payment) : QStringLiteral("—")), QStringLiteral("[%1]").arg(name));
    }
    figure(Figure::MonthlyIncome, money(m_case->monthlyIncome()));
    figure(Figure::MonthlySpending, money(m_context.monthlySpending));
    figure(Figure::NetWorth, money(m_context.netWorth));
    for (const ProjectContext::Account& account : m_context.accounts) {
        add(QStringLiteral("%1 · %2").arg(account.name, money(account.balance)),
            QStringLiteral("[@%1]").arg(ProjectSheet::cleanName(account.name)));
    }
    for (const Function function : {Function::Min, Function::Max, Function::If, Function::Round, Function::Growth}) {
        const QString name = ProjectSheet::nameOf(function);
        add(name + QStringLiteral("(…)"), name + QLatin1Char('('));
    }
    return result;
}

QVariantMap ProjectController::priceTable() const
{
    const auto price = std::find_if(m_project.lines.cbegin(), m_project.lines.cend(), [](const ProjectLine& entry) {
        return entry.section == ProjectSection::Cost && entry.step == 1;
    });
    if (price == m_project.lines.cend()) {
        return {};
    }
    const ProjectSheet::Value base = sheet().line(price->id);
    if (!base.ok() || base.number <= 0) {
        return {};
    }
    const bool withLoan = !m_project.loans.isEmpty();
    QStringList header{tr("Amount"), tr("Other costs"), tr("Total")};
    if (withLoan) {
        header.append(tr("Monthly payment"));
    }
    QVariantList rows;
    ProjectCase other(m_project, m_context);
    for (const int share : {80, 90, 100, 110, 120}) {
        const double amount = base.number * share / kPercent;
        other.sheet().setOverride(price->id, amount);
        const ProjectSheet::Value total = other.sheet().total(ProjectSection::Cost);
        QStringList cells{money(amount), total.ok() ? money(total.number - amount) : QStringLiteral("—"),
                          total.ok() ? money(total.number) : QStringLiteral("—")};
        if (withLoan) {
            const ProjectSheet::LoanValue loan = other.sheet().loan(m_project.loans.first().id);
            cells.append(loan.ok() ? money(loan.loan.payment) : QStringLiteral("—"));
        }
        rows.append(QVariantMap{{"current", share == 100}, {"cells", cells}});
    }
    return {{"title", tr("And if \"%1\" changed?").arg(price->name)}, {"header", header}, {"rows", rows}};
}

QVariantMap ProjectController::dateTable() const
{
    if (m_project.loans.isEmpty()) {
        return {};
    }
    const int loanId = m_project.loans.first().id;
    const int current = m_case->months();
    ProjectCase other(m_project, m_context);
    QVariantList rows;
    double first = 0;
    bool same = true;
    for (const int shift : {-12, 0, 12, 24, 36}) {
        const int months = current + shift;
        if ((shift < 0 && months <= 0) || months > ProjectCase::kMaxMonths) {
            continue;
        }
        other.setMonths(months);
        const ProjectSheet::LoanValue loan = other.sheet().loan(loanId);
        const auto cell = [&loan](double value) { return loan.ok() ? money(value) : QStringLiteral("—"); };
        if (rows.isEmpty()) {
            first = loan.loan.amount;
        }
        same = same && std::abs(loan.loan.amount - first) < kHalfUnit;
        rows.append(QVariantMap{
            {"current", shift == 0},
            {"months", months},
            {"cells", QStringList{QLocale().toString(dateOf(months), QStringLiteral("MMM yyyy")), money(other.savingsAt(months)), cell(loan.loan.amount),
                                  cell(loan.loan.payment), cell(loan.cost)}},
        });
    }
    const QString note = usedAccounts().isEmpty()
        ? tr("The loan does not follow the date while no account pays for the project.")
        : same && rows.size() > 1
        ? tr("The loan does not follow the date: its amount does not use the savings. Put [#%1] in the line of your own money to link them.")
              .arg(ProjectSheet::nameOf(ProjectSheet::Figure::SavingsAtDate))
        : tr("Click a date to choose it. The prices of the project stay the same.");
    return {{"title", QString()},
            {"header", QStringList{tr("Purchase"), tr("Savings"), tr("Loan"), tr("Monthly payment"), tr("Cost of the loan")}},
            {"rows", rows},
            {"note", note}};
}

QVariantMap ProjectController::savings() const
{
    const int months = m_case->months();
    const double total = m_case->savingsAt(months);
    const double paid = m_case->monthlyPayments() * months;
    QVariantList notes;
    if (usedAccounts().isEmpty()) {
        notes.append(note(0, tr("No account pays for this project yet. Choose the accounts on the Home page of the project.")));
    } else {
        ProjectCase flat(m_project, m_context, false);
        QString text = tr("A return is never guaranteed. With no return, you would have %1.").arg(money(flat.savingsAt(months)));
        if (!m_project.loans.isEmpty()) {
            const int id = m_project.loans.first().id;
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
                 pair(tr("Estimated gains"), money(total - m_case->savingsAt(0) - paid)),
             }},
            {"notes", notes}};
}

// ── Home ─────────────────────────────────────────────────────────────────────

QVariantList ProjectController::kpis() const
{
    const auto figure = [](const QString& label, const QString& value, const QString& sub) {
        return QVariantMap{{"label", label}, {"value", value}, {"sub", sub}, {"tone", 0}};
    };
    const bool two = hasStep2();
    const QString wrong = tr("To correct");
    const auto total = [this, &wrong](int step) {
        const ProjectSheet::Value value = sheet().total(ProjectSection::Cost, step);
        return value.ok() ? money(value.number) : wrong;
    };
    qsizetype count = 0;
    for (const ProjectLine& entry : m_project.lines) {
        count += entry.section == ProjectSection::Cost ? 1 : 0;
    }
    QVariantList result{figure(two ? tr("Cost of the first purchase") : tr("Total cost"), total(1),
                               two ? tr("then %1 for the second one").arg(total(2))
                                   : (count == 1 ? tr("1 line") : tr("%1 lines").arg(count)))};
    if (!m_project.loans.isEmpty()) {
        const ProjectSheet::LoanValue first = sheet().loan(m_project.loans.first().id);
        const bool more = m_project.loans.size() > 1;
        const ProjectSheet::LoanValue second = more ? sheet().loan(m_project.loans.at(1).id) : ProjectSheet::LoanValue{};
        const auto text = [&wrong](const ProjectSheet::LoanValue& loan, double value) { return loan.ok() ? money(value) : wrong; };
        result.append(figure(tr("To borrow"), text(first, first.loan.amount),
                             more ? tr("then %1").arg(text(second, second.loan.amount))
                                  : (first.ok() ? tr("for %1").arg(duration(first.loan.months)) : QString())));
        result.append(figure(tr("Monthly payment"), text(first, first.loan.payment),
                             more ? tr("then %1").arg(text(second, second.loan.payment)) : tr("with the insurance")));
        result.append(figure(tr("Cost of the loan"), text(first, first.cost),
                             more ? tr("if loan 1 goes to its end") : tr("interest, insurance and fees")));
    }
    result.append(figure(tr("Savings at the date"), money(m_case->savingsAt(m_case->months())), tr("in %1").arg(dateText())));
    return result;
}

QVariantMap ProjectController::progress() const
{
    const double have = m_case->savingsAt(m_case->months());
    const ProjectSheet::Value cost = sheet().total(ProjectSection::Cost);
    const double share = cost.ok() && cost.number > 0 ? std::clamp(have / cost.number, 0.0, 1.0) : 0.0;
    return {{"share", share},
            {"text", tr("%1 today and %2 a month: %3 in %4, or %5 % of the cost.")
                         .arg(money(m_case->savingsAt(0)), money(m_case->monthlyPayments()), money(have), dateText())
                         .arg(std::lround(share * kPercent))}};
}

QString ProjectController::availableText() const { return money(m_case->savingsAt(0)); }

QVariantList ProjectController::alerts() const
{
    QVariantList result;
    if (m_project.date < dateOf(0)) {
        result.append(note(-1, tr("The date of the purchase is past. Choose another one.")));
    }
    const auto wrong = std::count_if(m_project.lines.cbegin(), m_project.lines.cend(),
                                     [this](const ProjectLine& entry) { return !sheet().line(entry.id).ok(); });
    if (wrong > 0) {
        result.append(note(-1, wrong == 1 ? tr("1 line to correct in Calculations.") : tr("%1 lines to correct in Calculations.").arg(wrong)));
    }
    const ProjectSheet::Value needed = sheet().ownMoney();
    if (usedAccounts().isEmpty()) {
        result.append(note(0, tr("No account pays for this project yet. Check the ones to use.")));
    } else if (needed.ok()) {
        const double gap = needed.number - m_case->savingsAt(m_case->months());
        if (gap > 1) {
            const std::optional<int> ready = m_case->readyMonth();
            QString text = ready ? tr("%1 will be missing at this date. You have it in %2.").arg(money(gap), ProjectText::month(dateOf(*ready)))
                                 : tr("%1 will be missing at this date.").arg(money(gap));
            if (m_project.loans.isEmpty()) {
                text += QLatin1Char(' ') + tr("A loan can pay the difference.");
            }
            result.append(note(-1, text));
        } else {
            result.append(note(1, m_project.loans.isEmpty() ? tr("Your savings pay for all of the project at this date.")
                                                            : tr("Your savings and the loan pay for all of the project at this date.")));
        }
    }
    for (const ProjectLoan& entry : m_project.loans) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        const ProjectSheet::Value maximum = sheet().cell(entry.id, entry.maxPayment);
        if (!value.ok()) {
            result.append(note(-1, tr("%1: %2").arg(entry.name, value.error)));
        } else if (maximum.ok() && maximum.number > 0) {
            const bool over = value.loan.payment > maximum.number + kHalfCent;
            result.append(over ? note(-1, tr("%1: %2 a month, %3 above your maximum.")
                                              .arg(entry.name, money(value.loan.payment), money(value.loan.payment - maximum.number)))
                               : note(1, tr("%1: %2 a month, under your maximum of %3.")
                                             .arg(entry.name, money(value.loan.payment), money(maximum.number))));
        }
    }
    if (const QString verdict = comparison().value(QStringLiteral("verdict")).toString(); !verdict.isEmpty()) {
        result.append(note(0, verdict));
    }
    return result;
}

QVariantList ProjectController::calendar() const
{
    QVector<std::pair<QDate, QString>> steps{{dateOf(0), tr("%1 available for the project").arg(availableText())}};
    const std::optional<int> ready = m_case->readyMonth();
    if (ready && *ready > 0 && *ready != m_case->months()) {
        steps.append({dateOf(*ready), tr("You have the savings that the project needs")});
    }
    steps.append({m_project.date, tr("Purchase")});
    const bool resale = holdingLine() != nullptr && hasStep2();
    if (resale) {
        steps.append({m_project.date.addMonths(holdingMonths()), tr("Resale, then second purchase")});
    }
    for (const ProjectLoan& entry : m_project.loans) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        // The resale pays the first loan back.
        if (value.ok() && value.loan.amount > 0 && !(resale && entry.step == 1)) {
            steps.append({loanStart(entry).addMonths(value.loan.months - 1), tr("End of \"%1\"").arg(entry.name)});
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
    const ProjectSheet::Value cost = sheet().total(ProjectSection::Cost);
    const ProjectSheet::Value funding = sheet().total(ProjectSection::Funding);
    const ProjectSheet::Value own = sheet().ownMoney();
    if (!cost.ok() || !funding.ok() || !own.ok()) {
        return {};
    }
    QVector<std::pair<QString, double>> uses;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::Cost && entry.step == 1) {
            uses.append({entry.name, sheet().line(entry.id).number});
        }
    }
    QVector<std::pair<QString, double>> sources{{tr("Savings"), own.number}};
    QVariantList credits;
    double fees = 0;
    QString headline = tr("%1: %2.").arg(m_project.name, money(cost.number));
    for (const ProjectLoan& entry : m_project.loans) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        if (!value.ok()) {
            return {};
        }
        if (entry.step == 1) {
            sources.append({entry.name, value.loan.amount});
            fees += value.fees;
        }
        if (credits.isEmpty()) {
            headline = tr("%1: %2, with a loan of %3 at %4 a month.")
                           .arg(m_project.name, money(cost.number), money(value.loan.amount), money(value.loan.payment));
        }
        credits.append(QVariantMap{
            {"title", tr("%1, %2 at %3").arg(entry.name, duration(value.loan.months), percent(value.loan.rate))},
            {"parts", partsOf({{tr("Interest"), value.loan.totalInterest}, {tr("Insurance"), value.loan.totalInsurance}, {tr("Fees"), value.fees}}, false)},
        });
    }
    sources.append({tr("Other funding"), funding.number});

    QStringList plan;
    for (const Data::ProjectAccount& entry : m_project.accounts) {
        if (const ProjectContext::Account* account = m_context.account(entry.accountId)) {
            plan.append(QStringLiteral("%1 %2").arg(account->name, money(m_case->accountAt(entry.accountId, m_case->months()))));
        }
    }
    QString sourceNote = plan.isEmpty() ? tr("No account is chosen.") : tr("Expected savings: %1.").arg(plan.join(QStringLiteral(", ")));
    if (fees > kHalfCent) {
        sourceNote += QLatin1Char(' ') + tr("The %1 of loan fees are included.").arg(money(fees));
    }
    QVariantList results;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::Result) {
            const ProjectSheet::Value value = sheet().line(entry.id);
            results.append(pair(entry.name, value.ok() ? valueText(value.number, entry.unit) : tr("error")));
        }
    }
    return {{"headline", headline},
            {"uses", partsOf(uses, true)},
            {"sources", partsOf(sources, false)},
            {"sourceNote", sourceNote},
            {"credits", credits},
            {"figures", results}};
}

QVariantMap ProjectController::comparison() const
{
    const ProjectLine* holding = holdingLine();
    const auto has = [this](ProjectSection section) {
        return std::any_of(m_project.lines.cbegin(), m_project.lines.cend(), [section](const ProjectLine& entry) { return entry.section == section; });
    };
    if (holding == nullptr || !has(ProjectSection::Buy) || !has(ProjectSection::Rent)) {
        return {};
    }
    const ProjectSheet::Value buy = sheet().total(ProjectSection::Buy);
    const ProjectSheet::Value rent = sheet().total(ProjectSection::Rent);
    if (!buy.ok() || !rent.ok()) {
        return {{"error", buy.ok() ? rent.error : buy.error}};
    }
    QVector<std::pair<QString, double>> parts;
    double positive = 0;
    for (const ProjectLine& entry : m_project.lines) {
        if (entry.section == ProjectSection::Buy) {
            const double value = sheet().line(entry.id).number;
            parts.append({entry.name, value});
            positive += std::max(0.0, value);
        }
    }
    std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.second > b.second; });

    std::optional<int> breakEven;
    ProjectCase other(m_project, m_context);
    for (int months = 1; months <= kBreakEvenMonths && !breakEven; ++months) {
        other.sheet().setOverride(holding->id, months);
        const ProjectSheet::Value a = other.sheet().total(ProjectSection::Buy);
        const ProjectSheet::Value b = other.sheet().total(ProjectSection::Rent);
        if (a.ok() && b.ok() && a.number <= b.number) {
            breakEven = months;
        }
    }

    const int months = holdingMonths();
    const double gap = buy.number - rent.number;
    const QString verdict = gap > 0 ? tr("Over %1, buying and selling costs %2 more than renting.").arg(duration(months), money(gap))
                                    : tr("Over %1, buying and selling costs %2 less than renting.").arg(duration(months), money(-gap));
    QString detail;
    if (positive > 0) {
        detail = tr("The largest part is \"%1\": %2 % of the cost of buying.")
                     .arg(parts.first().first).arg(std::lround(parts.first().second / positive * kPercent)) + QLatin1Char(' ');
    }
    detail += breakEven ? tr("Buying becomes cheaper from %1.").arg(duration(*breakEven))
                        : tr("Renting stays cheaper, even after 15 years.");

    const double most = std::max({buy.number, rent.number, 1.0});
    const auto bar = [most](const QString& label, double value, const QString& kind) {
        return QVariantMap{{"label", label}, {"share", std::clamp(value / most, 0.0, 1.0)}, {"text", money(value)}, {"kind", kind}};
    };
    QVariantList bars{bar(tr("Buy, then sell"), buy.number, QStringLiteral("buy"))};
    for (const auto& [label, value] : std::as_const(parts)) {
        if (std::abs(value) >= kHalfUnit) {
            bars.append(bar(label, value, QStringLiteral("part")));
        }
    }
    bars.append(bar(tr("Rent"), rent.number, QStringLiteral("rent")));
    return {{"verdict", verdict}, {"detail", detail}, {"months", months}, {"monthsText", duration(months)}, {"bars", bars}};
}

// ── The charts ───────────────────────────────────────────────────────────────

QVariantMap ProjectController::savingsChart() const
{
    constexpr int kAfter = 24; // months after the purchase
    constexpr int kMaxPoints = 60;
    const QVariantList used = usedAccounts();
    if (used.isEmpty()) {
        return {};
    }
    const int months = m_case->months();
    const int end = std::min(months + kAfter, ProjectCase::kMaxMonths);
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
        const qsizetype last = layer == kColors - 1 ? used.size() - 1 : layer;
        QVariantList points;
        QVariantList own;
        for (qsizetype i = 0; i < at.size(); ++i) {
            double value = 0;
            for (qsizetype index = layer; index <= last; ++index) {
                value += m_case->accountAt(used.at(index).toInt(), at.at(i));
            }
            under[i] += value;
            own.append(value);
            points.append(QVariantMap{{"x", msOf(dateOf(at.at(i)))}, {"y", under.at(i)}});
        }
        layers.append(QVariantMap{
            {"name", last > layer ? tr("Others") : m_context.account(used.at(layer).toInt())->name}, {"own", own}, {"points", points}});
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
    const bool resale = holdingLine() != nullptr && hasStep2();
    for (const ProjectLoan& entry : m_project.loans) {
        const ProjectSheet::LoanValue value = sheet().loan(entry.id);
        if (!value.ok() || value.loan.amount <= 0) {
            continue;
        }
        const QDate start = loanStart(entry).addMonths(-1);
        // The resale pays the first loan back.
        const int end = resale && entry.step == 1 ? std::min(holdingMonths(), value.loan.months) : value.loan.months;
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
    const ProjectLine* holding = holdingLine();
    if (holding == nullptr) {
        return {};
    }
    QVariantList buy;
    QVariantList rent;
    double most = 1;
    ProjectCase other(m_project, m_context);
    for (int months = kMinHolding; months <= kMaxHolding; months += kStep) {
        other.sheet().setOverride(holding->id, months);
        const ProjectSheet::Value a = other.sheet().total(ProjectSection::Buy);
        const ProjectSheet::Value b = other.sheet().total(ProjectSection::Rent);
        if (!a.ok() || !b.ok()) {
            return {};
        }
        const double years = static_cast<double>(months) / kMonthsPerYear;
        buy.append(QVariantMap{{"x", years}, {"y", std::max(0.0, a.number)}});
        rent.append(QVariantMap{{"x", years}, {"y", std::max(0.0, b.number)}});
        most = std::max({most, a.number, b.number});
    }
    return {{"buy", buy}, {"rent", rent}, {"max", most * kHeadroom}};
}
