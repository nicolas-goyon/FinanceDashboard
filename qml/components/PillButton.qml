import QtQuick

// ── PillButton ───────────────────────────────────────────────────────────────
// The big colored action button used everywhere (Add/Save/Cancel/Delete in
// dialogs, "+ Add X" header buttons, Database Management's trigger buttons,
// Import's "Choose file"/"Import"/"Link this account"). Three color
// families, matched exactly to what every page already used before this was
// extracted (colours of Theme.qml, v0.3.3 palette):
//   primary — filled with the accent (`primaryBg`, hover `primaryBgHover`),
//             white text (`textOnAccent`)
//   neutral — card background (`base`, hover `surfaceHover`), strong border
//             (`surface1`, 3:1 on a card), main text
//   danger  — soft red background (`dangerBg`, hover `dangerBgStrong`), red
//             border and text
// Width is implicit (label + padding) unless the caller sets an explicit
// width/height — every page previously hand-picked its own pixel width for
// what was conceptually the same button; auto-sizing removes that drift.
Rectangle {
    id: root

    property string text: ""
    property string variant: "primary" // "primary" | "neutral" | "danger"
    property bool bold: true
    property real horizontalPadding: 16
    property real fontSize: 15
    // NOTE: `enabled` is Item's own built-in property (not redeclared here) —
    // setting it on an instance dims + disables input the normal QtQuick way.

    signal clicked()

    implicitWidth: label.implicitWidth + root.horizontalPadding * 2
    implicitHeight: 32
    // A real pill (Orbite): round ends at any height.
    radius: height / 2
    opacity: root.enabled ? 1.0 : 0.5

    color: {
        if (root.variant === "danger")
            return hover.hovered ? Theme.dangerBgStrong : Theme.dangerBg
        if (root.variant === "neutral")
            return hover.hovered ? Theme.surfaceHover : Theme.base
        return hover.hovered ? Theme.primaryBgHover : Theme.primaryBg // primary
    }
    border.color: {
        if (root.variant === "danger")  return Theme.red
        if (root.variant === "neutral") return Theme.surface1
        return Theme.primaryBg // primary
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: root.fontSize
        font.bold: root.bold
        color: {
            if (root.variant === "danger")  return Theme.red
            if (root.variant === "neutral") return Theme.text
            return Theme.textOnAccent // primary
        }
    }

    HoverHandler { id: hover }
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.clicked() }
}
