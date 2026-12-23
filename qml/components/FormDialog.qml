import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── FormDialog ───────────────────────────────────────────────────────────────
// Shared shell for every add/edit Popup in the app (categories,
// subcategories, accounts, account types, account categories, add-hash).
// Caller supplies the title, save-button label, and form rows (FormRow /
// ColorPickerRow / any custom content) via the default property — same
// slot convention as ChartCard.content. Cancel always closes; Save emits
// `saveClicked()` so the caller can validate first and decide whether to
// actually close (matches every existing dialog's "trim, bail out on empty,
// otherwise call the controller and close" pattern).
//
// Never wider or higher than the window (v0.3.3): the width is
// `preferredWidth` (set it instead of `width`) but at most the window width
// minus 48 px, the title wraps, the form scrolls when the dialog is higher
// than the window minus 48 px (the title and the buttons stay in view), and the
// buttons go to a second line when they do not fit side by side.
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
    property string saveText: qsTr("Save")
    // False turns the Save button off (the form says why).
    property bool saveEnabled: true
    // False hides Cancel: a dialog that only shows a list has one Close button
    // (set saveText to "Close" and close it on saveClicked).
    property bool cancelVisible: true
    // A short text at the right of the title: the total of a buy, for example.
    property string headerText: ""
    default property alias content: formColumn.data

    signal saveClicked()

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

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.dialogTitle
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: Theme.text
            }
            Text {
                objectName: "formDialogHeader"
                visible: root.headerText.length > 0
                Layout.alignment: Qt.AlignVCenter
                text: root.headerText
                textFormat: Text.PlainText
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: Theme.blue
            }
        }

        // The form. It scrolls when the dialog is at its maximum height.
        Flickable {
            id: formFlick
            objectName: "formDialogFlickable"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: formColumn.implicitHeight
            contentHeight: formColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            ScrollBar.vertical: ScrollBar {
                id: formScrollBar
                policy: formFlick.contentHeight > formFlick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }

            ColumnLayout {
                id: formColumn
                // The scroll bar has its own strip, always kept: it does not
                // cover the fields, and a width that followed the bar would
                // change the height of wrapped texts, and so the bar (a
                // binding loop).
                width: formFlick.width - formScrollBar.implicitWidth - 4
                spacing: 14
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 4
            implicitHeight: 1
            color: Theme.surface0
        }
        // Right to left: Save at the right edge, Cancel before it. A narrow
        // dialog puts Cancel on a second line instead of past the border.
        Flow {
            Layout.fillWidth: true
            // Without it the layout keeps the Flow as wide as all its
            // buttons on one line, and nothing wraps.
            Layout.minimumWidth: 0
            Layout.topMargin: 2
            layoutDirection: Qt.RightToLeft
            spacing: 8
            PillButton {
                text: root.saveText
                variant: "primary"
                enabled: root.saveEnabled
                onClicked: root.saveClicked()
            }
            PillButton { visible: root.cancelVisible; text: qsTr("Cancel"); variant: "neutral"; onClicked: root.close() }
        }
    }
}
