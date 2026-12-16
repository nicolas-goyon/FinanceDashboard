import QtQuick

// ── AccountKindBadge ─────────────────────────────────────────────────────────
// The kind of an account (Data::AccountKind in models/Account.h): "current",
// "investment" or "savings", as a neutral pill. The kind is a fixed list in
// the code: it decides how the app handles the account. The names are here
// (qsTr), so that a change of language shows them at once.
StatusBadge {
    id: root

    property string kind: "current"

    variant: "neutral"
    text: root.kind === "investment" ? qsTr("Investment")
        : root.kind === "savings" ? qsTr("Savings")
        : qsTr("Current account")
}
