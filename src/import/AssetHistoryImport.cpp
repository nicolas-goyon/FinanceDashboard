#include "AssetHistoryImport.h"

#include "calc/InvestmentCalc.h"
#include "utils/Money.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <utility>

namespace AssetHistoryImport {

namespace {

constexpr int kNewIdBase = 1000000000; // ids of the imported rows in the units check
constexpr double kPriceScale = 1e6;    // InvestmentCalc::kPriceDecimals

enum Column : std::uint8_t { Date, Asset, Kind, Quantity, UnitPrice, Fees, Category, ColumnCount };

// Lower case, no accents, every other sign a space: "Prix unitaire (€)" →
// "prix unitaire".
QString normalized(const QString& text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D).toLower();
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c.category() == QChar::Mark_NonSpacing) {
            continue;
        }
        out.append(c.isLetterOrNumber() ? c : QLatin1Char(' '));
    }
    return out.simplified();
}

// The column of a header name; -1 when the column is not read.
int columnOf(const QString& header)
{
    static const QVector<std::pair<int, QStringList>> names = {
        {Date, {"date", "jour", "date operation", "date d operation", "trade date", "date de l operation"}},
        {Asset, {"actif", "asset", "nom", "name", "titre", "libelle", "produit", "instrument", "isin",
                 "ticker", "symbole", "symbol", "support"}},
        {Kind, {"operation", "type", "sens", "action", "side", "transaction", "type d operation", "nature"}},
        {Quantity, {"quantite", "quantity", "qty", "qte", "nombre", "nb", "parts", "units", "shares"}},
        {UnitPrice, {"prix", "price", "prix unitaire", "unit price", "cours", "pu", "prix d execution"}},
        {Fees, {"frais", "fees", "fee", "commission", "commissions", "courtage"}},
        {Category, {"categorie", "category"}},
    };
    const QString name = normalized(header);
    if (name.isEmpty()) {
        return -1;
    }
    for (const auto& [column, list] : names) {
        if (list.contains(name)) {
            return column;
        }
    }
    // "Date de valeur", "Prix (EUR)", "Quantité exécutée"…
    for (const auto& [column, list] : names) {
        for (const QString& n : list) {
            if (name.startsWith(n + QLatin1Char(' '))) {
                return column;
            }
        }
    }
    return -1;
}

// False when `text` is not an operation.
bool kindOf(const QString& text, Data::AssetOperationKind& kind)
{
    static const QStringList buys = {"buy", "achat", "a", "b", "acheter", "purchase", "souscription", "achat comptant"};
    static const QStringList sells = {"sell", "vente", "v", "s", "vendre", "rachat", "vente comptant"};
    static const QStringList prices = {"price", "cours", "prix", "valeur", "valorisation"};
    const QString word = normalized(text);
    if (buys.contains(word) || word.startsWith(QLatin1String("achat "))) {
        kind = Data::AssetOperationKind::Buy;
        return true;
    }
    if (sells.contains(word) || word.startsWith(QLatin1String("vente "))) {
        kind = Data::AssetOperationKind::Sell;
        return true;
    }
    if (prices.contains(word)) {
        kind = Data::AssetOperationKind::Price;
        return true;
    }
    return false;
}

QChar separatorOf(const QString& line)
{
    if (line.contains(QLatin1Char('\t'))) {
        return QLatin1Char('\t');
    }
    if (line.contains(QLatin1Char(';'))) {
        return QLatin1Char(';');
    }
    return QLatin1Char(',');
}

// The fields of one line; a field in double quotes can hold the separator.
QStringList splitLine(const QString& line, QChar separator)
{
    QStringList fields;
    QString field;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (quoted) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                    field.append(c);
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field.append(c);
            }
        } else if (c == QLatin1Char('"') && field.trimmed().isEmpty()) {
            field.clear();
            quoted = true;
        } else if (c == separator) {
            fields.append(field.trimmed());
            field.clear();
        } else {
            field.append(c);
        }
    }
    fields.append(field.trimmed());
    return fields;
}

