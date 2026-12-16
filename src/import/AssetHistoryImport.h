#ifndef FINANCEDASHBOARD_IMPORT_ASSETHISTORYIMPORT_H
#define FINANCEDASHBOARD_IMPORT_ASSETHISTORYIMPORT_H

#include "models/Investment.h"

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

// ── AssetHistoryImport ───────────────────────────────────────────────────────
//
// The bulk import of the history of an investment account: many buys, sells
// and price updates in one step, from a CSV file or from rows pasted from a
// spreadsheet. Qt Core only: InvestmentsController shows the preview, and
// Database::importAssetOperations() saves the accepted rows.
//
// The text: one operation on each line, the columns separated by a tab, a
// semicolon or a comma (the first of these that the first line contains).
// A field can be in double quotes ("a; b", "" for one quote).
//
//   date ; asset ; operation ; quantity ; unit price [; fees [; category]]
//
//   - date: 2024-03-15, 15/03/2024, 15/03/24, 15-03-2024 or 15.03.2024;
//   - operation: buy / achat / A, sell / vente / V, or price / cours (a price
//     update: the quantity and the fees are not read);
//   - numbers: "1234.5", "1 234,56", "1.234,56", "1,234.56", "12,50 €";
//     an empty fee is 0; a negative quantity of a sell is read as positive.
//
// The first line is a header when its first field is not a date. The header
// gives the order of the columns (French or English names, any order, other
// columns are not read); without a header, the order above is used.
//
// plan() then compares the rows with the assets of the account: it finds the
// new assets, the rows that the account already has (a second import of the
// same file adds nothing), and the sells of more units than the asset has.
namespace AssetHistoryImport {

struct Row {
    int     line = 0;     // 1-based line of the text
    QDate   date;
    QString assetName;    // trimmed
    QString category;     // trimmed, may be empty
    Data::AssetOperationKind kind = Data::AssetOperationKind::Buy;
    double  quantity = 0; // rounded (InvestmentCalc), 0 for a price
    double  unitPrice = 0;
    double  fees = 0;     // 0 for a price
    QString error;        // empty when the row can be imported
};

struct Parsed {
    QVector<Row> rows;     // the lines with text, in the order of the text
    bool hasHeader = false;
    QString error;         // the whole text is refused (no column for the date…)
};

[[nodiscard]] Parsed parse(const QString& text);

// A number of a file: spaces and currency signs removed; when the text has
// "." and ",", the last one is the decimal separator. Empty is 0.
[[nodiscard]] bool parseNumber(const QString& text, double& value);
// A date of a file (the forms above). Invalid when it is not one.
[[nodiscard]] QDate parseDate(const QString& text);

enum class Status : std::uint8_t {
    New,       // will be added
    Duplicate, // the account already has this operation: not added again
    Error,     // Row::error, or the error of plan()
};

struct PlannedRow {
    Row     row;
    Status  status = Status::New;
    bool    newAsset = false; // the asset does not exist in the account yet
    QString message;          // the error, or empty
};

struct Plan {
    QVector<PlannedRow> rows; // the order of Parsed::rows
    QStringList newAssets;    // the names, in the order of the text
    int newCount = 0;
    int duplicateCount = 0;
    int errorCount = 0;
};

// `existing`: the assets of the account, with their operations.
[[nodiscard]] Plan plan(const Parsed& parsed, const QVector<Data::InvestmentAsset>& existing);

} // namespace AssetHistoryImport

#endif // FINANCEDASHBOARD_IMPORT_ASSETHISTORYIMPORT_H
