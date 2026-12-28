#include "SnapshotImportController.h"
#include "import/ImportTemplate.h"
#include "import/ImportTemplateRegistry.h"
#include "utils/Formatter.h"
#include "utils/AccountHashing.h"
#include "utils/Money.h"
#include "calc/NetWorthCalc.h"
#include "calc/RoundUps.h"
#include "db/Database.h"
#include "db/tables/TransactionsTable.h"
#include "models/Account.h"
#include "models/Category.h"
#include "models/CategoryRule.h"
#include "models/ImportLog.h"
#include "models/ImportedStatement.h"
#include "models/Transaction.h"
#include "predict/CategoryPredictor.h"
#include "predict/LabelNormalizer.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>
#include <QCoreApplication>
#include <QEvent>
#include <QDate>
#include <QFileInfo>
#include <QFuture>
#include <QFutureWatcher>
#include <QPromise>
#include <QtConcurrentRun>
#include <QtLogging>
#include <QHash>
#include <QLatin1String>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <Qt>
#include <QtTypes>
#include <qtmetamacros.h> // for the emit macro (misc-include-cleaner)

namespace {
constexpr int kStatusClearDelayMs = 4000; // how long a status message stays visible
// Percent scale for the predictor's evaluation numbers (evaluatePredictor()).
constexpr double kPercentScale = 100.0;

// A row that has the bank reference and the amount of a saved transaction,
// but another operation date. The identity by reference assumes one
// reference per transaction; such a row says the bank may reuse them. It is
// skipped like any saved row, and the import report links to the issue
// (TransactionsTable::kReusedReferenceIssueUrl, maintainer decision of
// 2026-10-18).
bool hasReusedReference(const Data::Transaction& row, const QDate& savedOperationDate)
{
    return !row.bankReference.isEmpty() && savedOperationDate != row.operationDate;
}

// credit - debit, the signed amount the category predictor wants (see
// Predict::CategoryPredictor::predict()). Both fields are magnitudes with the
// other one zero, so this is exact rather than a convention.
double signedAmountOf(const Data::ImportedTransaction& transaction)
{
    return transaction.credit - transaction.debit;
}

// The date a transaction actually happened, falling back to the bank's
// booking date — same preference as Predict::CategoryPredictor::exampleFrom(),
// and it must stay the same or recurrence detection compares mismatched dates.
QDate effectiveDateOf(const Data::ImportedTransaction& transaction)
{
    return transaction.operationDate.isValid() ? transaction.operationDate
                                                : transaction.confirmationDate;
}
} // namespace

SnapshotImportController::SnapshotImportController(QObject* parent)
    : QObject(parent)
    , m_status(this, kStatusClearDelayMs, [this]() { emit statusChanged(); })
{
    connect(&m_predictionWatcher, &QFutureWatcher<PredictionJob>::finished, this,
            &SnapshotImportController::predictionsReady);
    buildTemplates();
    // The names of the templates are translated: a change of language
    // (QCoreApplication::installTranslator() sends LanguageChange to the
    // application) builds the list again.
    QCoreApplication::instance()->installEventFilter(this);
}

void SnapshotImportController::buildTemplates()
{
    m_templates.clear();
    for (const ImportTemplate* tpl : ImportTemplateRegistry::all()) {
        m_templates.append(QVariantMap{
            { "id",          tpl->id() },
            { "displayName", tpl->displayName() },
            { "fileFilter",  tpl->fileFilter() },
        });
    }
}

bool SnapshotImportController::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == QCoreApplication::instance() && event->type() == QEvent::LanguageChange) {
        buildTemplates();
        emit templatesChanged();
    }
    return QObject::eventFilter(watched, event);
}

SnapshotImportController::~SnapshotImportController()
{
    // The job copies its data, so it can end after this object. Cancelled,
    // it stops after its training or after its current row: at the exit of
    // the app, the global thread pool waits for that much, not for all the
    // rows.
    m_predictionWatcher.future().cancel();
}

QString SnapshotImportController::accountTag() const
{
    if (!m_accountTagComputed) {
        m_accountTag = AccountHashing::compute(m_statement.iban, m_statement.bic);
        m_accountTagComputed = true;
    }
    return m_accountTag;
}

namespace {
// An identifier of the statement header, for the review screen: its last 4
// characters only (#202). The full value stays in memory and is never shown.
QString maskedTail(const QString& value)
{
    constexpr qsizetype kShown = 4;
    if (value.isEmpty()) {
        return QStringLiteral("\u2014"); // —
    }
    return QStringLiteral("\u2022\u2022\u2022\u2022 ") + value.right(kShown);
}
} // namespace

QVariantMap SnapshotImportController::statementInfo() const
{
    const QString hash = accountTag();

    return QVariantMap{
        { "holderName",         m_statement.accountHolderName.isEmpty() ? QStringLiteral("—") : m_statement.accountHolderName },
        { "accountName",        m_statement.accountName.isEmpty()       ? QStringLiteral("—") : m_statement.accountName },
        { "iban",               maskedTail(m_statement.iban) },
        { "bic",                m_statement.bic.isEmpty()               ? QStringLiteral("—") : m_statement.bic },
        // The one-byte tag of the account — see AccountHashing::compute(). Empty IBAN → "—".
        { "accountHash",        hash.isEmpty() ? QStringLiteral("—") : hash },
        // Same value, un-prettified (empty string instead of "—") — what
        // ImportSnapshotPage.qml's "Link this account" button actually
        // passes to AccountController.linkAccountHash().
        { "accountHashRaw",     hash },
        // The fingerprint from before #50 (an 8-character BIC), or empty:
        // "Link this account" replaces it too.
        { "legacyHashRaw",      AccountHashing::legacyCompute(m_statement.iban, m_statement.bic) },
        { "periodFromText",     Fmt::dateOrDash(m_statement.periodFrom) },
        { "periodToText",       Fmt::dateOrDash(m_statement.periodTo) },
        // A balance line that could not be read has no date (#44): "—", not 0.
        { "balanceStartText",   m_statement.balanceStartDate.isValid() ? Fmt::money(m_statement.balanceStart)
                                                                       : QStringLiteral("—") },
        { "balanceStartDateText", Fmt::dateOrDash(m_statement.balanceStartDate) },
        { "balanceEndText",     m_statement.balanceEndDate.isValid() ? Fmt::money(m_statement.balanceEnd)
                                                                     : QStringLiteral("—") },
        { "balanceEndDateText", Fmt::dateOrDash(m_statement.balanceEndDate) },
        { "transactionCount",   m_statement.transactions.size() },
    };
}