QString key(const QString& assetName)
{
    return assetName.trimmed().toCaseFolded();
}

qint64 priceKey(double price)
{
    return std::llround(price * kPriceScale);
}

bool sameOperation(const Data::AssetOperation& op, const Row& row)
{
    if (op.date != row.date || op.kind != row.kind || priceKey(op.unitPrice) != priceKey(row.unitPrice)) {
        return false;
    }
    if (row.kind == Data::AssetOperationKind::Price) {
        return true;
    }
    return InvestmentCalc::toUnits(op.quantity) == InvestmentCalc::toUnits(row.quantity)
        && Money::toCents(op.fees) == Money::toCents(row.fees);
}

} // namespace

bool parseNumber(const QString& text, double& value)
{
    QString clean;
    clean.reserve(text.size());
    for (const QChar c : text) {
        if (c.isSpace() || c == QChar(0x202F) || c == QChar(0x00A0) || c == QChar(0x2019) || c == QLatin1Char('\'')
            || c.category() == QChar::Symbol_Currency) {
            continue;
        }
        clean.append(c);
    }
    for (const QString& code : {QStringLiteral("EUR"), QStringLiteral("USD"), QStringLiteral("GBP"), QStringLiteral("CHF")}) {
        clean.remove(code, Qt::CaseInsensitive);
    }
    if (clean.isEmpty()) {
        value = 0.0;
        return true;
    }
    const qsizetype dot = clean.lastIndexOf(QLatin1Char('.'));
    const qsizetype comma = clean.lastIndexOf(QLatin1Char(','));
    if (dot >= 0 && comma >= 0) {
        // "1.234,56" or "1,234.56": the last one is the decimal separator.
        const QChar group = dot > comma ? QLatin1Char(',') : QLatin1Char('.');
        clean.remove(group);
    }
    clean.replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    value = QLocale::c().toDouble(clean, &ok);
    return ok && std::isfinite(value);
}

QDate parseDate(const QString& text)
{
    const QString t = text.trimmed();
    QDate date = QDate::fromString(t.left(10), Qt::ISODate);
    if (date.isValid()) {
        return date;
    }
    QString dmy = t.section(QLatin1Char(' '), 0, 0);
    dmy.replace(QLatin1Char('-'), QLatin1Char('/')).replace(QLatin1Char('.'), QLatin1Char('/'));
    date = QDate::fromString(dmy, QStringLiteral("d/M/yyyy"));
    if (date.isValid()) {
        return date;
    }
    date = QDate::fromString(dmy, QStringLiteral("d/M/yy"));
    if (date.isValid() && date.year() < 2000) {
        date = date.addYears(100); // "15/03/24": 2024, not 1924
    }
    return date;
}

