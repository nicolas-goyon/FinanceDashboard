#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H

#include "ProjectCase.h"
#include "models/Project.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

#include <functional>
#include <optional>

// ── ProjectController ─────────────────────────────────────────────────────────
//
// Backs the pages of one project: Home, Calculations, Presentation, Script and
// Resources. Each change is a change of the script (calc/ProjectScript.h). It is
// saved at once, and undo() takes it back.
//
// The lists of ids (eventGroups, otherGroups, loanIds, usedAccounts) change with
// layoutChanged only: a new value does not make the fields again, so the field that
// has the focus keeps it. The rows read their texts from the maps lines, loans,
// events and accounts, by id. A QML key is a text: lines["12"]. The id of a line or
// of a loan is its line in the script. The key of an event is its step.
class ProjectController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int projectId READ projectId WRITE setProjectId NOTIFY layoutChanged)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // "2 purchases, 1 sale"
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    // The first purchase of the script.
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    Q_PROPERTY(QString script READ script NOTIFY changed)
    // { text, note, custom (typed by the user) }
    Q_PROPERTY(QVariantMap income READ income NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // Why the last change was not saved, or empty.
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // [{ label, value, sub }]
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)

    // The situations of the script. The one that shows gives all of the figures.
    Q_PROPERTY(QStringList situationNames READ situationNames NOTIFY changed)
    Q_PROPERTY(int shownSituation READ shownSituation WRITE setShownSituation NOTIFY changed)

    // ── Calculations ──────────────────────────────────────────────────────────
    // The purchases and the sales, in the order of the script:
    // [{ step, sale, loanIds, sections: [{ section, step, part, title, ids }] }]. `part`: the
    // id of a period of the timeline, or 0
    Q_PROPERTY(QVariantList eventGroups READ eventGroups NOTIFY layoutChanged)
    // The steps of the events, in the order of their dates.
    Q_PROPERTY(QVariantList eventOrder READ eventOrder NOTIFY changed)
    // The lines of no event: [{ section, step (0), part (also a graph), title, hint, ids }]
    Q_PROPERTY(QVariantList otherGroups READ otherGroups NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList loanIds READ loanIds NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList accountIds READ accountIds NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList usedAccounts READ usedAccounts NOTIFY layoutChanged)
    // id → { name, formula, plain (a number typed by the user), unit, value, share,
    // note (the comment of the script), error }
    Q_PROPERTY(QVariantMap lines READ lines NOTIFY changed)
    // step → { name, sale, skipped (not in the situation), month (text), year, monthNumber, after (a text, or empty:
    // the date is fixed), delay (formula), total, canSell, figures: [{ label, value }],
    // notes: [{ tone, text }] }
    Q_PROPERTY(QVariantMap events READ events NOTIFY changed)
    // id → { name, forStep, unknown, amount, …, maxPayment (texts), hints and
    // errors (by field), endYear, endMonth, results: [{ label, value }],
    // notes: [{ tone, text }] }
    Q_PROPERTY(QVariantMap loans READ loans NOTIFY changed)
    // id → { name, balance, used, keep, percent, monthly, free, atDate, alsoIn, color }
    Q_PROPERTY(QVariantMap accounts READ accounts NOTIFY changed)
    // What a formula can use: [{ label, text }]
    Q_PROPERTY(QVariantList references READ references NOTIFY changed)
    // Another price: { title, header: [text], rows: [{ current, cells: [text] }] }
    Q_PROPERTY(QVariantMap priceTable READ priceTable NOTIFY changed)
    // Another date for a purchase: the same, with its `step` and a `note`, and each
    // row with its `months` from today.
    Q_PROPERTY(QVariantMap dateTable READ dateTable NOTIFY changed)
    // { results: [{ label, value }], notes: [{ tone, text }] }
    Q_PROPERTY(QVariantMap savings READ savings NOTIFY changed)

    // ── Home ──────────────────────────────────────────────────────────────────
    // { share (0 to 1), text }, [{ tone (1, 0, -1), text }], [{ date, text }]
    Q_PROPERTY(QVariantMap progress READ progress NOTIFY changed)
    Q_PROPERTY(QVariantList alerts READ alerts NOTIFY changed)
    Q_PROPERTY(QVariantList calendar READ calendar NOTIFY changed)
    Q_PROPERTY(QString availableText READ availableText NOTIFY changed)

    // ── Presentation ──────────────────────────────────────────────────────────
    // Empty when a line has an error: { headline, uses, sources, sourceNote,
    // credits: [{ title, parts }], figures: [{ label, value }] }. A part is
    // { label, value, text, color }.
    Q_PROPERTY(QVariantMap presentation READ presentation NOTIFY changed)
    // Buying against renting, or empty: { verdict, detail, months, monthsText,
    // other (the name of the other solution), bars: [{ label, share, text, kind }] } or { error }
    Q_PROPERTY(QVariantMap comparison READ comparison NOTIFY changed)

    // The outlook, or empty: { title, error, verdict, notes: [{ tone, text }],
    // header: [text], rows: [{ current (the best), cells: [text] }] }
    Q_PROPERTY(QVariantMap situations READ situations NOTIFY changed)
    // The money of a month between the purchases, in the situation that shows, or empty:
    // { title, header: [text], rows: [{ current, cells: [text] }], note }
    Q_PROPERTY(QVariantMap phases READ phases NOTIFY changed)
    // The graphs of the script: [{ id, name, isBars, error, bars: [{ label, share (0 to 1),
    // negative, text, note }] }]. graphChart() has the curves.
    Q_PROPERTY(QVariantList graphs READ graphs NOTIFY changed)

    // ── Resources (ProjectResources.h) ────────────────────────────────────────
    // [{ id, title, topics: [{ title, links: [{ title, source, host, text, url }] }] }]
    Q_PROPERTY(QVariantList resources READ resources NOTIFY changed)
    // The id of the subject to show first.
    Q_PROPERTY(QString resourceSubject READ resourceSubject NOTIFY changed)
    Q_PROPERTY(QString resourcesCheckedOn READ resourcesCheckedOn NOTIFY changed)