QVariantList SnapshotImportController::transactionRows() const
{
    QVariantList rows;
    rows.reserve(m_statement.transactions.size());
    for (int i = 0; i < m_statement.transactions.size(); ++i) {
        const Data::ImportedTransaction& transaction = m_statement.transactions.at(i);
        rows.append(QVariantMap{
            { "index",             i },
            { "operationDate",     Fmt::dateOrDash(transaction.operationDate) },
            { "name",               transaction.name },
            { "description",       transaction.description },
            { "debitText",         transaction.debit  > 0.0 ? Fmt::money(-transaction.debit) : QStringLiteral("—") },
            { "creditText",        transaction.credit > 0.0 ? Fmt::money(transaction.credit, true) : QStringLiteral("—") },
            { "balanceText",       Fmt::money(transaction.balanceAfter) },
            { "category",          transaction.category },
            { "subcategory",       transaction.subcategory },
            { "confidence",        transaction.confidence },
            // Pre-formatted here rather than bucketed in QML: the thresholds
            // belong next to the predictor that produces the numbers, and
            // every other value in this map already arrives display-ready.
            { "confidenceText",    Fmt::confidenceText(transaction.confidence) },
            { "confidenceVariant", Fmt::confidenceVariant(transaction.confidence) },
            { "predictionReason",  transaction.predictionReason },
            // The normalized merchant key this row matched on — shown in the
            // "teach a rule" affordance so the user can see exactly what the
            // rule they're about to create will apply to. Recomputed rather
            // than cached, so editing NAME updates it immediately.
            { "merchantKey",       Predict::LabelNormalizer::normalize(transaction.name,
                                                                        transaction.description).key },
            { "included",          transaction.included },
            { "roundUp",           m_roundUps && transaction.roundUp },
        });
    }
    return rows;
}

QVariantMap SnapshotImportController::predictionInfo() const
{
    int filled = 0;
    int needsReview = 0;
    for (qsizetype row = 0; row < m_statement.transactions.size(); ++row) {
        const Data::ImportedTransaction& transaction = m_statement.transactions.at(row);
        // Only the rows whose category the predictor filled: a category that
        // the user picked is not "auto-filled" (#53).
        if (transaction.category.isEmpty() || m_userCategoryRows.contains(static_cast<int>(row))) {
            continue;
        }
        ++filled;
        // "Needs review" is deliberately the *same* threshold the badge turns
        // green at (Fmt::confidenceVariant), so the count and the colors can
        // never tell the user two different stories.
        if (transaction.confidence > 0.0 && Fmt::confidenceVariant(transaction.confidence) != QStringLiteral("success")) {
            ++needsReview;
        }
    }

    const int rowCount = static_cast<int>(m_statement.transactions.size());
    QString summary;
    if (!m_predictor.isTrained()) {
        summary = tr("No categorized transactions to learn from yet — categorize this "
                     "statement by hand and the next import will start filling itself in.");
    } else if (rowCount == 0) {
        summary = tr("Nothing to categorize.");
    } else {
        summary = tr("Auto-filled %1 of %2 row(s) from %3 merchant(s) you've categorized before")
                       .arg(filled)
                       .arg(rowCount)
                       .arg(m_predictor.distinctKeyCount());
        if (m_predictor.ruleCount() > 0) {
            summary += tr(" plus %1 of your rules").arg(m_predictor.ruleCount());
        }
        summary += (needsReview > 0)
            ? tr(". %1 marked amber/red — worth a look before saving.").arg(needsReview)
            : QStringLiteral(".");
    }

    return QVariantMap{
        { "trained",      m_predictor.isTrained() },
        { "exampleCount", m_predictor.exampleCount() },
        { "keyCount",     m_predictor.distinctKeyCount() },
        { "ruleCount",    m_predictor.ruleCount() },
        { "filledCount",  filled },
        { "reviewCount",  needsReview },
        { "rowCount",     rowCount },
        { "summary",      summary },
    };
}

QVariantList SnapshotImportController::rowsToCheck() const
{
    QVariantList rows;
    for (qsizetype row = 0; row < m_statement.transactions.size(); ++row) {
        const Data::ImportedTransaction& transaction = m_statement.transactions.at(row);
        if (!transaction.included || (m_roundUps && transaction.roundUp)) {
            continue;
        }
        const bool unsure = transaction.confidence > 0.0
            && Fmt::confidenceVariant(transaction.confidence) != QStringLiteral("success");
        if (transaction.category.isEmpty() || unsure) {
            rows.append(static_cast<int>(row));
        }
    }
    return rows;
}

QVariantList SnapshotImportController::logEntries() const
{
    QVariantList rows;
    rows.reserve(m_log.size());
    for (const Data::ImportLogEntry& entry : m_log) {
        rows.append(QVariantMap{
            { "level",   Data::ImportLogEntry::levelLabel(entry.level) },
            { "line",    entry.lineNumber },
            { "message", entry.message },
            { "rawLine", entry.rawLine },
        });
    }
    return rows;
}

int SnapshotImportController::errorCount() const
{
    int count = 0;
    for (const Data::ImportLogEntry& entry : m_log) {
        if (entry.level == Data::LogLevel::Error) {
            ++count;
        }
    }
    return count;
}

int SnapshotImportController::warningCount() const
{
    int count = 0;
    for (const Data::ImportLogEntry& entry : m_log) {
        if (entry.level == Data::LogLevel::Warning) {
            ++count;
        }
    }
    return count;
}