Parsed parse(const QString& text)
{
    Parsed parsed;
    QStringList lines = text.split(QLatin1Char('\n'));
    if (!lines.isEmpty() && lines.first().startsWith(QChar(0xFEFF))) {
        lines.first().remove(0, 1); // the byte order mark of a UTF-8 file
    }

    int first = 0;
    while (first < lines.size() && lines.at(first).trimmed().isEmpty()) {
        ++first;
    }
    if (first >= lines.size()) {
        parsed.error = QCoreApplication::translate("AssetHistoryImport", "The text has no operation.");
        return parsed;
    }
    const QChar separator = separatorOf(lines.at(first));

    // The columns: the header, or the default order.
    QVector<int> indexOf(ColumnCount, -1);
    const QStringList firstFields = splitLine(lines.at(first), separator);
    parsed.hasHeader = std::none_of(firstFields.cbegin(), firstFields.cend(),
                                    [](const QString& f) { return parseDate(f).isValid(); });
    if (parsed.hasHeader) {
        for (int i = 0; i < firstFields.size(); ++i) {
            const int column = columnOf(firstFields.at(i));
            if (column >= 0 && indexOf[column] < 0) {
                indexOf[column] = i;
            }
        }
        QStringList missing;
        if (indexOf[Date] < 0) { missing << QCoreApplication::translate("AssetHistoryImport", "date"); }
        if (indexOf[Asset] < 0) { missing << QCoreApplication::translate("AssetHistoryImport", "asset"); }
        if (indexOf[Kind] < 0) { missing << QCoreApplication::translate("AssetHistoryImport", "operation"); }
        if (indexOf[UnitPrice] < 0) { missing << QCoreApplication::translate("AssetHistoryImport", "unit price"); }
        if (!missing.isEmpty()) {
            parsed.error = QCoreApplication::translate("AssetHistoryImport", "The first line is a header, but it has no column for: %1.")
                               .arg(missing.join(QStringLiteral(", ")));
            return parsed;
        }
        ++first;
    } else {
        for (int c = 0; c < ColumnCount; ++c) {
            indexOf[c] = c;
        }
    }

    for (int i = first; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const QStringList fields = splitLine(line, separator);
        const auto field = [&](int column) {
            const int index = indexOf.at(column);
            return index >= 0 && index < fields.size() ? fields.at(index) : QString();
        };
        Row row;
        row.line = i + 1;
        row.date = parseDate(field(Date));
        row.assetName = field(Asset).simplified();
        row.category = field(Category).simplified();
        const bool hasKind = kindOf(field(Kind), row.kind);
        const bool isPrice = hasKind && row.kind == Data::AssetOperationKind::Price;
        double quantity = 0;
        double unitPrice = 0;
        double fees = 0;
        const bool quantityOk = isPrice || parseNumber(field(Quantity), quantity);
        const bool priceOk = parseNumber(field(UnitPrice), unitPrice);
        const bool feesOk = isPrice || parseNumber(field(Fees), fees);
        if (hasKind && row.kind == Data::AssetOperationKind::Sell && quantity < 0) {
            quantity = -quantity; // some brokers write the sells as negative quantities
        }
        row.quantity = isPrice ? 0.0 : InvestmentCalc::roundQuantity(quantity);
        row.unitPrice = InvestmentCalc::roundPrice(std::abs(unitPrice));
        row.fees = isPrice ? 0.0 : Money::roundToCents(std::abs(fees));

        if (!row.date.isValid()) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "The date \"%1\" is not valid.").arg(field(Date));
        } else if (row.assetName.isEmpty()) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "The name of the asset is empty.");
        } else if (!hasKind) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "The operation \"%1\" is not a buy, a sell or a price.").arg(field(Kind));
        } else if (!quantityOk || !priceOk || !feesOk) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "A number is not valid.");
        } else if (!isPrice && !InvestmentCalc::isValidQuantity(row.quantity)) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "The number of units must be more than 0.");
        } else if (!InvestmentCalc::isValidPrice(row.unitPrice) || (!isPrice && !Money::isValid(row.fees))) {
            row.error = QCoreApplication::translate("AssetHistoryImport", "A number is too large.");
        }
        parsed.rows.append(row);
    }
    if (parsed.rows.isEmpty()) {
        parsed.error = QCoreApplication::translate("AssetHistoryImport", "The text has no operation.");
    }
    return parsed;
}

