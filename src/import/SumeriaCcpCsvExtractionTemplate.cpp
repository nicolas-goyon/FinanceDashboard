#include "SumeriaCcpCsvExtractionTemplate.h"
#include "db/tables/TransactionsTable.h"
#include "import/StatementSanitizer.h"
#include "models/ImportLog.h"
#include "models/ImportedStatement.h"
#include "utils/Money.h"

#include <QByteArray>
#include <QChar>
#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QLatin1Char>
#include <QLatin1String>
#include <QRegularExpression>
#include <QString>
#include <QStringConverter>
#include <QStringDecoder>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace {

using Data::ImportLogEntry;
using Data::LogLevel;

constexpr char16_t kDownwardsArrowWithCorner = 0x21B5; // ↵ (embedded-newline marker in log previews)
constexpr int kPreviewMaxChars = 200;                  // parse-log preview truncation length

constexpr qint64 kMaxFileBytes = 20LL * 1024 * 1024;    // a year of operations is well below 1 MB

// Transaction row column layout (see the format spec in this file's header comment).
constexpr int kExpectedColumnCount = 6;
constexpr int kColConfirmationDate = 0;
constexpr int kColOperationDate = 1;
constexpr int kColDescription = 2;
constexpr int kColDebit = 3;
constexpr int kColCredit = 4;
constexpr int kColBalanceAfter = 5;

// Windows-1252 bytes 0x80-0x9F as UTF-16. The other bytes are the same as in
// Latin-1. The five bytes that Windows-1252 leaves undefined (0x81, 0x8D,
// 0x8F, 0x90, 0x9D) stay the C1 control characters of the same value.
constexpr std::array<char16_t, 32> kWindows1252High = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

QString decodeWindows1252(const QByteArray& bytes)
{
    QString text;
    text.reserve(bytes.size());
    for (const char byte : bytes) {
        const auto value = static_cast<unsigned char>(byte);
        text += (value >= 0x80 && value <= 0x9F) ? QChar(kWindows1252High.at(value - 0x80))
                                                 : QChar(value);
    }
    return text;
}

// Decoding (#45). The bank exports UTF-8. A spreadsheet that saves the file
// again can write Windows-1252 (the "ANSI" code page of Western Windows): "€"
// is then the byte 0x80 and "é" the byte 0xE9, which are not valid UTF-8. Or
// it writes UTF-16, with a byte order mark. In this order:
//   1. a byte order mark gives the encoding (UTF-8, UTF-16 or UTF-32);
//   2. else UTF-8, when every byte is valid UTF-8;
//   3. else, when the text has a valid UTF-8 character other than ASCII (a
//      UTF-8 file with a few bad bytes), UTF-8, with U+FFFD for the bad bytes:
//      a Windows-1252 file almost never has a valid UTF-8 sequence;
//   4. else Windows-1252. Qt has no Windows-1252 decoder without ICU, so the
//      table above does it.
// Stateless: a sequence that the end of the file cuts is an error too. The
// decoder skips the byte order mark. `note` gets a sentence for the import log
// when the file is not plain UTF-8.
QString decodeStatementText(const QByteArray& bytes, QString& note)
{
    const std::optional<QStringConverter::Encoding> byteOrderMark = QStringConverter::encodingForData(bytes);
    const QStringConverter::Encoding encoding = byteOrderMark.value_or(QStringConverter::Utf8);
    QStringDecoder decoder(encoding, QStringConverter::Flag::Stateless);
    const QString text = decoder.decode(bytes);
    if (!decoder.hasError()) {
        return text;
    }
    const bool hasOtherThanAscii = std::any_of(text.cbegin(), text.cend(), [](QChar character) {
        return character.unicode() > 0x7F && character != QChar(QChar::ReplacementCharacter);
    });
    if (byteOrderMark.has_value() || hasOtherThanAscii) {
        // The messages of the import log are UI: translated (the context is the class name).
        note = QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate",
                                           "Some bytes of the file are not valid %1: they show as “�”. "
                                           "Check the names and the amounts.")
                   .arg(QLatin1String(QStringConverter::nameForEncoding(encoding)));
        return text;
    }
    note = QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The file is not UTF-8: it was read as Windows-1252.");
    return decodeWindows1252(bytes);
}