void SnapshotImportController::parseFile(const QUrl& fileUrl, const QString& templateId)
{
    dropPredictions(); // a job for the earlier statement counts for nothing now
    m_predictor.clear();
    m_statement = Data::ImportedStatement{};
    m_accountTag.clear();
    m_accountTagComputed = false;
    m_log.clear();
    m_userEditedRows.clear(); // fresh statement — nobody has decided anything yet
    m_userCategoryRows.clear();
    m_templateId = templateId; // stashed for save()'s Data::Transaction::sourceTemplate

    const ImportTemplate* tpl = ImportTemplateRegistry::byId(templateId);
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    m_sourceFileName = QFileInfo(path).fileName();

    if (tpl == nullptr) {
        m_log.append(Data::ImportLogEntry{ Data::LogLevel::Error, 0,
            tr("Unknown template id: %1").arg(templateId), QString() });
        m_hasParsed = false;
        m_lastParseFailed = true;
    } else if (path.isEmpty()) {
        m_log.append(Data::ImportLogEntry{ Data::LogLevel::Error, 0,
            tr("No file selected"), QString() });
        m_hasParsed = false;
        m_lastParseFailed = true;
    } else {
        const bool success = tpl->parse(path, m_statement, m_log);
        m_hasParsed = success;
        m_lastParseFailed = !success;
        if (success) {
            findRoundUps();
            // Pre-fill categories, in the worker thread (#52): the rows show
            // now, and their suggestions come when the job is done. Rows the
            // predictor isn't confident enough about are left blank on
            // purpose — see Predict::kMinConfidenceToSuggest.
            startPredictions();
        }
    }

    emit statementChanged();
    emit logChanged();

    if (m_lastParseFailed) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not import the file. See the import log."));
    } else {
        setStatus(StatusMessage::Level::Success, tr("✓  Parsed %1 transaction(s) from %2")
                       .arg(m_statement.transactions.size())
                       .arg(m_sourceFileName));
    }
}

void SnapshotImportController::setRowCategory(int row, const QString& category)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    // row bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::ImportedTransaction& transaction = m_statement.transactions[row]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (transaction.category == category) {
        return;
    }
    transaction.category = category;
    transaction.subcategory.clear(); // parent changed — old subcategory no longer applies
    // The user has now decided this row. Drop the predictor's score and
    // explanation (both would describe a category that is no longer there)
    // and remember the row so no later retrain overwrites the decision.
    transaction.confidence = 0.0;
    transaction.predictionReason.clear();
    m_userEditedRows.insert(row);
    m_userCategoryRows.insert(row);
    emit statementChanged();
}

void SnapshotImportController::setRowSubcategory(int row, const QString& subcategory)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    // row bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::ImportedTransaction& transaction = m_statement.transactions[row]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    transaction.subcategory = subcategory;
    // Same reasoning as setRowCategory(): this row is the user's now.
    transaction.confidence = 0.0;
    transaction.predictionReason.clear();
    m_userEditedRows.insert(row);
    emit statementChanged();
}

void SnapshotImportController::setRowName(int row, const QString& name)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    // row bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::ImportedTransaction& transaction = m_statement.transactions[row]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (transaction.name == name) {
        return;
    }
    transaction.name = name;
    // The label is what the predictor matches on, so correcting it is exactly
    // the case where a re-score is worth doing: fixing a mangled name should
    // immediately produce the suggestion the user was expecting. Rows the
    // user has already categorized by hand are skipped inside
    // applyPrediction(), so this can't undo a decision.
    applyPrediction(row);
    emit statementChanged();
}

void SnapshotImportController::setRowIncluded(int row, bool included)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    // row bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::ImportedTransaction& transaction = m_statement.transactions[row]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (transaction.included == included) {
        return; // no-op guard — also avoids the Repeater "model" binding-loop
                // warning this used to cause: transactions default to
                // included=true while CheckBox.checked defaults to false, so
                // the delegate's initial binding assignment used to fire
                // onCheckedChanged -> setRowIncluded(true) -> statementChanged()
                // re-entrantly while the model itself was still being built.
    }
    transaction.included = included;
    emit statementChanged();
}

int SnapshotImportController::matchAccountIndex(const QVariantList& accounts) const
{
    // Sole match path: compare the statement's fingerprint against each
    // candidate account's *stored* hashes list (account_hashes table, via
    // AccountController). Never raw IBAN/BIC/
    // account-number comparisons — accounts don't store those (the app
    // keeps the fingerprint only, see AccountHashing.h), so an account only
    // ever matches if it has actually been linked (see
    // AccountController::linkAccountHash()/addHash()). No hash on the
    // statement, or no account with a matching stored hash → -1, caller
    // shows the manual picker.
    // The fingerprint first, then its form from before #50 (an
    // 8-character BIC, #50): save() replaces that one.
    // A tag can be on two accounts (#203): the import suggests an account
    // only when one account has the tag; else the user picks.
    const QString tag = accountTag();
    if (tag.isEmpty()) {
        return -1;
    }
    int match = -1;
    for (int i = 0; i < accounts.size(); ++i) {
        const QVariantList hashes = accounts.at(i).toMap().value(QStringLiteral("hashes")).toList();
        const bool has = std::any_of(hashes.cbegin(), hashes.cend(), [&](const QVariant& entry) {
            return entry.toMap().value(QStringLiteral("hash")).toString().compare(tag, Qt::CaseInsensitive) == 0;
        });
        if (has) {
            if (match >= 0) {
                return -1; // two accounts have it
            }
            match = i;
        }
    }
    return match;
}

int SnapshotImportController::legacyHashAccountIndex(const QVariantList& accounts) const
{
    const QString legacy = AccountHashing::legacyCompute(m_statement.iban, m_statement.bic);
    if (legacy.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < accounts.size(); ++i) {
        const QVariantList hashes = accounts.at(i).toMap().value(QStringLiteral("hashes")).toList();
        for (const QVariant& hashEntry : hashes) {
            if (hashEntry.toMap().value(QStringLiteral("hash")).toString().compare(legacy, Qt::CaseInsensitive) == 0) {
                return i;
            }
        }
    }
    return -1;
}

void SnapshotImportController::findRoundUps()
{
    QVector<RoundUps::Row> rows;
    rows.reserve(m_statement.transactions.size());
    for (const Data::ImportedTransaction& transaction : std::as_const(m_statement.transactions)) {
        rows.append({transaction.confirmationDate.isValid() ? transaction.confirmationDate : transaction.operationDate,
                     Money::toCents(transaction.debit), transaction.name});
    }
    const QSet<int> found = RoundUps::find(rows);
    int index = 0;
    for (Data::ImportedTransaction& transaction : m_statement.transactions) {
        transaction.roundUp = found.contains(index++);
    }
}

void SnapshotImportController::setRoundUps(bool on)
{
    if (m_roundUps != on) {
        m_roundUps = on;
        emit statementChanged();
    }
}

int SnapshotImportController::roundUpCount() const
{
    return static_cast<int>(std::count_if(m_statement.transactions.cbegin(), m_statement.transactions.cend(),
                                          [](const Data::ImportedTransaction& row) { return row.roundUp; }));
}

