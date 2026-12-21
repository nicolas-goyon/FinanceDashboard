import QtQuick
import QtQuick.Layouts

// Small stat card: label / value / optional sub-line.
// v0.3.3 redesign: the label in sentence case and muted, a large semi-bold
// value with tabular figures (the digits line up), more room.
// Nothing goes past its edge (v0.3.3): the label and the sub-line wrap, and
// the value gets a smaller font (down to 14 px) when the card is narrow.
Rectangle {
    id: root

    property string label: ""
    property string value: ""
    property string sub: ""
    property color valueColor: Theme.text

    color: Theme.base
    border.color: Theme.surface0
    radius: Theme.radiusCard
    implicitHeight: col.implicitHeight + 30

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 15 }
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 4

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.label
            font.pixelSize: 13
            font.weight: Font.Medium
            color: Theme.overlay0
        }
        Text {
            objectName: "kpiValue"
            Layout.fillWidth: true
            text: root.value
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
            elide: Text.ElideRight
            font.pixelSize: 24
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            // Colours from C++ are Mocha: their Latte twin in light mode.
            color: Theme.adapt(root.valueColor)
        }
        Text {
            visible: root.sub.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.sub
            font.pixelSize: 12
            color: Theme.overlay0
        }
    }
}
