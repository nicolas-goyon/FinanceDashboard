#ifndef FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_SNAPSHOTIMPORTCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_SNAPSHOTIMPORTCONTROLLER_H

#include "models/Account.h"
#include "models/CategoryRule.h"
#include "models/ImportedStatement.h"
#include "models/ImportLog.h"
#include "models/Transaction.h"
#include "predict/CategoryPredictor.h"
#include "utils/StatusMessage.h"

#include <functional>
#include <optional>

#include <QDate>
#include <QFutureWatcher>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── SnapshotImportController ──────────────────────────────────────────────────
//
// Backend for qml/pages/ImportSnapshotPage.qml, reached from the sidebar's
// Data Entry → "New Monthly Snapshot" action. Wraps the ImportTemplate
// system (src/import/): pick a template + file, parse it for real (no mock
// data — the CSV parsing in SumeriaCcpCsvExtractionTemplate is real), review/edit the
// resulting transactions and categories, inspect parse warnings/errors via
// the log, then Save.
//
// Persistence is real:
// save() writes the included rows to the `transactions` table, auto-links
// the statement's account hash to the chosen account if it isn't already
// stored there, and adds the statement's balances as checkpoints — all in one
// SQL transaction (Database::saveImport()). See save()'s doc comment below for
// the exact contract with the QML side (accounts now come from
// AccountController, not this class).
//
// The category prediction runs in a worker thread (#52): with a large
// history, the training and the scoring of a statement took seconds on the
// GUI thread. The controller reads the database on the GUI thread (a Qt SQL
// connection works only in the thread that made it), and the worker trains
// a predictor of its own on copies and scores copies of the rows
// (QtConcurrent::run). The result comes back through a QFutureWatcher, on
// the GUI thread: the rows that the user changed meanwhile keep the change
// of the user. A newer job (another file, a new rule, reset()) cancels the
// older one: it stops at its next check, and its result counts for nothing.
// `predicting` is true in between: the page shows an indicator, and save()
// waits for the end.

class SnapshotImportController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // [{ id, displayName, fileFilter }] — available ImportTemplateRegistry entries
    Q_PROPERTY(QVariantList templates READ templates NOTIFY templatesChanged)

    // true once parseFile() has run and produced a usable statement (even if
    // some rows were skipped — check logEntries/errorCount for issues).
    Q_PROPERTY(bool hasParsed READ hasParsed NOTIFY statementChanged)
    // true if the last parseFile() call failed outright (see logEntries for why).
    Q_PROPERTY(bool lastParseFailed READ lastParseFailed NOTIFY statementChanged)
    Q_PROPERTY(QString sourceFileName READ sourceFileName NOTIFY statementChanged)

    // Formatted header fields — see statementInfo() for the shape. Includes
    // "accountHash", the one-byte tag of the account (AccountHashing::compute(),
    // src/utils/AccountHashing.h), which matchAccountIndex() uses to suggest the
    // target account ("accountHashRaw" is the same value un-prettified, for
    // the "Link this account" action).
    Q_PROPERTY(QVariantMap statementInfo READ statementInfo NOTIFY statementChanged)
    // [{ index, operationDate, name, description, debitText,
    //    creditText, balanceText, category, subcategory, confidence,
    //    confidenceText, confidenceVariant, predictionReason, merchantKey,
    //    included, roundUp }]
    Q_PROPERTY(QVariantList transactionRows READ transactionRows NOTIFY statementChanged)

    // The round-ups of the payments to the next euro (calc/RoundUps.h). On: save()
    // writes the rows found as internal transfers, with no category, and the
    // `roundUp` of their row is true. The user turns it on for an account that
    // has them.
    Q_PROPERTY(bool roundUps READ roundUps WRITE setRoundUps NOTIFY statementChanged)
    Q_PROPERTY(int roundUpCount READ roundUpCount NOTIFY statementChanged)
    Q_PROPERTY(QString roundUpTotalText READ roundUpTotalText NOTIFY statementChanged)

    // { trained, exampleCount, keyCount, ruleCount, filledCount, reviewCount,
    //   rowCount, summary } — how much the category predictor knew when this
    // statement was scored, plus how many rows it managed to fill. Backs the
    // "auto-filled N of M" line on the review screen; `summary` is the
    // ready-to-display sentence so QML doesn't assemble one.
    Q_PROPERTY(QVariantMap predictionInfo READ predictionInfo NOTIFY statementChanged)
    // The number of rowsToCheck() now (#250).
    Q_PROPERTY(int toCheckCount READ toCheckCount NOTIFY statementChanged)
    // True while the worker thread trains the predictor and scores the rows
    // (#52). save() refuses to run then.
    Q_PROPERTY(bool predicting READ predicting NOTIFY predictingChanged)

    // [{ level, line, message, rawLine }]
    Q_PROPERTY(QVariantList logEntries READ logEntries NOTIFY logChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY logChanged)
    Q_PROPERTY(int warningCount READ warningCount NOTIFY logChanged)

    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    // "success", "warning" or "danger": the StatusBadge variant of statusText (#54).
    Q_PROPERTY(QString statusLevel READ statusLevel NOTIFY statusChanged)

    // Filled in by save() right after a successful write — see
    // lastImportReport()'s doc comment and buildImportReport() for the exact
    // shape. Backs the "step 2" report view on ImportSnapshotPage.qml.
    Q_PROPERTY(QVariantMap lastImportReport READ lastImportReport NOTIFY reportChanged)