QString SnapshotImportController::roundUpTotalText() const
{
    qint64 cents = 0;
    for (const Data::ImportedTransaction& transaction : m_statement.transactions) {
        cents += transaction.roundUp ? Money::toCents(transaction.debit) : 0;
    }
    return Fmt::money(Money::fromCents(cents));
}

void SnapshotImportController::refuseRoundUp(int row)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    m_statement.transactions[row].roundUp = false; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    emit statementChanged();
}

bool SnapshotImportController::accountHasRoundUps(int accountId) const
{
    const QVector<Data::Transaction> rows = Database::instance().transactionsForAccount(accountId);
    return std::any_of(rows.cbegin(), rows.cend(),
                       [](const Data::Transaction& row) { return Data::isRoundUp(row) && row.debit > 0.0; });
}

void SnapshotImportController::reset()
{
    dropPredictions();
    m_statement = Data::ImportedStatement{};
    m_accountTag.clear();
    m_accountTagComputed = false;
    m_log.clear();
    m_hasParsed = false;
    m_lastParseFailed = false;
    m_sourceFileName.clear();
    m_templateId.clear();
    m_userEditedRows.clear();
    m_userCategoryRows.clear();
    m_predictor.clear(); // rebuilt by the next parseFile() — never stale
    // The report of the last save goes too: after "Import another file", a
    // failed save must not show the report of the earlier import (#39).
    m_lastImportReport.clear();
    emit statementChanged();
    emit logChanged();
    emit reportChanged();
}

// ── Category prediction ─────────────────────

void SnapshotImportController::retrainPredictor()
{
    // Straight from the database, not from any cached controller state: the
    // user may have recategorized rows on AccountTransactionsPage since this
    // page was opened, and those corrections are supposed to count. Same
    // "write/read straight to Database, no C++-to-C++ singleton coupling"
    // pattern as save().
    const QVector<Data::Transaction> categorized = Database::instance().allCategorizedTransactions();
    const QVector<Data::CategoryRule> rules = Database::instance().loadCategoryRules();
    m_predictor.train(Predict::CategoryPredictor::examplesFromTransactions(categorized), rules);
}

void SnapshotImportController::applyPrediction(int row)
{
    if (row < 0 || row >= m_statement.transactions.size() || m_userEditedRows.contains(row)) {
        return;
    }
    const Data::ImportedTransaction& transaction = m_statement.transactions.at(row);
    setPrediction(row, m_predictor.predict(transaction.name, transaction.description, signedAmountOf(transaction),
                                           effectiveDateOf(transaction)));
}

void SnapshotImportController::setPrediction(int row, const Predict::Prediction& prediction)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return;
    }
    if (m_userEditedRows.contains(row)) {
        return; // the user has decided this row — never second-guess it
    }

    // row bounds-checked above; QList's at() is const-only, so mutating
    // through operator[] is genuinely required here.
    Data::ImportedTransaction& transaction = m_statement.transactions[row]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

    // An empty prediction clears the row rather than leaving the previous
    // suggestion in place: after a NAME edit the old suggestion was about a
    // different merchant, and a stale suggestion is worse than a blank cell.
    transaction.category = prediction.category;
    transaction.subcategory = prediction.subcategory;
    transaction.confidence = prediction.confidence;
    transaction.predictionReason = prediction.reason;
}

void SnapshotImportController::refreshPredictions()
{
    startPredictions();
}

void SnapshotImportController::startPredictions()
{
    // An older job stops at its next check: five quick "+" clicks give one
    // job of work, not five in a row.
    m_predictionWatcher.future().cancel();

    // The database is read here, on the GUI thread: a Qt SQL connection works
    // only in the thread that made it. The worker gets copies (Qt containers
    // share their data, so a copy costs nothing until one side writes).
    const QVector<Data::Transaction> categorized = Database::instance().allCategorizedTransactions();
    const QVector<Data::CategoryRule> rules = Database::instance().loadCategoryRules();
    QVector<RowInput> inputs;
    inputs.reserve(m_statement.transactions.size());
    for (const Data::ImportedTransaction& transaction : m_statement.transactions) {
        inputs.append(RowInput{transaction.name, transaction.description, signedAmountOf(transaction),
                               effectiveDateOf(transaction)});
    }

    const int generation = ++m_predictionGeneration;
    setPredicting(true);
    // The job reads only its copies: no pointer to this controller, which the
    // page can destroy while the job runs (its result then goes nowhere). A
    // cancelled job stops after the training or after a row, with no result.
    m_predictionWatcher.setFuture(QtConcurrent::run(
        [generation, categorized, rules, inputs](QPromise<PredictionJob>& promise) {
            std::optional<PredictionJob> job = runPredictionJob(generation, categorized, rules, inputs,
                                                                [&promise]() { return promise.isCanceled(); });
            if (job) {
                promise.addResult(std::move(*job));
            }
        }));
}

std::optional<SnapshotImportController::PredictionJob> SnapshotImportController::runPredictionJob(
    int generation, const QVector<Data::Transaction>& categorized, const QVector<Data::CategoryRule>& rules,
    const QVector<RowInput>& inputs, const std::function<bool()>& isCanceled)
{
    PredictionJob job;
    job.generation = generation;
    job.predictor.train(Predict::CategoryPredictor::examplesFromTransactions(categorized), rules);
    if (isCanceled()) {
        return std::nullopt;
    }
    job.predictions.reserve(inputs.size());
    for (const RowInput& input : inputs) {
        job.predictions.append(job.predictor.predict(input.name, input.description, input.signedAmount, input.date));
        if (isCanceled()) {
            return std::nullopt;
        }
    }
    job.inputs = inputs;
    return job;
}

void SnapshotImportController::predictionsReady()
{
    const QFuture<PredictionJob> future = m_predictionWatcher.future();
    if (future.isCanceled() || future.resultCount() == 0) {
        // Cancelled: the statement changed (`predicting` is already false).
        // An exception in the job cancels it too: then the rows keep no
        // suggestion, and Save works again.
        if (m_predicting) {
            qWarning() << "[SnapshotImportController] the job of the category suggestions stopped with no result";
        }
        setPredicting(false);
        return;
    }
    const PredictionJob job = future.result();
    if (job.generation != m_predictionGeneration) {
        return; // a newer job runs, or the statement changed: this result counts for nothing
    }
    m_predictor = job.predictor;
    // The page gives the text of a NAME field that has the focus to
    // setRowName() now (it is scored with m_predictor): the rows are rebuilt
    // below.
    emit predictionsAboutToBeApplied();
    if (job.generation != m_predictionGeneration) {
        return; // a handler started another job
    }
    for (int row = 0; row < static_cast<int>(m_statement.transactions.size()); ++row) {
        const Data::ImportedTransaction& transaction = m_statement.transactions.at(row);
        if (row < job.inputs.size() && transaction.name == job.inputs.at(row).name
            && transaction.description == job.inputs.at(row).description) {
            setPrediction(row, job.predictions.at(row));
        } else {
            // Renamed (or added) during the job: score its label of now.
            applyPrediction(row);
        }
    }
    setPredicting(false);
    emit statementChanged();
}

