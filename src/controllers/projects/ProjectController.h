#ifndef FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H

#include "ProjectCase.h"
#include "models/Project.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

#include <functional>
#include <optional>

// ── ProjectController ─────────────────────────────────────────────────────────
//
// Backs the pages of one project: Home, Calculations, Presentation and Resources. Each
// change is saved at once, and undo() takes it back.
//
// The lists of ids (costGroups, otherGroups, loanIds, usedAccounts) change with
// layoutChanged only: a new value does not make the fields again, so the field that
// has the focus keeps it. The rows read their texts from the maps lines, loans and
// accounts, by id. A QML key is a text: lines["12"].
class ProjectController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int projectId READ projectId WRITE setProjectId NOTIFY layoutChanged)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString styleText READ styleText NOTIFY changed)
    // The purchase.
    Q_PROPERTY(int year READ year NOTIFY changed)
    Q_PROPERTY(int month READ month NOTIFY changed)
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    // { text, note, custom (typed by the user) }
    Q_PROPERTY(QVariantMap income READ income NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // Why the last change was not saved, or empty.
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // [{ label, value, sub }]
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)

    // ── Calculations ──────────────────────────────────────────────────────────
    // [{ step, title, ids }] and [{ section, step, title, hint, ids }]
    Q_PROPERTY(QVariantList costGroups READ costGroups NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList otherGroups READ otherGroups NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList loanIds READ loanIds NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList accountIds READ accountIds NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList usedAccounts READ usedAccounts NOTIFY layoutChanged)
    // id → { name, formula, plain (a number typed by the user), unit, value, share,
    // error, fixed (cannot be removed) }
    Q_PROPERTY(QVariantMap lines READ lines NOTIFY changed)
    // step → text
    Q_PROPERTY(QVariantMap costTotals READ costTotals NOTIFY changed)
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
    // Another date: the same, each row with its `months` from today, and `note`.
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
    // bars: [{ label, share, text, kind }] } or { error }
    Q_PROPERTY(QVariantMap comparison READ comparison NOTIFY changed)

    // ── Resources (ProjectResources.h) ────────────────────────────────────────
    // [{ id, title, topics: [{ title, links: [{ title, source, host, text, url }] }] }]
    Q_PROPERTY(QVariantList resources READ resources NOTIFY changed)
    // The id of the subject of the style.
    Q_PROPERTY(QString resourceSubject READ resourceSubject NOTIFY changed)
    Q_PROPERTY(QString resourcesCheckedOn READ resourcesCheckedOn NOTIFY changed)

public:
    // The colours of a list of parts. The last one is for the rest.
    static constexpr int kColors = 5;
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
    [[nodiscard]] QString styleText() const;
    [[nodiscard]] int year() const { return m_project.date.year(); }
    [[nodiscard]] int month() const { return m_project.date.month(); }
    [[nodiscard]] QString dateText() const;
    [[nodiscard]] QVariantMap income() const;
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QVariantList kpis() const;

    [[nodiscard]] QVariantList costGroups() const;
    [[nodiscard]] QVariantList otherGroups() const;
    [[nodiscard]] QVariantList loanIds() const;
    [[nodiscard]] QVariantList accountIds() const;
    [[nodiscard]] QVariantList usedAccounts() const;
    [[nodiscard]] QVariantMap lines() const;
    [[nodiscard]] QVariantMap costTotals() const;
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
    Q_INVOKABLE bool setDate(int year, int month);
    Q_INVOKABLE bool setMonthsFromToday(int months);
    // The monthly income of this project. An empty text: the one of the app again.
    Q_INVOKABLE bool setIncome(const QString& text);

    // `section` as in otherGroups; 1 for a cost. The id of the new line.
    Q_INVOKABLE int addLine(int section, int step);
    Q_INVOKABLE bool removeLine(int id);
    Q_INVOKABLE bool setLineName(int id, const QString& name); // also in the formulas
    Q_INVOKABLE bool setLineFormula(int id, const QString& formula);
    Q_INVOKABLE bool setLineUnit(int id, int unit);
    // The months before the resale, while a slider moves.
    Q_INVOKABLE void setHolding(int months);

    Q_INVOKABLE int addLoan();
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

signals:
    void changed();
    void layoutChanged();

private:
    // Runs a change on the project, saves it, and keeps the project of before for
    // undo(). `layout`: rows were added or removed.
    bool apply(bool layout, const std::function<void(Data::Project&)>& change);
    void store();
    void refresh(bool layout);
    [[nodiscard]] const ProjectSheet& sheet() const { return m_case->sheet(); }
    [[nodiscard]] int newId() const;
    [[nodiscard]] QString freeName(const QString& base) const;
    [[nodiscard]] bool isNameTaken(const QString& name, int exceptId) const;
    [[nodiscard]] const Data::ProjectLine* line(int id) const;
    [[nodiscard]] const Data::ProjectLoan* loan(int id) const;
    [[nodiscard]] const Data::ProjectLine* holdingLine() const;
    [[nodiscard]] int holdingMonths() const;
    [[nodiscard]] bool hasStep2() const;
    [[nodiscard]] QDate loanStart(const Data::ProjectLoan& loan) const;
    [[nodiscard]] QDate dateOf(int monthsFromToday) const;
    [[nodiscard]] QVariantMap loanMap(const Data::ProjectLoan& loan) const;
    [[nodiscard]] QVariantList loanNotes(const Data::ProjectLoan& loan, const ProjectSheet::LoanValue& value) const;
    [[nodiscard]] QStringList otherProjectsOf(int accountId) const;

    Data::Project m_project;
    QVector<Data::Project> m_others; // for the accounts used twice
    ProjectContext m_context;
    mutable std::optional<ProjectCase> m_case;
    QVector<Data::Project> m_undo;
    QString m_error;
    // The slider of the duration: one step of undo, and one save at its end.
    QTimer m_sliderTimer;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_PROJECTS_PROJECTCONTROLLER_H
