import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── SliderField ──────────────────────────────────────────────────────────────
// A setting to move with the mouse or the arrow keys: its name, its value in
// large, a Slider with the colours of Theme, and a line of help (Forecast).
//
//   SliderField {
//       label: qsTr("Payment a month")
//       valueText: controller.monthlyText
//       from: 0; to: 1500; stepSize: 25
//       value: controller.monthly
//       onMoved: (value) => controller.monthly = value
//   }
//
// bandFrom, bandTo: a range to mark on the groove (with bandVisible). A value
// outside from…to stays at the end of the groove; valueText gives the real one.
// Follows "Customizing Slider" of the Qt Quick Controls docs
// (https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-slider).
ColumnLayout {
    id: root

    property string label: ""
    property string valueText: ""
    property string valueNote: "" // small, after the value
    property string help: ""
    property color helpColor: Theme.overlay0
    property alias from: slider.from
    property alias to: slider.to
    property alias stepSize: slider.stepSize
    property real value: 0
    property bool bandVisible: false
    property real bandFrom: 0
    property real bandTo: 0

    signal moved(real value)

    spacing: 2

    // The place of a value on the groove, 0 to 1.
    function placeOf(value) {
        return Math.max(0, Math.min(1, (value - slider.from) / (slider.to - slider.from)))
    }

    RowLayout {
        Layout.fillWidth: true
        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignBaseline
            text: root.label
            elide: Text.ElideRight
            font.pixelSize: 14
            color: Theme.text
        }
        Text {
            objectName: "sliderValue"
            Layout.alignment: Qt.AlignBaseline
            text: root.valueText
            font.pixelSize: 20
            font.bold: true
            font.family: Theme.displayFamily
            color: Theme.text
        }
        Text {
            objectName: "sliderNote"
            visible: root.valueNote.length > 0
            Layout.alignment: Qt.AlignBaseline
            text: root.valueNote
            font.pixelSize: 14
            color: Theme.subtext0
        }
    }

    Slider {
        id: slider
        objectName: "slider"
        Layout.fillWidth: true
        // The value of the page, also after a drag or a key.
        value: root.value
        snapMode: Slider.SnapAlways
        padding: 0
        focusPolicy: Qt.StrongFocus
        Accessible.name: root.label
        onMoved: root.moved(slider.value)

        background: Item {
            implicitWidth: 200
            implicitHeight: 26
            readonly property real grooveWidth: slider.availableWidth - handleItem.width

            Rectangle {
                id: groove
                x: handleItem.width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: parent.grooveWidth
                height: 4
                radius: 2
                color: Theme.surface0
            }
            Rectangle {
                visible: root.bandVisible
                x: groove.x + root.placeOf(root.bandFrom) * groove.width
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, root.placeOf(root.bandTo) - root.placeOf(root.bandFrom)) * groove.width
                height: 8
                radius: 4
                color: Theme.groupDayToDay
                opacity: 0.45
            }
            Rectangle {
                visible: !root.bandVisible
                x: groove.x
                anchors.verticalCenter: parent.verticalCenter
                width: slider.position * groove.width
                height: 4
                radius: 2
                color: Theme.groupDayToDay
            }
        }

        handle: Rectangle {
            id: handleItem
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: slider.topPadding + (slider.availableHeight - height) / 2
            implicitWidth: 20
            implicitHeight: 20
            radius: 10
            color: Theme.text
            border.width: slider.visualFocus || slider.pressed || slider.hovered ? 4 : 3
            border.color: slider.visualFocus ? Theme.blue : Theme.base
        }

        HoverHandler { cursorShape: Qt.PointingHandCursor }
        // The wheel scrolls the page: it does not change the setting.
        wheelEnabled: false
    }

    Text {
        visible: root.help.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.help
        font.pixelSize: 13
        color: root.helpColor
    }
}