// ── One logical CSV record (row), possibly spanning several physical lines
//    when a quoted field — e.g. "Description and identifier" — contains
//    embedded newlines. See parseCsvRecords() below: we CANNOT split the
//    file into physical lines first and parse each independently, because a
//    quoted field's embedded '\n' would then land in the wrong "row".
struct CsvRecord {
    QStringList fields;
    int     startLine{1};  // 1-based physical line where this record began
    QString rawText;       // original text (may itself contain embedded newlines)
};

// ── Tokenizes the WHOLE file content into logical CSV records in one pass,
//    tracking quote state across the entire text (not line by line). A
//    newline only ends a record when it occurs outside an open quote;
//    inside quotes it becomes part of the field's text (multi-line
//    description). "" inside a quoted field is the standard escaped-quote.
// NOLINTNEXTLINE(readability-function-cognitive-complexity) — quote-aware,
// whole-file tokenizing genuinely needs this much branching in one pass (a quoted
// field can hold a line break, so the file cannot be read line by line); splitting
// it up risks breaking the embedded-newline/escaped-quote handling. Left as-is per product decision rather than refactored blind.
QVector<CsvRecord> parseCsvRecords(const QString& content)
{
    QVector<CsvRecord> records;
    QStringList fields;
    QString field;
    QString rawText;
    bool inQuotes = false;
    int line = 1;
    int recordStartLine = 1;

    auto endField = [&]() {
        fields << field;
        field.clear();
    };
    auto endRecord = [&]() {
        endField();
        records.append(CsvRecord{ fields, recordStartLine, rawText });
        fields.clear();
        rawText.clear();
        recordStartLine = line;
    };

    for (int i = 0; i < content.size(); ++i) {
        const QChar currentChar = content.at(i);
        rawText += currentChar;

        if (currentChar == QLatin1Char('\n')) {
            ++line;
            if (inQuotes) {
                field += currentChar; // embedded newline inside a quoted (multi-line) field
            } else {
                endRecord();
            }
            continue;
        }

        if (inQuotes) {
            if (currentChar == QLatin1Char('"')) {
                if (i + 1 < content.size() && content.at(i + 1) == QLatin1Char('"')) {
                    field += QLatin1Char('"'); // escaped quote
                    rawText += content.at(i + 1);
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field += currentChar;
            }
        } else {
            if (currentChar == QLatin1Char('"')) {
                inQuotes = true;
            } else if (currentChar == QLatin1Char(',')) {
                endField();
            } else {
                field += currentChar;
            }
        }
    }

    // Flush a trailing record that wasn't newline-terminated.
    if (!field.isEmpty() || !fields.isEmpty()) {
        endRecord();
    }

    return records;
}

// A field can carry an embedded newline (multi-line description) — collapse
// to single-line, whitespace-normalized text for display/matching/logging.
QString normalizeField(QString text)
{
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    text.replace(QLatin1Char('\r'), QLatin1Char(' '));
    return text.simplified();
}

// A reference line ("External ref.: …", "Internal ref.: …", "End-to-end
// ref.: …"): "ref", an optional ".", and ":". The label before it is not
// hardcoded: other labels are possible. See extractTransactionName() for why
// a "ref:" in free text ("Rent for March, ref: APT12") does not end the name.
bool isReferenceLine(const QString& line)
{
    static const QRegularExpression kRefLineRe(
        QStringLiteral("\\bref\\.?\\s*:"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return kRefLineRe.match(line).hasMatch();
}

// ── Transaction "name" extraction ────────────────────────────────────────
// Per product decision: the description field is multi-line, and how much
// of it is "the name" varies by transaction type — two real examples seen
// so far (the values below are made up):
//
//   Card payment 1234: SAMPLE STORE
//   External ref.: 123456789012345
//   Internal ref.: a1b2c3d4-0000-4000-8000-000000000001
//
//   Payment received from Sample Broker
//   "Dividend - Sample Corp"
//   Internal ref.: 0123456789ABCDEF0123456789ABCDEF
//
// ("External ref." isn't always present.) Both examples share the same
// shape: one or more free-text lines, followed by a block of "…ref.: …"
// lines that are never part of the name. So the rule is: the reference
// block is the run of reference lines at the END of the (raw,
// pre-normalizeField) description; take every line before it, and join them
// with a single space — one line for the card-payment example, two for the
// dividend one, with no per-transaction-type special-casing needed. A free
// text line with "ref:" in it ("Rent for March, ref: APT12") stays in the
// name when a line that is not a reference line comes after it (#46). If a future real
// example needs different handling, verify against a real file first (see
// the note at the top of this file) before
// changing this rule. The full description (all lines, refs included) is
// unaffected — still stored via normalizeField() as before.
//
// When every line looks like a reference line ("Transfer ref: rent March"
// then "Internal ref.: …", or only "Internal ref.: …"), the rule gives no
// name: the name is then the first line, never empty or null when the
// description has text (#46).
//
// Defensively collapses any doubled CSV-escaped quote ("" -> ") that
// might still be present in the extracted name — parseCsvRecords() already
// unescapes "" -> " while a field is being tokenized, so this is normally a
// no-op, but the dividend example above is exactly the kind of nested-quote
// content this is here to guard against if a real file ever parses
// differently than expected.
QString extractTransactionName(const QString& rawDescription)
{
    QStringList lines;
    for (const QString& rawLine : rawDescription.split(QLatin1Char('\n'))) {
        const QString line = rawLine.trimmed();
        if (!line.isEmpty()) {
            lines << line;
        }
    }
    qsizetype referenceBlock = lines.size();
    while (referenceBlock > 0 && isReferenceLine(lines.at(referenceBlock - 1))) {
        --referenceBlock; // this line and everything after it is the reference block, never the name
    }
    QStringList nameLines = lines.mid(0, referenceBlock);
    if (nameLines.isEmpty() && !lines.isEmpty()) {
        nameLines << lines.first();
    }

    QString name = nameLines.join(QLatin1Char(' '));
    name.replace(QStringLiteral("\"\""), QStringLiteral("\""));
    // Never a null string: a null QString is bound as SQL NULL (#16).
    return name.isEmpty() ? QStringLiteral("") : name.simplified();
}

// Single-line, truncated preview of a (possibly multi-line) raw record, for
// the parse log — embedded newlines are shown as "↵" so multi-line
// descriptions are still recognizable as such when debugging.
// The log popup is UI: the preview shows no identifier either (#202). The
// header values are not known here, so only the patterns of
// StatementSanitizer::clean() apply.
QString previewRawText(const CsvRecord& rec)
{
    QString text = StatementSanitizer::clean(rec.rawText.trimmed());
    text.replace(QLatin1Char('\n'), QChar(kDownwardsArrowWithCorner));
    text.replace(QLatin1Char('\r'), QString());
    if (text.size() > kPreviewMaxChars) {
        text = text.left(kPreviewMaxChars) + QStringLiteral("…");
    }
    return text;
}

// ── Amount parser — "1 234.56 €", "1234,56", "-86.40", "1.234,56" ──────────
// Whitespace (no-break spaces too) and the euro sign are removed. The decimal
// separator is the last "." or "," when one or two digits follow it. The
// other separator groups thousands: one kind only, a first group of 1 to 3
// digits that does not start with 0, then groups of exactly 3 digits — so
// "1,234" is 1234, and "1.2.3", "1,,5" or "0,123" are refused. Anything else
// — letters, "nan", "inf", an exponent — is refused too (#32), and so is an
// amount larger than Money::kMaxAmount, which the app cannot store (#33):
// then `tooLarge`, when not null, is set to true.
bool parseAmount(const QString& raw, double& outValue, bool* tooLarge = nullptr)
{
    if (tooLarge != nullptr) {
        *tooLarge = false;
    }
    QString compact;
    compact.reserve(raw.size());
    for (const QChar c : raw) {
        if (!c.isSpace() && c != QChar(L'€')) { // isSpace(): also U+00A0, U+202F
            compact.append(c);
        }
    }
    static const QRegularExpression kShape(QStringLiteral("^[+-]?[0-9][0-9.,]*$"));
    if (!kShape.match(compact).hasMatch()) {
        return false;
    }

    const qsizetype separator = std::max(compact.lastIndexOf(QLatin1Char('.')),
                                         compact.lastIndexOf(QLatin1Char(',')));
    const qsizetype decimals = separator < 0 ? 0 : compact.size() - separator - 1;
    const bool hasDecimals = decimals == 1 || decimals == 2;
    QString integer = hasDecimals ? compact.left(separator) : compact;
    QString sign;
    if (integer.startsWith(QLatin1Char('+')) || integer.startsWith(QLatin1Char('-'))) {
        sign = integer.left(1);
        integer.remove(0, 1);
    }
    const bool hasDot = integer.contains(QLatin1Char('.'));
    const bool hasComma = integer.contains(QLatin1Char(','));
    if (hasDot && hasComma) {
        return false; // two kinds of thousands separator
    }
    if (hasDot || hasComma) {
        const QChar group = hasDot ? QLatin1Char('.') : QLatin1Char(',');
        if (hasDecimals && group == compact.at(separator)) {
            return false; // the same separator for thousands and decimals
        }
        const QStringList groups = integer.split(group);
        const QString& first = groups.first();
        if (first.isEmpty() || first.size() > 3 || first.startsWith(QLatin1Char('0'))) {
            return false;
        }
        for (qsizetype i = 1; i < groups.size(); ++i) {
            if (groups.at(i).size() != 3) {
                return false;
            }
        }
        integer.remove(group);
    }
    const QString number = sign + integer + (hasDecimals ? QLatin1Char('.') + compact.mid(separator + 1) : QString());

    bool success = false;
    const double parsed = number.toDouble(&success);
    if (!success || !std::isfinite(parsed)) {
        return false;
    }
    if (!Money::isValid(parsed)) {
        if (tooLarge != nullptr) {
            *tooLarge = true;
        }
        return false;
    }
    outValue = parsed;
    return true;
}

QDate parseStatementDate(const QString& raw)
{
    // Month, day, year: the spec writes it MM/DD/YYYY (Qt format MM/dd/yyyy).
    return QDate::fromString(raw.trimmed(), QStringLiteral("MM/dd/yyyy"));
}

// Row dates have no year ("MM/dd"). The year is the one that puts the date in
// [periodFrom − 31 days, periodTo] (#30): a December row of a statement that
// starts in January is from the year before, and a January row of a statement
// that starts in December is from the year after. When two years fit (a
// period of 11 months or more), the later one wins: a date in the period
// itself is more likely than one in the 31 days before it. The year is added
// to the text before it is parsed, so that 29 February is checked against a
// real year (#31). Returns an invalid date when no year fits.
QDate parseStatementDateNoYear(const QString& raw, const QDate& periodFrom, const QDate& periodTo)
{
    if (!periodFrom.isValid() || !periodTo.isValid()) {
        return {};
    }
    const QString monthDay = raw.trimmed();
    const QDate earliest = periodFrom.addDays(-31);
    for (int year = periodTo.year(); year >= earliest.year(); --year) {
        const QDate date = QDate::fromString(QStringLiteral("%1/%2").arg(monthDay).arg(year),
                                             QStringLiteral("MM/dd/yyyy"));
        if (date.isValid() && date >= earliest && date <= periodTo) {
            return date;
        }
    }
    return {};
}

// True when the statement lists its rows from the newest to the oldest. The
// running balances tell it: a row's balance is then the one of the row BELOW it
// plus its own amount. The dates alone cannot order the rows of one day.
bool isNewestFirst(const QVector<Data::ImportedTransaction>& rows)
{
    const auto net = [](const Data::ImportedTransaction& row) { return Money::toCents(row.credit) - Money::toCents(row.debit); };
    int oldestFirst = 0;
    int newestFirst = 0;
    for (qsizetype i = 1; i < rows.size(); ++i) {
        const Data::ImportedTransaction& above = rows.at(i - 1);
        const Data::ImportedTransaction& below = rows.at(i);
        const qint64 step = Money::toCents(below.balanceAfter) - Money::toCents(above.balanceAfter);
        oldestFirst += step == net(below) ? 1 : 0;
        newestFirst += -step == net(above) ? 1 : 0;
    }
    return newestFirst > oldestFirst;
}

} // namespace

// NOLINTNEXTLINE(readability-function-cognitive-complexity) — the row-level
// parsing loop (multi-line records, metadata lines, per-field validation,
// per-row log entries) has many cases;
// splitting it up risks breaking one of the subtle ones (embedded newlines, "" escaping, MM/dd/yyyy dates). Left as-is per
// product decision rather than refactored blind.
bool SumeriaCcpCsvExtractionTemplate::parse(const QString& filePath,
                                             Data::ImportedStatement& outStatement,
                                             QVector<ImportLogEntry>& outLog) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not open file: %1").arg(file.errorString()), QString() });
        return false;
    }

    // Checked before the read: a file chosen by mistake must not fill the memory (#175).
    if (file.size() > kMaxFileBytes) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The file is larger than %1 MB: it is not a bank statement")
                .arg(kMaxFileBytes / (1024 * 1024)), QString() });
        return false;
    }

    QString encodingNote;
    const QString content = decodeStatementText(file.readAll(), encodingNote);
    if (!encodingNote.isEmpty()) {
        outLog.append(ImportLogEntry{ LogLevel::Warning, 0, encodingNote, QString() });
    }

    if (content.trimmed().isEmpty()) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "File is empty"), QString() });
        return false;
    }

    // Whole-file, quote-aware tokenization — NOT line-by-line. A physical
    // readLine() pass would split a quoted multi-line description across
    // several bogus "rows" and corrupt everything after it.
    const QVector<CsvRecord> records = parseCsvRecords(content);

    if (records.isEmpty()) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "File is empty"), QString() });
        return false;
    }

    // ── 1. Locate the transaction header row (record containing both
    //    "confirmation date" and "operation date", case-insensitive) ─────────
    int headerRecordIndex = -1;
    for (int i = 0; i < records.size(); ++i) {
        const QString lower = records.at(i).fields.join(QLatin1Char(',')).toLower();
        if (lower.contains(QLatin1String("confirmation date")) &&
            lower.contains(QLatin1String("operation date"))) {
            headerRecordIndex = i;
            break;
        }
    }

    if (headerRecordIndex < 0) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not find the transaction header row "
                            "(expected a line mentioning \"Confirmation date\" "
                            "and \"Operation date\") — is this the right template?"),
            QString() });
        return false;
    }

    // ── 2. Parse the metadata block (everything before the header row) ─────
    static const QRegularExpression kPeriodRe(
        QStringLiteral("From\\s+(\\d{2}/\\d{2}/\\d{4})\\s+to\\s+(\\d{2}/\\d{2}/\\d{4})"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kBalanceLabelRe(
        QStringLiteral("Account balance on\\s+(\\d{2}/\\d{2}/\\d{4})"),
        QRegularExpression::CaseInsensitiveOption);

    int balanceLinesSeen = 0;

    for (int i = 0; i < headerRecordIndex; ++i) {
        const CsvRecord& rec = records.at(i);
        const QString label = normalizeField(rec.fields.value(0));
        if (label.isEmpty()) {
            continue;
        }

        const QString value = rec.fields.size() > 1
                             ? normalizeField(rec.fields.mid(1).join(QLatin1Char(',')))
                             : QString();
        const QString labelLower = label.toLower();

        // Accent-insensitive-ish match: accept both "Prénom" and "Prenom". The
        // "é" is the escape \u00e9 in a QStringLiteral: QLatin1String would
        // read the two UTF-8 bytes of the source as two Latin-1 characters
        // (#43).
        if (labelLower.contains(QStringLiteral("pr\u00e9nom")) || labelLower.contains(QLatin1String("prenom"))) {
            outStatement.accountHolderName = value;
        } else if (labelLower == QLatin1String("account name")) {
            outStatement.accountName = value;
        } else if (labelLower == QLatin1String("client code")) {
            outStatement.clientCode = value;
        } else if (labelLower == QLatin1String("account number")) {
            outStatement.accountNumber = value;
        } else if (labelLower == QLatin1String("iban")) {
            outStatement.iban = QString(value).remove(QLatin1Char(' '));
        } else if (labelLower == QLatin1String("bic")) {
            outStatement.bic = value;
        } else if (labelLower == QLatin1String("period")) {
            const QRegularExpressionMatch match = kPeriodRe.match(value);
            if (match.hasMatch()) {
                outStatement.periodFrom = parseStatementDate(match.captured(1));
                outStatement.periodTo   = parseStatementDate(match.captured(2));
            }
        } else {
            const QRegularExpressionMatch match = kBalanceLabelRe.match(label);
            if (match.hasMatch()) {
                // The place of the line tells start or end: count it before
                // its amount is read, so that a start line that cannot be read
                // does not make the end line the start balance (#44).
                const int balanceLine = balanceLinesSeen++;
                if (balanceLine > 1) {
                    outLog.append(ImportLogEntry{ LogLevel::Info, rec.startLine,
                        QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Extra \"Account balance on\" line ignored (only 2 expected)"), previewRawText(rec) });
                    continue;
                }
                double amount = 0.0;
                if (!parseAmount(value, amount)) {
                    outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                        balanceLine == 0 ? QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not read the amount of the start balance")
                                         : QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not read the amount of the end balance"),
                        previewRawText(rec) });
                    continue;
                }
                const QDate date = parseStatementDate(match.captured(1));
                if (balanceLine == 0) {
                    outStatement.balanceStartDate = date;
                    outStatement.balanceStart = amount;
                } else {
                    outStatement.balanceEndDate = date;
                    outStatement.balanceEnd = amount;
                }
            }
            // Unrecognized metadata lines are silently ignored — not every
            // export necessarily has exactly this header set.
        }
    }

    // The row dates have no year: without a valid period, no row date can be
    // read (#30).
    if (!outStatement.periodFrom.isValid() || !outStatement.periodTo.isValid() ||
        outStatement.periodFrom > outStatement.periodTo) {
        outLog.append(ImportLogEntry{ LogLevel::Error, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not read the statement period (a \"Period\" line \"From MM/dd/yyyy to "
                           "MM/dd/yyyy\"). The row dates have no year, so they cannot be read without it."),
            QString() });
        return false;
    }
    if (outStatement.periodFrom.addDays(-31).daysTo(outStatement.periodTo) >= 365) {
        outLog.append(ImportLogEntry{ LogLevel::Warning, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The statement period is 11 months or longer, so a row date (MM/dd, no year) can "
                           "fit two years: the later one is used. Check the dates of the oldest rows."),
            QString() });
    }

    if (balanceLinesSeen < 2) {
        outLog.append(ImportLogEntry{ LogLevel::Warning, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Expected 2 \"Account balance on\" lines, found %1").arg(balanceLinesSeen),
            QString() });
    }

    // ── 3. Parse transaction rows (everything after the header row) ────────
    // The identifiers of the header, removed wherever a row repeats them.
    const QStringList secrets = {outStatement.accountHolderName, outStatement.clientCode,
                                 outStatement.accountNumber, outStatement.iban, outStatement.bic};
    int parsedCount = 0;
    for (int i = headerRecordIndex + 1; i < records.size(); ++i) {
        const CsvRecord& rec = records.at(i);
        if (rec.fields.join(QString()).trimmed().isEmpty()) {
            continue; // blank line
        }

        if (rec.fields.size() < kExpectedColumnCount) {
            outLog.append(ImportLogEntry{ LogLevel::Error, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Expected 6 columns, found %1 — row skipped").arg(rec.fields.size()),
                previewRawText(rec) });
            continue;
        }

        const QDate confirmationDate = parseStatementDateNoYear(rec.fields.at(kColConfirmationDate),
                                                                outStatement.periodFrom, outStatement.periodTo);
        const QDate operationDate    = parseStatementDateNoYear(rec.fields.at(kColOperationDate),
                                                                outStatement.periodFrom, outStatement.periodTo);
        if (!confirmationDate.isValid() && !operationDate.isValid()) {
            outLog.append(ImportLogEntry{ LogLevel::Error, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not parse either date on this row — row skipped"), previewRawText(rec) });
            continue;
        }
        // One date only: say which one was not used (an empty cell is not
        // reported — there is nothing to read).
        if (!operationDate.isValid() && !rec.fields.at(kColOperationDate).trimmed().isEmpty()) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The operation date of this row is not in the statement period (from 31 days "
                               "before its start to its end) or cannot be read: the confirmation date is used"),
                previewRawText(rec) });
        }
        if (!confirmationDate.isValid() && !rec.fields.at(kColConfirmationDate).trimmed().isEmpty()) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The confirmation date of this row is not in the statement period (from 31 "
                               "days before its start to its end) or cannot be read: it is left empty"),
                previewRawText(rec) });
        }

        double debit       = 0.0;
        double credit      = 0.0;
        double balanceAfter = 0.0;
        bool debitTooLarge = false;
        bool creditTooLarge = false;
        const bool hasDebit  = parseAmount(rec.fields.at(kColDebit), debit, &debitTooLarge);
        const bool hasCredit = parseAmount(rec.fields.at(kColCredit), credit, &creditTooLarge);
        if (debitTooLarge || creditTooLarge) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "An amount of this row is larger than 10^13: the app cannot store it — row skipped"),
                previewRawText(rec) });
            continue;
        }
        if (!hasDebit && !hasCredit) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Row has neither a debit nor a credit amount — row skipped"), previewRawText(rec) });
            continue;
        }
        if (hasDebit && hasCredit) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Row has both a debit and a credit amount — kept both, please check"), previewRawText(rec) });
        }
        if (!parseAmount(rec.fields.at(kColBalanceAfter), balanceAfter)) {
            outLog.append(ImportLogEntry{ LogLevel::Warning, rec.startLine,
                QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "Could not parse the running balance for this row"), previewRawText(rec) });
        }

        // The privacy rule (#202): name and description leave this template
        // without any bank identifier. The bank reference is read from the
        // raw text first and kept in memory only, for the fingerprint.
        const QString& rawDescription = rec.fields.at(kColDescription);
        Data::ImportedTransaction transaction;
        transaction.confirmationDate = confirmationDate;
        transaction.operationDate    = operationDate.isValid() ? operationDate : confirmationDate;
        transaction.bankReference    = TransactionsTable::bankReference(normalizeField(rawDescription));
        transaction.name             = StatementSanitizer::clean(extractTransactionName(rawDescription), secrets);
        transaction.description      = StatementSanitizer::cleanDescription(rawDescription, secrets);
        transaction.debit              = std::abs(debit);
        transaction.credit             = std::abs(credit);
        transaction.balanceAfter       = balanceAfter;
        // The template sets no category: category, subcategory and
        // confidence keep their defaults (empty, 0.0). SnapshotImportController
        // fills them after the parse, with Predict::CategoryPredictor.
        outStatement.transactions.append(transaction);
        ++parsedCount;
    }

    // The app keeps the rows in booking order: the order of two rows of one day
    // is their order in the statement, and the balance before the first row of
    // an account comes from it (NetWorthCalc::openingCents()).
    if (isNewestFirst(outStatement.transactions)) {
        std::reverse(outStatement.transactions.begin(), outStatement.transactions.end());
        outLog.append(ImportLogEntry{ LogLevel::Info, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "The statement lists the newest operation first: the app put the "
                           "rows in the order of the dates"), QString() });
    }

    if (parsedCount == 0) {
        outLog.append(ImportLogEntry{ LogLevel::Warning, 0,
            QCoreApplication::translate("SumeriaCcpCsvExtractionTemplate", "No transaction rows were parsed"), QString() });
    }

    return true;
}
