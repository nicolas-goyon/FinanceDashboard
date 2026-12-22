import QtQuick
import QtQuick.Layouts

// ── TopBar ───────────────────────────────────────────────────────────────────
// The top of the window (Orbite): the name of the app, the search field that
// opens the command palette (Ctrl+K), and the button that switches between
// the dark and the light theme.
//
//   searchClicked(), themeToggled()
Rectangle {
    id: root

    property string appName: ""

    signal searchClicked()
    signal themeToggled()

    implicitHeight: 60
    color: Theme.crust

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.surface0
    }

    RowLayout {
        anchors { fill: parent; leftMargin: 24; rightMargin: 16 }
        spacing: 16

        // The mark: a ring with a dot (Orbite), then the name of the app.
        Row {
            spacing: 10
            Layout.alignment: Qt.AlignVCenter
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 24; height: 24; radius: 12
                color: "transparent"
                border.color: Theme.blue
                border.width: 3
                Rectangle { x: 15; y: -2; width: 9; height: 9; radius: 4.5; color: Theme.accent; border.color: Theme.crust; border.width: 2 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.appName
                font.pixelSize: 18
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
            }
        }

        Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }

        // The search field: a button that opens the command palette.
        Rectangle {
            objectName: "topBarSearch"
            Layout.preferredWidth: Math.min(420, Math.max(44, root.width - 420))
            Layout.preferredHeight: 38
            radius: 19
            color: searchHover.hovered ? Theme.surfaceHover : Theme.base
            border.color: Theme.surface0
            RowLayout {
                anchors { fill: parent; leftMargin: 14; rightMargin: 10 }
                spacing: 8
                Icon { name: "search"; size: 16; color: Theme.overlay0 }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Search a page…")
                    elide: Text.ElideRight
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
                Rectangle {
                    visible: parent.width > 200
                    Layout.preferredWidth: shortcutLabel.implicitWidth + 12
                    Layout.preferredHeight: 22
                    radius: 5
                    color: "transparent"
                    border.color: Theme.surface0
                    Text { id: shortcutLabel; anchors.centerIn: parent; text: "Ctrl K"; font.pixelSize: 11; font.family: Fonts.monospace; color: Theme.overlay0 }
                }
            }
            HoverHandler { id: searchHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.searchClicked() }
        }

        Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }

        // Dark ↔ light.
        Rectangle {
            objectName: "topBarTheme"
            Layout.preferredWidth: 38
            Layout.preferredHeight: 38
            radius: 19
            color: themeHover.hovered ? Theme.surfaceHover : "transparent"
            Icon { anchors.centerIn: parent; name: Theme.dark ? "sun" : "moon"; size: 18; color: Theme.subtext0 }
            HoverHandler { id: themeHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.themeToggled() }
        }
    }
}