public:
    // The colours of a list of parts. The last one is for the rest.
    static constexpr int kColors = 5;
    static constexpr int kCurves = 6; // of a chart of the outlook
    static constexpr int kMinHolding = 6;
    static constexpr int kMaxHolding = 120;

    explicit ProjectController(QObject* parent = nullptr);
    ~ProjectController() override;
    ProjectController(const ProjectController&) = delete;
    ProjectController& operator=(const ProjectController&) = delete;
    ProjectController(ProjectController&&) = delete;
    ProjectController& operator=(ProjectController&&) = delete;

    [[nodiscard]] int projectId() const { return m_project.id; }
    void setProjectId(int id);
    [[nodiscard]] QString name() const { return m_project.name; }
    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString script() const { return m_project.script; }
    [[nodiscard]] QString dateText() const;
    [[nodiscard]] QVariantMap income() const;
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QVariantList kpis() const;

    [[nodiscard]] QVariantList eventGroups() const;
    [[nodiscard]] QVariantList eventOrder() const;
    [[nodiscard]] QVariantList otherGroups() const;
    [[nodiscard]] QVariantList loanIds() const;
    [[nodiscard]] QVariantList accountIds() const;
    [[nodiscard]] QVariantList usedAccounts() const;
    [[nodiscard]] QVariantMap lines() const;
    [[nodiscard]] QVariantMap events() const;
    [[nodiscard]] QVariantMap loans() const;
    [[nodiscard]] QVariantMap accounts() const;
    [[nodiscard]] QVariantList references() const;
    [[nodiscard]] QVariantMap priceTable() const;
    [[nodiscard]] QVariantMap dateTable() const;
    [[nodiscard]] QVariantMap savings() const;
    [[nodiscard]] QVariantMap progress() const;
    [[nodiscard]] QVariantList alerts() const;
    [[nodiscard]] QVariantList calendar() const;
    [[nodiscard]] QString availableText() const;
    [[nodiscard]] QVariantMap presentation() const;
    [[nodiscard]] QVariantMap comparison() const;
    [[nodiscard]] QVariantMap situations() const;
    [[nodiscard]] QVariantMap phases() const;
    [[nodiscard]] QVariantList graphs() const;
    [[nodiscard]] QStringList situationNames() const;
    [[nodiscard]] int shownSituation() const { return m_situation; }
    void setShownSituation(int index);
    [[nodiscard]] QVariantList resources() const;
    [[nodiscard]] QString resourceSubject() const;
    [[nodiscard]] QString resourcesCheckedOn() const;

    // Reads the project and the accounts again.
    Q_INVOKABLE void reload();
    // Opens a page of `resources` in the browser, and no other address.
    Q_INVOKABLE void openResource(const QString& url) const;
    Q_INVOKABLE void undo();

    // A setter returns false, and changes nothing, for a value that it refuses.
    Q_INVOKABLE bool setName(const QString& name);
    // `writing`: the user still types. The dates stay as they are, and undo() takes
    // back all of the text typed.
    Q_INVOKABLE bool setScript(const QString& script, bool writing);
    // The monthly income of this project. An empty text: the one of the app again.
    Q_INVOKABLE bool setIncome(const QString& text);

    // Each one gives the step, or -1. A sale starts at the price of its purchase.
    Q_INVOKABLE int addPurchase();
    Q_INVOKABLE int addSale(int step);
    Q_INVOKABLE bool removeEvent(int step); // a purchase goes away with its sale
    Q_INVOKABLE bool setEventName(int step, const QString& name); // also in the formulas
    Q_INVOKABLE bool setEventDate(int step, int year, int month);
    Q_INVOKABLE bool setEventMonths(int step, int monthsFromToday);
    Q_INVOKABLE bool setEventDelay(int step, const QString& delay);

    // `section` as in eventGroups and otherGroups. The id of the new line.
    Q_INVOKABLE int addLine(int section, int step);
    Q_INVOKABLE int addLineTo(int part);
    Q_INVOKABLE bool removeLine(int id);
    Q_INVOKABLE bool setLineName(int id, const QString& name); // also in the formulas
    Q_INVOKABLE bool setLineFormula(int id, const QString& formula);
    Q_INVOKABLE bool setLineUnit(int id, int unit);
    // The months before the resale, while a slider moves.
    Q_INVOKABLE void setHolding(int months);

    Q_INVOKABLE int addLoan(int step);
    Q_INVOKABLE bool removeLoan(int id);
    Q_INVOKABLE bool setLoanName(int id, const QString& name);
    // `field`: a key of the texts of `loans`.
    Q_INVOKABLE bool setLoanField(int id, const QString& field, const QString& text);
    // What the app finds: 0 payment, 1 duration, 2 rate, 3 amount. The field that it
    // found before keeps its value.
    Q_INVOKABLE bool setLoanUnknown(int id, int unknown);
    Q_INVOKABLE bool setLoanEnd(int id, int year, int month); // year 0: no limit

    Q_INVOKABLE bool setAccountUsed(int accountId, bool used);
    // `field`: "keep", "percent" or "monthly".
    Q_INVOKABLE bool setAccountField(int accountId, const QString& field, const QString& text);

    // ── The charts ────────────────────────────────────────────────────────────
    // The savings, one layer for each of kColors: { layers: [{ name, own: [amount],
    // points: [{ x (time), y (with the layers under it) }] }], max, markerX, markerY }
    Q_INVOKABLE [[nodiscard]] QVariantMap savingsChart() const;
    // What is left to pay back: { loans: [{ name, points: [{ x (time), y }] }], max }
    Q_INVOKABLE [[nodiscard]] QVariantMap debtChart() const;
    // Buying and renting for each duration: { buy: [{ x (years), y }], rent, max }
    Q_INVOKABLE [[nodiscard]] QVariantMap comparisonChart() const;
    // The net worth in the first kCurves situations: { series: [{ name, points: [{ x (time),
    // y }] }], min, maxX (times), minY, max }
    Q_INVOKABLE [[nodiscard]] QVariantMap situationsChart() const;
    // The same for the lines of a graph of the script.
    Q_INVOKABLE [[nodiscard]] QVariantMap graphChart(int id) const;