public:
    explicit SnapshotImportController(QObject* parent = nullptr);
    // Cancels the job of the worker thread: it stops at its next check.
    ~SnapshotImportController() override;
    SnapshotImportController(const SnapshotImportController&) = delete;
    SnapshotImportController& operator=(const SnapshotImportController&) = delete;
    SnapshotImportController(SnapshotImportController&&) = delete;
    SnapshotImportController& operator=(SnapshotImportController&&) = delete;

    [[nodiscard]] QVariantList templates() const { return m_templates; }

    [[nodiscard]] bool    hasParsed() const       { return m_hasParsed; }
    [[nodiscard]] bool    lastParseFailed() const { return m_lastParseFailed; }
    [[nodiscard]] QString sourceFileName() const  { return m_sourceFileName; }

    [[nodiscard]] QVariantMap  statementInfo() const;
    [[nodiscard]] QVariantList transactionRows() const;
    [[nodiscard]] QVariantMap  predictionInfo() const;
    [[nodiscard]] bool roundUps() const { return m_roundUps; }
    void setRoundUps(bool on);
    [[nodiscard]] int roundUpCount() const;
    [[nodiscard]] QString roundUpTotalText() const;
    [[nodiscard]] int toCheckCount() const { return static_cast<int>(rowsToCheck().size()); }
    [[nodiscard]] bool predicting() const { return m_predicting; }

    [[nodiscard]] QVariantList logEntries() const;
    [[nodiscard]] int errorCount() const;
    [[nodiscard]] int warningCount() const;

    [[nodiscard]] QString statusText() const { return m_status.text(); }
    [[nodiscard]] QString statusLevel() const { return m_status.variant(); }

    [[nodiscard]] QVariantMap lastImportReport() const { return m_lastImportReport; }

    // Run the selected template's parser over the picked file.
    Q_INVOKABLE void parseFile(const QUrl& fileUrl, const QString& templateId);

    // Row edits (index into the current statement's transactions).
    // The rows that need the user before the save (#250): no category, or a
    // suggestion whose badge is amber or red. Not the rows to skip, and not the
    // round-ups when the option is on. A list and not a property: the page keeps
    // it while the user works, so that a row does not go away at the first click.
    Q_INVOKABLE [[nodiscard]] QVariantList rowsToCheck() const;

    Q_INVOKABLE void setRowCategory(int row, const QString& category);
    Q_INVOKABLE void setRowSubcategory(int row, const QString& subcategory);
    Q_INVOKABLE void setRowIncluded(int row, bool included);
    // The row is an ordinary payment, not a round-up.
    Q_INVOKABLE void refuseRoundUp(int row);
    // True when the account already has saved round-ups: the page then turns
    // `roundUps` on.
    Q_INVOKABLE [[nodiscard]] bool accountHasRoundUps(int accountId) const;
    // Lets the user correct the auto-extracted name (see
    // extractTransactionName() in SumeriaCcpCsvExtractionTemplate.cpp) before
    // saving — the full description is unaffected and always stays as parsed.
    Q_INVOKABLE void setRowName(int row, const QString& name);

    // Given AccountController.accounts ([{id, name, type, category,
    // hashes: [{hash, ...}], ...}, ...]), returns the index of the account
    // matching this statement, or -1 if none matched (caller should ask the
    // user). Doesn't compare IBAN/BIC fields directly — accounts don't even
    // store those (the app keeps the fingerprint only, see AccountHashing.h): the
    // statement's IBAN/BIC is folded into a fingerprint (AccountHashing::
    // compute()) and compared against
    // each candidate account's *stored* hashes list (account_hashes table,
    // via AccountController). No account-number fallback anymore — hash is
    // the only match path, so an account with none stored just shows as
    // unmatched until linked (see the "not linked" badge / "Link this
    // account" action on ImportSnapshotPage.qml).
    Q_INVOKABLE [[nodiscard]] int matchAccountIndex(const QVariantList& accounts) const;
    // The index of the account that has the fingerprint of this statement
    // from before #50 (an 8-character BIC, AccountHashing::legacyCompute()),
    // or -1. save() replaces it: the review screen tells it when another
    // account has it.
    Q_INVOKABLE [[nodiscard]] int legacyHashAccountIndex(const QVariantList& accounts) const;

    // ── Category prediction ────────────────

    // Retrains the predictor from the database and re-scores every row that
    // the user has NOT touched by hand — rows they set themselves are never
    // overwritten, no matter what the predictor now thinks. parseFile() calls
    // this automatically; QML should call it again after anything that
    // changes the training data mid-review (adding a rule, editing
    // categories) so the remaining rows benefit immediately. It starts the
    // job of the worker thread and returns at once (#52): `predicting` tells
    // when the rows have their suggestions.
    Q_INVOKABLE void refreshPredictions();

    // "Always categorize labels like this one as <its current category>."
    // Creates (or repoints) a Data::CategoryRule from `row`'s normalized
    // merchant key and its currently-set category/subcategory, then re-runs
    // refreshPredictions() so every other row in this statement picks the
    // rule up (in the worker thread, #52). Returns false — and writes
    // nothing — if the row has no category set yet or its label normalizes
    // to nothing.
    //
    // This is the fastest-learning path in the whole system: one click makes
    // a merchant permanently and unambiguously categorized, instead of
    // waiting for the two confirmations the statistical rungs need.
    Q_INVOKABLE bool rememberRowAsRule(int row);

    // Leave-one-out accuracy of the predictor over the user's own
    // already-categorized transactions — see
    // Predict::CategoryPredictor::evaluate(). Retrains first, so it describes
    // the database as it is right now and is callable with nothing parsed;
    // writes nothing. It runs on the calling thread and is slow on a large
    // history (O(n²)): no page calls it yet. Shape:
    //   { available, total, attempted, coveragePercent, categoryAccuracyPercent,
    //     pairAccuracyPercent, meanConfidencePercent,
    //     byRung: [{ rung, attempts, correct, accuracyPercent }, ...] }
    // Intended for a diagnostics view; the numbers are what the tuning
    // constants in CategoryPredictor.h should be argued about against.
    Q_INVOKABLE [[nodiscard]] QVariantMap evaluatePredictor();

    // Clears the parsed statement and the last import report, and returns to
    // the file/template picker.
    Q_INVOKABLE void reset();

    // Persists every included transaction row to the `transactions` table
    // for `accountId` (a real AccountController account id — QML passes
    // AccountController.accounts[selectedIndex].id). Also auto-links this
    // statement's account hash to that account (source "auto") if it isn't
    // stored there yet, so future imports of the same account auto-match,
    // and adds the statement's start and end balances as checkpoints. One
    // SQL transaction (Database::saveImport()): if any write fails, nothing
    // is saved and a retry stores each row once. accountId < 0 (nothing
    // selected) fails without writing anything. accountLabel is only used
    // for the status message.
    // Returns false when the save failed (no account selected, the
    // suggestions are not ready yet (`predicting`), or a database error, so
    // nothing was written): the status message (level "danger" or
    // "warning") tells why, and the import report is not changed. The page
    // then stays on the review step (#39). A statement whose rows are all
    // saved already is a success ("Nothing new"): true.
    // The QML side must call AccountController.reload() afterward so the
    // singleton's cached accounts/hashes pick up this write (see
    // AccountController::reload() doc comment).
    Q_INVOKABLE bool save(int accountId, const QString& accountLabel);

    // ── Reconciliation ─────────────────────────────────────
    // Three checks against the *currently parsed* statement (m_statement),
    // all read-only — safe to call repeatedly (e.g. every time the "keep"
    // checkboxes change) before the user actually hits Save:
    //   Check 1 ("start balance") — the statement's own declared
    //     balanceStart vs. the last balance we have on record for this
    //     account on or before balanceStartDate (the latest
    //     AccountBalanceCheckpoint, or failing that the latest saved
    //     transaction's balanceAfter). Informational only — if there's no
    //     prior record at all (e.g. the very first import for this account,
    //     nothing checkpointed either), the check is skipped entirely
    //     ("hasStartReference": false) rather than compared against
    //     something unrelated like today's balance.
    //   Check 2 ("end balance") — declared balanceStart + sum(credit-debit)
    //     over every currently-*included* row vs. the statement's own
    //     declared balanceEnd. This is the one the Save flow blocks on:
    //     excluding ("un-keeping") a row the bank itself counted breaks this
    //     equation. See addReconciliationAdjustment() for the fix path.
    //   Check 3 ("next statement") — declared balanceEnd vs. the first
    //     balance we have on record after balanceEndDate (the balance before
    //     the next saved row, or the next checkpoint). For the imports from
    //     the newest statement to the oldest: a difference tells that a
    //     statement between the two is missing. Informational only, and
    //     skipped with no later record ("hasNextReference": false).
    // The checks compare whole cents (Money::toCents(), #33): a gap of one
    // cent is a gap ("endDiffCents" is the gap of check 2).
    // A balance line that the parser could not read leaves its date invalid
    // (#44): "hasDeclaredStart": false skips check 1, and "endAvailable":
    // false skips check 2 ("endOk": true, so no adjustment and no warning).
    // Returns "available": false (nothing else meaningful) if nothing has
    // been parsed yet or accountId is invalid.
    Q_INVOKABLE [[nodiscard]] QVariantMap checkReconciliation(int accountId) const;

    // Appends one synthetic ImportedTransaction to the current statement to
    // close check 2's gap exactly — the "add a factice value... with a
    // special category attached" remedy from the product request. Dated at
    // the statement's balanceEndDate (falls back to periodTo), category
    // "Reconciliation Adjustment" (created in the categories table first if
    // it doesn't exist yet — QML must call CategoryController.reload()
    // afterward so the singleton picks it up, same "no C++-to-C++ singleton
    // coupling" pattern as save()'s account-hash auto-link). No-op if
    // checkReconciliation() reports the check already passes (or nothing is
    // parsed / accountId is invalid).
    Q_INVOKABLE void addReconciliationAdjustment(int accountId);

