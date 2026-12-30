#ifndef FINANCEDASHBOARD_PREDICT_LABELNORMALIZER_H
#define FINANCEDASHBOARD_PREDICT_LABELNORMALIZER_H

#include <QString>
#include <QStringList>

// ── Predict::LabelNormalizer ──────────────────────────────────────────────────
//
// Turns a bank transaction label into a stable **merchant key**: the pattern of
// a category rule. v0.3.3 removed the categories of the operations. Only schema
// step 6 (Database::migrateTo6()) uses this file, for the rules of an old
// database. A bank label has a lot of noise (card number, operation date,
// terminal id, city) around a small stable core:
//
//     "CARTE 12/03 CARREFOUR MARKET 4972 LYON"  →  "CARREFOUR MARKET LYON"
//     "VIR SEPA CARREFOUR MARKET"               →  "CARREFOUR MARKET"
//     "PRLV SEPA EDF  ref.: 1234567"            →  "EDF"
//
// The noise words are those of French bank statements, and the English ones of
// the Sumeria export (#55).
//
// A label with only boilerplate (transport words, references) gets an empty
// key (#40), rather than a key that every such
// label shares. Short names keep their own key: "H&M", "C&A". A short name
// with a digit ("AS24", "O2") is the name when the label has no other name;
// next to another name it is taken for a reference, as "T3" and "4972B" are:
// "AS24 LYON" gives "LYON". A month name is not part of the key ("RENT
// MARCH" gives "RENT"), except when the label has no other name ("MARS",
// "APRIL"); next to a day or a year ("05 MARS", "MARS 2026") it is a date.
// Limit: a label with only boilerplate and a month ("FACTURE MARS") gets
// the month as its key. Ligatures are folded ("CŒUR" is "COEUR"), and masked
// card numbers ("XXXXXXXXXXXX4972") and UUIDs are references (#55). A key
// has no direction words ("TRANSFER TO", "RECEIVED FROM") (#249,
// #251).
//
// normalize() of a key gives the same key. The step needs it: keep that true.

namespace Predict {

// A raw label reduced to its stable core.
struct NormalizedLabel {
    QString     key;    // tokens joined by single spaces, e.g. "CARREFOUR MARKET"
                        // Empty only when the input had no usable content at all.
    QStringList tokens; // the same content pre-split, e.g. ["CARREFOUR", "MARKET"]

    [[nodiscard]] bool isEmpty() const { return key.isEmpty(); }
};

namespace LabelNormalizer {

// Unicode NFD decomposition with the combining marks dropped: "Crédit" →
// "Credit". Accents are inconsistent across bank exports (and across the
// user's own manual entries), so they must never be part of a key.
[[nodiscard]] QString stripAccents(const QString& value);

// The main entry point. `description` is only used as a fallback when
// `name` normalizes to nothing at all, and only its text before the first
// reference ("Internal ref.: …", with the word before "ref"). A label with no
// merchant content in either gets an empty key (#40).
[[nodiscard]] NormalizedLabel normalize(const QString& name, const QString& description = QString());

// True if `token` is bank-transport boilerplate ("CARTE", "VIR", "SEPA",
// "PRLV", "TRANSFER", …) or a month name, rather than merchant content (a
// month name is a name only when the label has no other one: see
// normalize()). Exposed for tests and for the docs' worked examples;
// normalize() applies it already.
[[nodiscard]] bool isNoiseToken(const QString& token);

} // namespace LabelNormalizer

} // namespace Predict

#endif // FINANCEDASHBOARD_PREDICT_LABELNORMALIZER_H
