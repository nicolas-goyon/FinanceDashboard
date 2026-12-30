import QtQuick

// ── AccountKindBadge ─────────────────────────────────────────────────────────
// The kind of an account (Data::AccountKind in models/Account.h): "investment"
// or "savings", as a neutral pill. The kind is a fixed list in
// the code: it decides how the app handles the account. The names are here
// (qsTr), so that a change of language shows them at once.
StatusBadge {
    id: root

    property string kind: "savings"

    variant: "neutral"
    text: root.kind === "investment" ? qsTr("Investment") : qsTr("Savings")
}
