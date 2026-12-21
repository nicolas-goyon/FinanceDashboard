import QtQuick
import QtQuick.Layouts

// Titled card that hosts a chart (or any content) via the default property.
//
// v0.3.3 redesign: a large radius, more room (20 px), a short title and a
// muted sub-title. The part of `title` after the first " — " (a hint such as
// "hover the dots for values", or the unit) becomes the sub-title, so the
// titles and their translations did not change. `subtitle` replaces it.
Rectangle {
    id: root

    property string title: ""
    // The muted line under the title. Default: the part of `title` after " — ".
    property string subtitle: root.titleParts.length > 1 ? root.titleParts.slice(1).join(" — ") : ""
    default property alias content: contentHost.data

    readonly property var titleParts: root.title.split(" — ")

    color: Theme.base
    radius: Theme.radiusCard
    border.color: Theme.surface0
    implicitHeight: 340

    ColumnLayout {
        anchors { fill: parent; margins: 20 }
        anchors.topMargin: 16
        spacing: 10

        ColumnLayout {
            visible: root.title.length > 0
            Layout.fillWidth: true
            spacing: 2

            Text {
                // Elided: a long title made the card content wider than the card.
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: root.titleParts[0]
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: Theme.text
            }
            Text {
                visible: root.subtitle.length > 0
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: root.subtitle
                font.pixelSize: 12
                color: Theme.overlay0
            }
        }

        Item {
            id: contentHost
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
