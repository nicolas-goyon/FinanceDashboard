import QtQuick
import QtQuick.Layouts

// Small stat card: LABEL / value / optional sub-line. With `info` and `method`,
// an "i" next to the label explains the figure (InfoTip).
// Nothing goes past its edge (v0.3.3): the label and the sub-line wrap, and
// the value gets a smaller font (down to 14 px) when the card is narrow.
Rectangle {
    id: root

    property string label: ""
    property string value: ""
    property string sub: ""
    property color valueColor: Theme.text
    // The label as a title, next to other large titles (Overview).
    property bool largeLabel: false
    property string info: ""
    property string method: ""

    // Same shape as ChartCard: a panel in dark, a rule in light.
    color: Theme.flatCards ? "transparent" : Theme.base
    border.width: Theme.flatCards ? 0 : 1
    border.color: Theme.surface0
    radius: Theme.cardRadius

    Rectangle {
        visible: Theme.flatCards
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.surface0
    }
    implicitHeight: col.implicitHeight + 24
    // The cards of a line start at the same height: a value with a group
    // separator (U+202F, from another font) makes its card taller.
    Layout.alignment: Qt.AlignTop

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        anchors.leftMargin: Theme.flatCards ? 0 : 16
        anchors.rightMargin: Theme.flatCards ? 0 : 16
        spacing: 2

        InfoLabel {
            objectName: "kpiLabel"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            info: root.info
            method: root.method
            text: root.largeLabel ? root.label : root.label.toUpperCase()
            font.pixelSize: root.largeLabel ? 16 : 12
            font.bold: true
            font.letterSpacing: root.largeLabel ? 0 : 0.6
            color: root.largeLabel ? Theme.text : Theme.overlay0
        }
        Text {
            objectName: "kpiValue"
            Layout.fillWidth: true
            text: root.value
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
            elide: Text.ElideRight
            font.pixelSize: 24
            font.bold: true
            font.family: Theme.displayFamily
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
