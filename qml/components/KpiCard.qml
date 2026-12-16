import QtQuick
import QtQuick.Layouts

// Small stat card: LABEL / value / optional sub-line.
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
    radius: 8
    implicitHeight: col.implicitHeight + 20

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 2

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.label.toUpperCase()
            font.pixelSize: 13
            font.bold: true
            color: Theme.overlay0
        }
        Text {
            objectName: "kpiValue"
            Layout.fillWidth: true
            text: root.value
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
            elide: Text.ElideRight
            font.pixelSize: 22
            font.bold: true
            // Colours from C++ are Mocha: their Latte twin in light mode.
            color: Theme.adapt(root.valueColor)
        }
        Text {
            visible: root.sub.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.sub
            font.pixelSize: 13
            color: Theme.overlay0
        }
    }
}
