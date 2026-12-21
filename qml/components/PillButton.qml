import QtQuick

// ── PillButton ───────────────────────────────────────────────────────────────
// The big colored action button used everywhere (Add/Save/Cancel/Delete in
// dialogs, "+ Add X" header buttons, Database Management's trigger buttons,
// Import's "Choose file"/"Import"/"Link this account"). Three color
// families, matched exactly to what every page already used before this was
// extracted (colours of Theme.qml, v0.3.3 palette):
//   primary — filled with the accent (`primaryBg`, hover `primaryBgHover`),
//             white text (`textOnAccent`)
//   neutral — soft grey fill (`neutralBg`, hover `neutralBgHover`), thin
//             border (`surface0`), main text
//   danger  — soft red fill (`dangerBg`, hover `dangerBgStrong`), red text
// v0.3.3 redesign: 36 px high, radius `Theme.radiusControl`, semi-bold
// label, no border on the filled buttons.
// Width is implicit (label + padding) unless the caller sets an explicit
// width/height — every page previously hand-picked its own pixel width for
// what was conceptually the same button; auto-sizing removes that drift.
Rectangle {
    id: root

    property string text: ""
    property string variant: "primary" // "primary" | "neutral" | "danger"
    property bool bold: true
    property real horizontalPadding: 16
    property real fontSize: 14
    // NOTE: `enabled` is Item's own built-in property (not redeclared here) —
    // setting it on an instance dims + disables input the normal QtQuick way.

    signal clicked()

    implicitWidth: label.implicitWidth + root.horizontalPadding * 2
    implicitHeight: Theme.controlHeight
    radius: Theme.radiusControl
    opacity: root.enabled ? 1.0 : 0.5

    color: {
        if (root.variant === "danger")
            return hover.hovered ? Theme.dangerBgStrong : Theme.dangerBg
        if (root.variant === "neutral")
            return hover.hovered ? Theme.neutralBgHover : Theme.neutralBg
        return hover.hovered ? Theme.primaryBgHover : Theme.primaryBg // primary
    }
    border.color: {
        if (root.variant === "danger")  return Theme.dangerBg
        if (root.variant === "neutral") return Theme.surface0
        return root.color // primary
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: root.fontSize
        font.weight: root.bold ? Font.DemiBold : Font.Normal
        color: {
            if (root.variant === "danger")  return Theme.red
            if (root.variant === "neutral") return Theme.text
            return Theme.textOnAccent // primary
        }
    }

    HoverHandler { id: hover }
    TapHandler { onTapped: root.clicked() }
}