void SnapshotImportController::dropPredictions()
{
    m_predictionWatcher.future().cancel();
    ++m_predictionGeneration;
    setPredicting(false);
}

void SnapshotImportController::setPredicting(bool predicting)
{
    if (m_predicting != predicting) {
        m_predicting = predicting;
        emit predictingChanged();
    }
}

bool SnapshotImportController::rememberRowAsRule(int row)
{
    if (row < 0 || row >= m_statement.transactions.size()) {
        return false;
    }
    // Copied, not referenced: refreshPredictions() below writes into
    // m_statement.transactions, and a reference into a QList that detaches
    // mid-call would dangle. The status message needs these values afterwards.
    const QString rowName = m_statement.transactions.at(row).name;
    const QString rowDescription = m_statement.transactions.at(row).description;
    const QString rowCategory = m_statement.transactions.at(row).category;
    const QString rowSubcategory = m_statement.transactions.at(row).subcategory;

    if (rowCategory.isEmpty()) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  Select a category for this row. Then make the rule."));
        return false;
    }

    // The rule's pattern must be the *normalized* key, never the raw label —
    // the predictor only ever compares normalized keys, so an un-normalized
    // pattern would be stored happily and then never match anything (see
    // Data::CategoryRule::pattern).
    const QString pattern = Predict::LabelNormalizer::normalize(rowName, rowDescription).key;
    if (pattern.isEmpty()) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  This row's label has nothing distinctive to build a rule from"));
        return false;
    }

    if (Database::instance().addCategoryRule(pattern, rowCategory, rowSubcategory) < 0) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the rule. See the application log."));
        return false;
    }

    // Re-score immediately so every *other* row matching this merchant in the
    // same statement snaps to the new rule without the user re-importing.
    // The row they taught it from is in m_userEditedRows and stays as-is.
    refreshPredictions();
    setStatus(StatusMessage::Level::Success, tr("✓  From now on, \"%1\" is categorized as %2")
                   .arg(pattern, rowSubcategory.isEmpty()
                                      ? rowCategory
                                      : rowCategory + QStringLiteral(" / ") + rowSubcategory));
    return true;
}

QVariantMap SnapshotImportController::evaluatePredictor()
{
    // Retrain first so the numbers describe the database as it is right now,
    // not whatever was loaded when a statement was last parsed — this is
    // callable with nothing parsed at all.
    retrainPredictor();
    if (m_predictor.exampleCount() == 0) {
        return QVariantMap{ { "available", false } };
    }

    const Predict::Evaluation evaluation = m_predictor.evaluate();
    const auto percentOf = [](int part, int whole) {
        return whole > 0 ? (static_cast<double>(part) * kPercentScale / static_cast<double>(whole)) : 0.0;
    };

    QVariantList byRung;
    for (auto it = evaluation.attemptsByRung.constBegin(); it != evaluation.attemptsByRung.constEnd(); ++it) {
        const int correct = evaluation.correctByRung.value(it.key(), 0);
        byRung.append(QVariantMap{
            { "rung",            it.key() },
            { "attempts",        it.value() },
            { "correct",         correct },
            { "accuracyPercent", percentOf(correct, it.value()) },
        });
    }

    return QVariantMap{
        { "available",               true },
        { "total",                   evaluation.total },
        { "attempted",               evaluation.attempted },
        { "coveragePercent",         percentOf(evaluation.attempted, evaluation.total) },
        { "categoryAccuracyPercent", percentOf(evaluation.categoryCorrect, evaluation.attempted) },
        { "pairAccuracyPercent",     percentOf(evaluation.pairCorrect, evaluation.attempted) },
        { "meanConfidencePercent",   evaluation.meanConfidence * kPercentScale },
        { "byRung",                  byRung },
    };
}

