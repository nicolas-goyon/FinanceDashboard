import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── ConfirmDialog ────────────────────────────────────────────────────────────
// Shared shell for every destructive-action confirmation (delete category,
// delete account, reset database, reset to mock data). `confirmVariant`
// defaults to "danger" (red) but Database Management's "Reset to Mock Data"
// confirm step intentionally reuses this with variant "primary" (blue),
// matching that action's own trigger-button color, so it stays available as
// a per-call override rather than being hard-coded red.
//
// Same limits as FormDialog (v0.3.3): `preferredWidth` (set it instead of
// `width`) but never wider or higher than the window minus 48 px, a title that
// wraps, a message that scrolls, buttons that go to a second line.
Popup {
    id: root
    // On the window, not on the page that declares it: a page wider than the
    // window (a wide table) put the dialog, and its buttons, past the right
    // edge of a narrow window.
    parent: Overlay.overlay
    anchors.centerIn: parent
    property real preferredWidth: 380
    width: Math.min(root.preferredWidth, root.parent ? root.parent.width - 48 : root.preferredWidth)
    height: Math.min(root.implicitHeight, root.parent ? root.parent.height - 48 : root.implicitHeight)
    padding: 24
    modal: true

    property string dialogTitle: ""
    property string message: ""
    property string confirmText: qsTr("Delete")
    property string confirmVariant: "danger" // "danger" | "primary"

    signal confirmed()

    // v0.3.3 redesign: a large radius, a thin border, a veil on the window
    // behind the dialog (Overlay.modal), and a short fade and zoom.
    background: Rectangle { color: Theme.elevatedBg; border.color: Theme.surface0; radius: Theme.radiusDialog }
    Overlay.modal: Rectangle { color: Theme.scrim }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 }
        NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: 120; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 90 }
    }

    contentItem: ColumnLayout {
        spacing: 14

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.dialogTitle
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: Theme.text
        }
        Flickable {
            id: messageFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: messageText.implicitHeight
            contentHeight: messageText.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            ScrollBar.vertical: ScrollBar {
                id: messageScrollBar
                policy: messageFlick.contentHeight > messageFlick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }

            Text {
                id: messageText
                objectName: "confirmMessage"
                // The strip of the scroll bar is always kept: a width that
                // follows the bar would change the height of the text, and so
                // the bar (a binding loop).
                width: messageFlick.width - messageScrollBar.implicitWidth - 4
                // Text.Wrap: a long word (a path, a file name) breaks too.
                wrapMode: Text.Wrap
                text: root.message
                font.pixelSize: 14
                color: Theme.subtext0
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 4
            implicitHeight: 1
            color: Theme.surface0
        }
        // Right to left: the confirm button at the right edge.
        Flow {
            Layout.fillWidth: true
            // Without it the layout keeps the Flow as wide as all its
            // buttons on one line, and nothing wraps.
            Layout.minimumWidth: 0
            Layout.topMargin: 2
            layoutDirection: Qt.RightToLeft
            spacing: 8
            PillButton {
                text: root.confirmText
                variant: root.confirmVariant
                onClicked: { root.confirmed(); root.close() }
            }
            PillButton { text: qsTr("Cancel"); variant: "neutral"; onClicked: root.close() }
        }
    }
}