Plan plan(const Parsed& parsed, const QVector<Data::InvestmentAsset>& existing)
{
    Plan result;
    QHash<QString, int> existingIndex;
    for (int i = 0; i < existing.size(); ++i) {
        existingIndex.insert(key(existing.at(i).name), i);
    }
    // The operations of the account that a row already matched: each one
    // matches one row only (two equal buys of the same day are two buys).
    QVector<QVector<bool>> used(existing.size());
    for (int i = 0; i < existing.size(); ++i) {
        used[i] = QVector<bool>(existing.at(i).operations.size(), false);
    }

    QHash<QString, QVector<int>> rowsOfAsset; // the new rows of each asset key
    QStringList assetOrder;
    QHash<QString, int> priceLine; // "asset|date" → index of a new price row

    for (const Row& row : parsed.rows) {
        PlannedRow planned;
        planned.row = row;
        if (!row.error.isEmpty()) {
            planned.status = Status::Error;
            planned.message = row.error;
            result.rows.append(planned);
            continue;
        }
        const QString k = key(row.assetName);
        const auto found = existingIndex.constFind(k);
        planned.newAsset = found == existingIndex.cend();
        if (!planned.newAsset) {
            const QVector<Data::AssetOperation>& ops = existing.at(*found).operations;
            for (int o = 0; o < ops.size(); ++o) {
                if (!used[*found][o] && sameOperation(ops.at(o), row)) {
                    used[*found][o] = true;
                    planned.status = Status::Duplicate;
                    break;
                }
            }
        }
        if (planned.status == Status::New && row.kind == Data::AssetOperationKind::Price) {
            const QString dayKey = k + QLatin1Char('|') + row.date.toString(Qt::ISODate);
            if (const auto other = priceLine.constFind(dayKey); other != priceLine.cend()) {
                planned.status = Status::Error;
                planned.message = QCoreApplication::translate("AssetHistoryImport", "Line %1 already gives a price of this asset on this date.")
                                      .arg(result.rows.at(*other).row.line);
            } else {
                priceLine.insert(dayKey, static_cast<int>(result.rows.size()));
            }
        }
        if (planned.status == Status::New) {
            if (!rowsOfAsset.contains(k)) {
                assetOrder.append(k);
            }
            rowsOfAsset[k].append(static_cast<int>(result.rows.size()));
        }
        result.rows.append(planned);
    }

    for (const QString& k : std::as_const(assetOrder)) {
        const QVector<int>& indexes = rowsOfAsset.value(k);
        const auto found = existingIndex.constFind(k);
        const bool isNew = found == existingIndex.cend();

        if (isNew) {
            const bool hasBuy = std::any_of(indexes.cbegin(), indexes.cend(), [&](int index) {
                return result.rows.at(index).row.kind == Data::AssetOperationKind::Buy;
            });
            if (!hasBuy) {
                for (int index : indexes) {
                    result.rows[index].status = Status::Error;
                    result.rows[index].message = QCoreApplication::translate("AssetHistoryImport", "A new asset needs at least one buy.");
                }
                continue;
            }
        }

        // The units never go below 0: the operations of the account and the
        // new rows, in the order of the calculation. A sell of too many
        // units is an error, and is left out of the rest of the check.
        QVector<Data::AssetOperation> ops;
        if (!isNew) {
            ops = existing.at(*found).operations;
        }
        for (int index : indexes) {
            const Row& row = result.rows.at(index).row;
            Data::AssetOperation op;
            op.id = kNewIdBase + index;
            op.date = row.date;
            op.kind = row.kind;
            op.quantity = row.quantity;
            op.unitPrice = row.unitPrice;
            op.fees = row.fees;
            ops.append(op);
        }
        qint64 units = 0;
        for (const Data::AssetOperation& op : InvestmentCalc::sorted(ops)) {
            if (op.kind == Data::AssetOperationKind::Buy) {
                units += InvestmentCalc::toUnits(op.quantity);
            } else if (op.kind == Data::AssetOperationKind::Sell) {
                const qint64 sold = InvestmentCalc::toUnits(op.quantity);
                if (op.id >= kNewIdBase && sold > units) {
                    PlannedRow& planned = result.rows[op.id - kNewIdBase];
                    planned.status = Status::Error;
                    planned.message = QCoreApplication::translate("AssetHistoryImport", "The asset does not have that many units on that date: a sell cannot "
                                         "sell more units than the asset has.");
                    continue;
                }
                units -= sold;
            }
        }
        if (isNew) {
            for (int index : indexes) {
                if (result.rows.at(index).status == Status::New) {
                    result.newAssets.append(result.rows.at(index).row.assetName);
                    break;
                }
            }
        }
    }

    for (const PlannedRow& planned : std::as_const(result.rows)) {
        switch (planned.status) {
        case Status::New: ++result.newCount; break;
        case Status::Duplicate: ++result.duplicateCount; break;
        case Status::Error: ++result.errorCount; break;
        }
    }
    return result;
}

} // namespace AssetHistoryImport