signals:
    void changed();
    void layoutChanged();

private:
    // Runs a change on the project, saves it, and keeps the project of before for
    // undo(). False when the change is refused.
    // A line of the outlook. All of them have the same first and last months.
    struct Situation {
        QString name;
        ProjectSheet::Outlook outlook;
    };
    [[nodiscard]] QVector<Situation> outlooks() const;
    bool apply(const std::function<bool(Data::Project&)>& change);
    void keepForUndo(const Data::Project& before);
    void store();
    // `reset`: another project. If not, layoutChanged comes when a list of ids is new.
    void refresh(bool reset);
    [[nodiscard]] const ProjectSheet& sheet() const { return m_case->sheet(); }
    [[nodiscard]] QString freeName(const QString& base) const;
    [[nodiscard]] const Data::ProjectLine* line(int id) const;
    [[nodiscard]] const Data::ProjectLoan* loan(int id) const;
    [[nodiscard]] const Data::ProjectEvent* event(int step) const;
    // Of the situation that shows.
    [[nodiscard]] QVector<int> purchases() const; // their steps
    [[nodiscard]] QVector<Data::ProjectLoan> shownLoans() const;
    [[nodiscard]] double sumOf(Data::ProjectSection section) const; // of all of the purchases
    [[nodiscard]] QDate dateOfStep(int step) const;
    [[nodiscard]] QDate dateOf(int monthsFromToday) const;
    [[nodiscard]] QVariantMap partMap(int part, Data::ProjectSection section, int step, const QString& title, const QString& hint) const;
    [[nodiscard]] QVariantMap loanMap(const Data::ProjectLoan& loan) const;
    [[nodiscard]] QVariantMap eventMap(int step) const;
    [[nodiscard]] QVariantList loanNotes(const Data::ProjectLoan& loan, const ProjectSheet::LoanValue& value) const;
    [[nodiscard]] QStringList otherProjectsOf(int accountId) const;

    Data::Project m_project;
    QVector<Data::Project> m_others; // for the accounts used twice
    ProjectContext m_context;
    mutable std::optional<ProjectCase> m_case;
    QVector<Data::Project> m_undo;
    QVariantList m_layout; // the lists of ids of the last layoutChanged
    QString m_error;
    bool m_writing = false;
    int m_situation = 0; // its place in m_project.situations
    // The slider of the duration: one step of undo, and one save at its end.
    QTimer m_sliderTimer;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H
