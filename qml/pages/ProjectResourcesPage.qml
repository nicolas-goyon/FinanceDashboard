pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── Projects → a project → Resources ─────────────────────────────────────────
// Links to the pages of other sites that explain the costs of a purchase. The style
// of the project chooses the first subject, and every subject can be read.
ColumnLayout {
    id: page

    required property ProjectController project
    property string subject: page.project.resourceSubject
    readonly property var topics: {
        const shown = page.project.resources.find((entry) => entry.id === page.subject)
        return shown ? shown.topics : []
    }

    spacing: 14

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Pages of trusted sources to find the costs, the rates and the rules. A click opens the page in your browser.")
        font.pixelSize: 14
        color: Theme.subtext0
    }
    ChipGroup {
        objectName: "resourceSubjects"
        Layout.fillWidth: true
        model: page.project.resources
        valueRole: "id"
        textRole: "title"
        current: page.subject
        onPicked: (value) => page.subject = value
    }
    GridLayout {
        Layout.fillWidth: true
        columns: width >= 900 ? 2 : 1
        columnSpacing: 24
        rowSpacing: 18

        Repeater {
            model: page.topics
            delegate: SectionCard {
                id: topic
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                title: topic.modelData.title

                Repeater {
                    model: topic.modelData.links
                    delegate: ResourceLink { }
                }
            }
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The pages are in French and give the rules of France. Links checked in %1.").arg(page.project.resourcesCheckedOn)
        font.pixelSize: 13
        color: Theme.overlay0
    }

    component ResourceLink: Rectangle {
        id: link
        required property var modelData
        objectName: "resourceLink"

        function open() {
            page.project.openResource(link.modelData.url)
        }

        Layout.fillWidth: true
        implicitHeight: linkColumn.implicitHeight + 16
        radius: 8
        color: linkHover.hovered ? Theme.surfaceHover : "transparent"
        border.width: link.activeFocus ? 1 : 0
        border.color: Theme.blue
        activeFocusOnTab: true
        Accessible.role: Accessible.Link
        Accessible.name: link.modelData.title
        Accessible.description: qsTr("Opens %1").arg(link.modelData.host)
        Accessible.onPressAction: link.open()
        Keys.onReturnPressed: link.open()
        Keys.onEnterPressed: link.open()

        ColumnLayout {
            id: linkColumn
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 8 }
            spacing: 2
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: link.modelData.title + "  ↗"
                font.pixelSize: 15
                font.bold: true
                font.underline: linkHover.hovered
                color: Theme.blue
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: link.modelData.text
                font.pixelSize: 14
                color: Theme.text
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: link.modelData.source + "  ·  " + link.modelData.host
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
        HoverHandler { id: linkHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: link.open() }
    }
}