signals:
    void templatesChanged();
    void statementChanged();
    void logChanged();
    void statusChanged();
    // Emitted after save() successfully builds a new lastImportReport(), and
    // after reset() clears it.
    void reportChanged();
    void predictingChanged();
    // The job of the worker thread is done, and its suggestions go into the
    // rows just after this signal (#52). The rows are rebuilt then, so the
    // page gives the text of a NAME field that has the focus to
    // setRowName() in its handler: that row is scored with its new name.
    void predictionsAboutToBeApplied();

private:
    void buildTemplates();
    void findRoundUps();
    bool m_roundUps = false;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void setStatus(StatusMessage::Level level, const QString& msg);
    // Adds `name` as a new category (neutral color) if no existing category
    // matches it case-insensitively — used by addReconciliationAdjustment()
    // to make sure "Reconciliation Adjustment" exists before a row is
    // tagged with it. Writes straight to Database, same "no C++-to-C++
    // singleton coupling with CategoryController" reasoning as everywhere
    // else in this class.
    static void ensureCategoryExists(const QString& name);
    // The statement-declared balances ("remember the start and end amount
    // from the CSV" — product request) that save() adds as
    // AccountBalanceCheckpoints: the start and the end, except a date that is
    // invalid or that the account already has a checkpoint for (an existing
    // checkpoint is never overwritten — including one a prior import added).
    [[nodiscard]] QVector<Data::AccountBalanceCheckpoint> statementCheckpointsToAdd(int accountId) const;
    // Builds m_lastImportReport from the rows actually written by save()
    // (not from m_statement, which the user could still be editing by the
    // time the report is viewed) plus the reconciliation snapshot taken
    // right before the write.
    void buildImportReport(const QString& accountLabel, const QVector<Data::Transaction>& saved,
                            const QVariantMap& reconciliation);

    // Rebuilds m_predictor from every categorized transaction in the database
    // plus every stored rule, on the calling thread: for evaluatePredictor()
    // only. The import trains in the worker thread (startPredictions()).
    void retrainPredictor();
    // Scores one row with m_predictor and writes it (setPrediction()): after
    // a change of its name.
    void applyPrediction(int row);
    // Writes category/subcategory/confidence/predictionReason into one row.
    // Never touches a row the user has already categorized — see
    // m_userEditedRows.
    void setPrediction(int row, const Predict::Prediction& prediction);

    // ── The worker thread of the prediction (#52) ───────────────────────────
    // What the worker needs of one row: copies, not the row.
    struct RowInput {
        QString name;
        QString description;
        double  signedAmount = 0.0;
        QDate   date;
    };
    // One job of the worker: its number, the predictor that it trained, the
    // rows as it saw them, and their predictions.
    struct PredictionJob {
        int                          generation = 0;
        Predict::CategoryPredictor   predictor;
        QVector<RowInput>            inputs;
        QVector<Predict::Prediction> predictions;
    };
    // The work of one job, in the worker thread: trains a predictor on the
    // copies and scores `inputs`. `isCanceled` is called after the training
    // and after each row: when it returns true, the job stops with no result.
    [[nodiscard]] static std::optional<PredictionJob> runPredictionJob(
        int generation, const QVector<Data::Transaction>& categorized, const QVector<Data::CategoryRule>& rules,
        const QVector<RowInput>& inputs, const std::function<bool()>& isCanceled);
    // Cancels the running job (it stops at its next check), reads the
    // training data from the database and starts a new job.
    void startPredictions();
    // The job is done (on the GUI thread): writes its predictions, unless it
    // was cancelled or a newer job started.
    void predictionsReady();
    // Cancels the running job: its result counts for nothing.
    void dropPredictions();
    void setPredicting(bool predicting);

    QVariantList m_templates;

    Data::ImportedStatement       m_statement;
    QVector<Data::ImportLogEntry> m_log;
    bool    m_hasParsed{false};
    bool    m_lastParseFailed{false};
    QString m_sourceFileName;
    QString m_templateId; // last parseFile()'s templateId — stored on saved transactions as source_template
    // The one-byte tag of the account of m_statement (AccountHashing, #203),
    // computed once: the slow derivation takes about 0.1 s. Cleared with
    // m_statement.
    [[nodiscard]] QString accountTag() const;
    mutable QString m_accountTag;
    mutable bool m_accountTagComputed = false;

    StatusMessage m_status;
    QVariantMap m_lastImportReport;

    // ── Category prediction state ───────────────────────────────────────────
    // Rebuilt on every parseFile()/refreshPredictions() from the database —
    // never persisted, never serialized.
    Predict::CategoryPredictor m_predictor;
    // Row indices the user has categorized by hand. refreshPredictions()
    // skips these: once someone has made a decision about a row, a later
    // retrain must not quietly overwrite it. Indices are into
    // m_statement.transactions and are cleared with the statement; rows
    // appended afterwards (addReconciliationAdjustment()) only ever get
    // *higher* indices, so no remapping is needed.
    QSet<int> m_userEditedRows;
    // The rows of m_userEditedRows whose *category* the user (or the
    // reconciliation adjustment) set, not the predictor. A row where the user
    // only picked a subcategory keeps the predicted category: it stays in the
    // "Auto-filled" count of predictionInfo() (#53).
    QSet<int> m_userCategoryRows;

    // The job of the worker thread (#52). m_predictionGeneration grows with
    // each job and each cancel: a result with an older number counts for
    // nothing.
    QFutureWatcher<PredictionJob> m_predictionWatcher;
    int  m_predictionGeneration = 0;
    bool m_predicting = false;

    // tests/import_save_test.cpp reads m_predictionWatcher (a newer job
    // cancels the older one) and calls runPredictionJob().
    friend class ImportSaveTest;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_SNAPSHOTIMPORTCONTROLLER_H
