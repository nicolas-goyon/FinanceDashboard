import QtQuick

// ── CountBadge ───────────────────────────────────────────────────────────────
// A small number in a ring, after a label: the prices to type (SectionTabs,
// Dock, DockMenu).
Rectangle {
    id: root

    property int count: 0
    property color ringColor: Theme.peach

    implicitWidth: Math.max(18, countText.implicitWidth + 8)
    implicitHeight: 18
    radius: 9
    color: "transparent"
    border.color: root.ringColor

    Text {
        id: countText
        anchors.centerIn: parent
        text: root.count
        font.pixelSize: 11
        font.bold: true
        color: root.ringColor
    }
}