bool SnapshotImportController::save(int accountId, const QString& accountLabel)
{
    if (accountId < 0) {
        setStatus(StatusMessage::Level::Warning, tr("⚠  Select an account before you save."));
        return false;
    }
    // An investment account has no transactions (Data::AccountKind).
    if (Database::instance().accountKindOf(accountId) == Data::AccountKind::Investment) {
        setStatus(StatusMessage::Level::Warning,
                  tr("⚠  An investment account has no transactions: pick a current or savings account."));
        return false;
    }
    // The rows get their suggestions in the worker thread (#52): a save now
    // would write them without.
    if (m_predicting) {
        setStatus(StatusMessage::Level::Warning,
                  tr("⚠  The category suggestions are not ready yet: save again in a moment"));
        return false;
    }

    // Snapshot the reconciliation result *before* writing anything — the
    // report should show what was actually checked at save time, not a
    // recomputation against a statement the user may have kept editing.
    const QVariantMap reconciliation = checkReconciliation(accountId);

    QVector<Data::Transaction> toSave;
    toSave.reserve(m_statement.transactions.size());
    for (const Data::ImportedTransaction& transaction : m_statement.transactions) {
        if (!transaction.included) {
            continue;
        }
        Data::Transaction row;
        row.accountId        = accountId;
        row.confirmationDate = transaction.confirmationDate;
        row.operationDate    = transaction.operationDate;
        row.name              = transaction.name;
        row.description      = transaction.description;
        row.bankReference    = transaction.bankReference;
        row.debit            = transaction.debit;
        row.credit           = transaction.credit;
        row.balanceAfter     = transaction.balanceAfter;
        row.category         = transaction.category;
        row.subcategory      = transaction.subcategory;
        // transaction.confidence is deliberately dropped here, not copied —
        // it's a review-screen-only hint (see Data::ImportedTransaction::
        // confidence), never persisted alongside the category/subcategory
        // it helped the user land on.
        row.sourceTemplate   = m_templateId;
        if (m_roundUps && transaction.roundUp) {
            row.roundUp = true;
            row.category.clear();
            row.subcategory.clear();
        }
        toSave.append(row);
    }

    // Auto-link: if this statement has a computable fingerprint, store it
    // for the chosen account (source "auto") unless it is already there —
    // future imports of the same account then auto-match.
    //
    // "Remember the start and end amount from the CSV" (product request) —
    // the statement's own declared balanceStart/balanceEnd become balance
    // checkpoints, same mechanism as manually-added ones, so both this import's own reconciliation-check-1 next
    // time and the Account History line chart have a real anchor even
    // before the user ever opens Manage Accounts to add one by hand.
    //
    // Rows, link and checkpoints go in one SQL transaction: a failure leaves
    // the database as it was, so a retry cannot store a row twice.
    //
    // A row that this account already has (same fingerprint — a re-import,
    // or a statement that overlaps an earlier one) is not saved again (#18).
    // The fingerprints come from the whole statement, before the filter: two
    // identical rows of it are two transactions (occurrence 1 and 2).
    const QStringList fingerprints = TransactionsTable::fingerprints(toSave);
    const QHash<QString, QDate> savedBefore = Database::instance().transactionFingerprints(accountId);
    QVector<Data::Transaction> newRows;
    newRows.reserve(toSave.size());
    int alreadySaved = 0;
    int reusedReferences = 0;
    for (qsizetype i = 0; i < toSave.size(); ++i) {
        const auto saved = savedBefore.constFind(fingerprints.at(i));
        if (saved != savedBefore.cend()) {
            ++alreadySaved;
            if (hasReusedReference(toSave.at(i), saved.value())) {
                ++reusedReferences;
                // No reference, amount or date in the log (#205).
                qWarning().noquote()
                    << QStringLiteral("[SnapshotImportController] row %1 not saved: a saved transaction has its "
                                      "bank reference and amount, but another operation date. See %2")
                           .arg(i + 1)
                           .arg(QLatin1String(TransactionsTable::kReusedReferenceIssueUrl));
            }
            continue;
        }
        Data::Transaction row = toSave.at(i);
        row.fingerprint = fingerprints.at(i);
        newRows.append(row);
    }

    const QString hash = accountTag();
    const QString legacyHash; // the forms of before v0.3.0 are gone (step 7)
    int inserted = 0;
    if (!Database::instance().saveImport(accountId, newRows, hash, statementCheckpointsToAdd(accountId),
                                         &inserted, legacyHash)) {
        setStatus(StatusMessage::Level::Danger, tr("⚠  Could not save the import. The app saved nothing. See the application log."));
        return false;
    }
    if (inserted != newRows.size()) {
        // Not expected (the filter above used the same fingerprints), but the
        // counts below must tell what the database has.
        qWarning() << "[SnapshotImportController] save: wrote" << inserted << "of" << newRows.size()
                   << "new rows; the others were already saved";
        alreadySaved += static_cast<int>(newRows.size()) - inserted;
    }

    buildImportReport(accountLabel, newRows, reconciliation);
    m_lastImportReport.insert(QStringLiteral("alreadySavedCount"), alreadySaved);
    m_lastImportReport.insert(QStringLiteral("reusedReferenceCount"), reusedReferences);
    m_lastImportReport.insert(QStringLiteral("reusedReferenceUrl"),
                              QLatin1String(TransactionsTable::kReusedReferenceIssueUrl));
    emit reportChanged();

    if (alreadySaved == 0) {
        setStatus(StatusMessage::Level::Success, tr("✓  Saved %1 of %2 transaction(s) to \"%3\"")
                       .arg(inserted)
                       .arg(m_statement.transactions.size())
                       .arg(accountLabel));
    } else if (inserted == 0) {
        setStatus(StatusMessage::Level::Success, tr("✓  Nothing new: the %1 transaction(s) of this statement are already saved in \"%2\"")
                       .arg(alreadySaved)
                       .arg(accountLabel));
    } else {
        setStatus(StatusMessage::Level::Success, tr("✓  Saved %1 new transaction(s) to \"%2\" — %3 already saved, not added again")
                       .arg(inserted)
                       .arg(accountLabel)
                       .arg(alreadySaved));
    }
    return true;
}

