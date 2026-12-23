import QtQuick
import QtQuick.Layouts

// ── InfoLabel ────────────────────────────────────────────────────────────────
// The name of a figure, with an InfoTip ("i") just after it (v0.3.3). With no
// `info` and no `method` it is a plain text. With `alignRight` (the header of
// a column of amounts) the "i" is before the text, so that the text stays
// above the right edge of the amounts.
RowLayout {
    id: root

    property alias text: label.text
    property alias font: label.font
    property alias color: label.color
    property alias wrapMode: label.wrapMode
    property alias info: tip.info
    property alias method: tip.method
    property bool alignRight: false

    spacing: 5
    layoutDirection: root.alignRight ? Qt.RightToLeft : Qt.LeftToRight

    Text {
        id: label
        // At most as wide as its text, so the "i" is next to it. It is cut or
        // wraps in a narrow place, and the "i" stays.
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.maximumWidth: Math.ceil(implicitWidth)
        horizontalAlignment: root.alignRight ? Text.AlignRight : Text.AlignLeft
        elide: Text.ElideRight
        color: Theme.overlay0
        font.pixelSize: 13
    }
    InfoTip { id: tip }
    Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
}
