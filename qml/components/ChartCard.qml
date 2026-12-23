import QtQuick
import QtQuick.Layouts

// Titled card that hosts a chart (or any content) via the default property.
// Dark theme: a rounded panel. Light theme (Theme.flatCards): no panel, a
// thin ink rule above the section, on the paper of the window.
Rectangle {
    id: root

    property string title: ""
    // The texts of the "i" next to the title (InfoTip); none by default.
    property string info: ""
    property string method: ""
    default property alias content: contentHost.data

    color: Theme.flatCards ? "transparent" : Theme.base
    radius: Theme.cardRadius
    border.width: Theme.flatCards ? 0 : 1
    border.color: Theme.surface0
    implicitHeight: 340

    Rectangle {
        visible: Theme.flatCards
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.sectionRule
    }

    ColumnLayout {
        anchors {
            fill: parent
            margins: Theme.flatCards ? 0 : 16
            topMargin: Theme.flatCards ? 12 : 16
        }
        spacing: 6

        InfoLabel {
            visible: root.title.length > 0
            // Elided: a long title made the card content wider than the card.
            Layout.fillWidth: true
            info: root.info
            method: root.method
            text: root.title
            font.pixelSize: 17
            font.bold: true
            font.family: Theme.displayFamily
            color: Theme.text
        }

        Item {
            id: contentHost
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