QVariantMap SnapshotImportController::checkReconciliation(int accountId) const
{
    QVariantMap result;
    result["available"] = m_hasParsed && !m_lastParseFailed && accountId >= 0;
    if (!result["available"].toBool()) {
        return result;
    }

    // A balance line that could not be read has no date (#44): the checks
    // that need it do not run, instead of counting it as 0.
    const bool hasDeclaredStart = m_statement.balanceStartDate.isValid();
    const bool hasDeclaredEnd = m_statement.balanceEndDate.isValid();
    const bool endAvailable = hasDeclaredStart && hasDeclaredEnd;
    result["hasDeclaredStart"] = hasDeclaredStart;
    result["endAvailable"] = endAvailable;

    // ── Check 1: declared start vs. our own last record before that date ──
    std::optional<Data::AccountBalanceCheckpoint> checkpoint;
    std::optional<Data::Transaction> priorTx;
    if (hasDeclaredStart) {
        checkpoint = Database::instance().latestCheckpointOnOrBefore(accountId, m_statement.balanceStartDate);
        priorTx = Database::instance().latestTransactionOnOrBefore(accountId, m_statement.balanceStartDate);
    }

    bool hasStartReference = false;
    double expectedStart = 0.0;
    QString startSourceLabel;
    QDate startSourceDate;
    // Prefer whichever reference is dated closer to (i.e. more recent
    // before) the statement's own start date — a checkpoint and a
    // transaction can both exist; the most recent one is the better
    // "what did we last know" answer. The date of the transaction is its
    // booking date: its balanceAfter is the balance after that day (#133).
    if (checkpoint.has_value() && (!priorTx.has_value() || checkpoint->date >= Data::bookingDate(*priorTx))) {
        hasStartReference = true;
        expectedStart = checkpoint->balance;
        startSourceLabel = tr("balance checkpoint");
        startSourceDate = checkpoint->date;
    } else if (priorTx.has_value()) {
        hasStartReference = true;
        expectedStart = priorTx->balanceAfter;
        startSourceLabel = tr("last recorded transaction");
        startSourceDate = Data::bookingDate(*priorTx);
    }

    result["hasStartReference"]   = hasStartReference;
    result["startSourceLabel"]    = startSourceLabel;
    result["startSourceDateText"] = Fmt::dateOrDash(startSourceDate);
    result["startDeclaredText"]   = hasDeclaredStart ? Fmt::money(m_statement.balanceStart) : QStringLiteral("—");
    result["startExpectedText"]   = hasStartReference ? Fmt::money(expectedStart) : QStringLiteral("—");
    // Whole cents (#33): a statement is exact to the cent, and a difference of
    // doubles is not (0.30 - 0.10 - 0.20 is not 0).
    const qint64 startDiffCents = Money::toCents(m_statement.balanceStart) - Money::toCents(expectedStart);
    result["startOk"]       = !hasStartReference || startDiffCents == 0;
    result["startDiffText"] = hasStartReference ? Fmt::money(Money::fromCents(startDiffCents), true) : QStringLiteral("—");

    // ── Check 2: declared start + kept (included) rows vs. declared end ────
    qint64 sumIncludedCents = 0;
    for (const Data::ImportedTransaction& transaction : m_statement.transactions) {
        if (transaction.included) {
            sumIncludedCents += Money::toCents(transaction.credit) - Money::toCents(transaction.debit);
        }
    }
    const qint64 computedEndCents = Money::toCents(m_statement.balanceStart) + sumIncludedCents;
    const qint64 endDiffCents = endAvailable ? Money::toCents(m_statement.balanceEnd) - computedEndCents : 0;

    result["endComputedText"] = endAvailable ? Fmt::money(Money::fromCents(computedEndCents)) : QStringLiteral("—");
    result["endDeclaredText"] = hasDeclaredEnd ? Fmt::money(m_statement.balanceEnd) : QStringLiteral("—");
    result["endDiffText"]     = endAvailable ? Fmt::money(Money::fromCents(endDiffCents), true) : QStringLiteral("—");
    result["endDiffCents"]    = endDiffCents; // for addReconciliationAdjustment()
    // Not checked is not a mismatch: no adjustment, no warning before the save.
    result["endOk"]           = !endAvailable || endDiffCents == 0;

    // ── Check 3: declared end vs. our first record after that date ─────────
    // The statements can come from the newest to the oldest: check 1 has then
    // no earlier record, and this one finds a statement that is missing.
    bool hasNextReference = false;
    qint64 nextCents = 0;
    QString nextSourceLabel;
    QDate nextSourceDate;
    if (hasDeclaredEnd) {
        const QDate end = m_statement.balanceEndDate;
        std::optional<Data::AccountBalanceCheckpoint> nextCheckpoint;
        for (const Data::AccountBalanceCheckpoint& candidate : Database::instance().loadBalanceCheckpoints(accountId)) {
            if (candidate.date > end && (!nextCheckpoint || candidate.date < nextCheckpoint->date)) {
                nextCheckpoint = candidate;
            }
        }
        QVector<Data::Transaction> laterRows;
        for (const Data::Transaction& row : Database::instance().transactionsForAccount(accountId)) {
            if (Data::bookingDate(row) > end) {
                laterRows.append(row);
            }
        }
        const Data::Transaction* nextRow = NetWorthCalc::firstBooked(laterRows);
        const qint64 openingCents = NetWorthCalc::openingCents(laterRows);
        // On the same day, a checkpoint can be the balance before the rows of
        // that day (the start of a statement) or after them (its end): the
        // balance before the first row counts when it continues this statement.
        const bool useRow = nextRow != nullptr
            && (!nextCheckpoint || Data::bookingDate(*nextRow) < nextCheckpoint->date
                || (Data::bookingDate(*nextRow) == nextCheckpoint->date
                    && openingCents == Money::toCents(m_statement.balanceEnd)));
        if (useRow) {
            hasNextReference = true;
            nextCents = openingCents;
            nextSourceLabel = tr("before the next recorded transaction");
            nextSourceDate = Data::bookingDate(*nextRow);
        } else if (nextCheckpoint) {
            hasNextReference = true;
            nextCents = Money::toCents(nextCheckpoint->balance);
            nextSourceLabel = tr("balance checkpoint");
            nextSourceDate = nextCheckpoint->date;
        }
    }
    const qint64 nextDiffCents = hasNextReference ? nextCents - Money::toCents(m_statement.balanceEnd) : 0;
    result["hasNextReference"]   = hasNextReference;
    result["nextSourceLabel"]    = nextSourceLabel;
    result["nextSourceDateText"] = Fmt::dateOrDash(nextSourceDate);
    result["nextExpectedText"]   = hasNextReference ? Fmt::money(Money::fromCents(nextCents)) : QStringLiteral("—");
    result["nextOk"]             = nextDiffCents == 0;
    result["nextDiffText"]       = hasNextReference ? Fmt::money(Money::fromCents(nextDiffCents), true) : QStringLiteral("—");

    // ── Rows of this statement that the account already has (#18) ─────────
    // save() skips them; the review screen can tell the user before saving.
    // Same fingerprints as save(): the included rows, in statement order.
    QVector<Data::Transaction> included;
    for (const Data::ImportedTransaction& transaction : m_statement.transactions) {
        if (!transaction.included) {
            continue;
        }
        Data::Transaction row;
        row.confirmationDate = transaction.confirmationDate;
        row.operationDate    = transaction.operationDate;
        row.description      = transaction.description;
        row.bankReference    = transaction.bankReference;
        row.debit            = transaction.debit;
        row.credit           = transaction.credit;
        row.balanceAfter     = transaction.balanceAfter;
        included.append(row);
    }
    const QHash<QString, QDate> savedBefore = Database::instance().transactionFingerprints(accountId);
    const QStringList fingerprints = TransactionsTable::fingerprints(included);
    int alreadySaved = 0;
    int reusedReferences = 0;
    for (qsizetype i = 0; i < included.size(); ++i) {
        const auto saved = savedBefore.constFind(fingerprints.at(i));
        if (saved != savedBefore.cend()) {
            ++alreadySaved;
            if (hasReusedReference(included.at(i), saved.value())) {
                ++reusedReferences;
            }
        }
    }
    result["alreadySavedCount"] = alreadySaved;
    result["reusedReferenceCount"] = reusedReferences;

    return result;
}

void SnapshotImportController::addReconciliationAdjustment(int accountId)
{
    const QVariantMap check = checkReconciliation(accountId);
    if (!check.value(QStringLiteral("available")).toBool() || check.value(QStringLiteral("endOk")).toBool()) {
        return; // nothing parsed, or already reconciled — nothing to add
    }

    // Declared end - computed end, in whole cents: the row has the exact gap.
    const double diff = Money::fromCents(check.value(QStringLiteral("endDiffCents")).toLongLong());
    static const QString kAdjustmentCategory = QStringLiteral("Reconciliation Adjustment");
    ensureCategoryExists(kAdjustmentCategory);

    Data::ImportedTransaction adjustment;
    adjustment.operationDate = m_statement.balanceEndDate.isValid() ? m_statement.balanceEndDate : m_statement.periodTo;
    adjustment.confirmationDate = adjustment.operationDate;
    adjustment.name = QStringLiteral("Reconciliation adjustment");
    adjustment.description = QStringLiteral(
        "Auto-added so the kept transactions match the statement's declared closing balance.");
    // diff > 0: declared end is HIGHER than what the kept rows add up to —
    // we're missing a credit. diff < 0: declared end is LOWER — missing a
    // debit.
    if (diff > 0.0) {
        adjustment.credit = diff;
        adjustment.debit  = 0.0;
    } else {
        adjustment.debit  = -diff;
        adjustment.credit = 0.0;
    }
    adjustment.balanceAfter = m_statement.balanceEnd;
    adjustment.category     = kAdjustmentCategory;
    adjustment.included     = true;

    m_statement.transactions.append(adjustment);
    // This row's category is set deliberately, not predicted — mark it so a
    // later refreshPredictions() can't relabel a reconciliation adjustment as
    // whatever merchant its synthetic description happens to look like.
    m_userEditedRows.insert(static_cast<int>(m_statement.transactions.size()) - 1);
    m_userCategoryRows.insert(static_cast<int>(m_statement.transactions.size()) - 1);
    emit statementChanged();
    setStatus(StatusMessage::Level::Success, tr("✓  Added a %1 adjustment transaction to match the declared closing balance")
                   .arg(Fmt::money(diff, true)));
}

void SnapshotImportController::ensureCategoryExists(const QString& name)
{
    const QVector<Data::Category> categories = Database::instance().loadCategories();
    for (const Data::Category& category : categories) {
        if (category.name.compare(name, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    // Neutral grey — matches the "Other" default category's color, since
    // this row isn't a spending/income category the user chose on purpose.
    Database::instance().addCategory(name, QStringLiteral("#6c7086"));
}

QVector<Data::AccountBalanceCheckpoint> SnapshotImportController::statementCheckpointsToAdd(int accountId) const
{
    const QVector<Data::AccountBalanceCheckpoint> existing = Database::instance().loadBalanceCheckpoints(accountId);
    QVector<Data::AccountBalanceCheckpoint> toAdd;
    const auto plan = [&](const QDate& date, double balance, const QString& note) {
        if (!date.isValid()) {
            return;
        }
        const auto sameDate = [&date](const Data::AccountBalanceCheckpoint& checkpoint) {
            return checkpoint.date == date;
        };
        if (std::any_of(existing.cbegin(), existing.cend(), sameDate) ||
            std::any_of(toAdd.cbegin(), toAdd.cend(), sameDate)) {
            return; // already have a checkpoint for this exact date — never overwritten automatically
        }
        Data::AccountBalanceCheckpoint checkpoint;
        checkpoint.accountId = accountId;
        checkpoint.date = date;
        checkpoint.balance = balance;
        checkpoint.note = note;
        toAdd.append(checkpoint);
    };
    plan(m_statement.balanceStartDate, m_statement.balanceStart,
         QStringLiteral("Auto — statement start"));
    plan(m_statement.balanceEndDate, m_statement.balanceEnd,
         QStringLiteral("Auto — statement end"));
    return toAdd;
}

void SnapshotImportController::buildImportReport(const QString& accountLabel, const QVector<Data::Transaction>& saved,
                                                   const QVariantMap& reconciliation)
{
    // Totals in whole cents (#33), given to QML in the unit of the account.
    qint64 totalIncomeCents = 0;
    qint64 totalExpenseCents = 0;
    // Category -> net total (credit - debit); Category -> Subcategory -> net total.
    QMap<QString, qint64> categoryTotals;
    QMap<QString, QMap<QString, qint64>> subcategoryTotals;

    for (const Data::Transaction& transaction : saved) {
        totalIncomeCents  += Money::toCents(transaction.credit);
        totalExpenseCents += Money::toCents(transaction.debit);

        const QString category    = transaction.roundUp ? tr("Round-ups (internal transfers)")
            : transaction.category.isEmpty() ? tr("Uncategorized") : transaction.category;
        const QString subcategory = transaction.subcategory.isEmpty() ? QStringLiteral("—") : transaction.subcategory;
        const qint64 net = Money::toCents(transaction.credit) - Money::toCents(transaction.debit);

        categoryTotals[category] += net;
        subcategoryTotals[category][subcategory] += net;
    }

    QVariantList byCategory;
    for (auto categoryIt = categoryTotals.constBegin(); categoryIt != categoryTotals.constEnd(); ++categoryIt) {
        QVariantList subcategories;
        const QMap<QString, qint64> subMap = subcategoryTotals.value(categoryIt.key());
        for (auto subIt = subMap.constBegin(); subIt != subMap.constEnd(); ++subIt) {
            const double total = Money::fromCents(subIt.value());
            subcategories.append(QVariantMap{
                { "subcategory", subIt.key() },
                { "totalText",   Fmt::money(total, true) },
                { "totalRaw",    total },
            });
        }
        const double total = Money::fromCents(categoryIt.value());
        byCategory.append(QVariantMap{
            { "category",      categoryIt.key() },
            { "totalText",     Fmt::money(total, true) },
            { "totalRaw",      total },
            { "subcategories", subcategories },
        });
    }
    const double totalIncome = Money::fromCents(totalIncomeCents);
    const double totalExpense = Money::fromCents(totalExpenseCents);

    m_lastImportReport = QVariantMap{
        { "accountLabel",      accountLabel },
        { "transactionCount",  saved.size() },
        { "totalIncomeText",   Fmt::money(totalIncome, true) },
        { "totalExpenseText",  Fmt::money(-totalExpense, true) },
        { "netChangeText",     Fmt::money(Money::fromCents(totalIncomeCents - totalExpenseCents), true) },
        { "byCategory",        byCategory },
        { "reconciliation",    reconciliation },
    };
}

void SnapshotImportController::setStatus(StatusMessage::Level level, const QString& msg)
{
    m_status.show(level, msg);
}
