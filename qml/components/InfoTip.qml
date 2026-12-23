import QtQuick
import QtQuick.Controls

// ── InfoTip ──────────────────────────────────────────────────────────────────
// A small round "i" next to the name of a figure (v0.3.3). Under the cursor,
// or after a click (touch screen), a tool tip says what the figure means and
// how the app computes it.
//   info:   the meaning of the figure, in one or two sentences
//   method: how it is computed, in a few words; the formula for a plain ratio
// With no text at all, the "i" is hidden and takes no place in a layout.
//
// The texts must describe the code that computes the figure: change them with
// it (ARCHITECTURE.MD, § Explanations of the figures).
Item {
    id: root

    property string info: ""
    property string method: ""

    readonly property bool opened: tip.visible

    visible: root.info.length > 0 || root.method.length > 0
    implicitWidth: 14
    implicitHeight: 14

    Accessible.role: Accessible.StaticText
    Accessible.name: root.method.length > 0 ? root.info + "\n" + root.method : root.info

    // A click keeps the tip open until the cursor leaves or a click elsewhere.
    property bool _pinned: false

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: hover.hovered || root._pinned ? Theme.surfaceHover : "transparent"
        border.width: 1
        border.color: hover.hovered || root._pinned ? Theme.blue : Theme.surface1

        Text {
            anchors.centerIn: parent
            text: "i"
            font.pixelSize: 10
            font.bold: true
            color: hover.hovered || root._pinned ? Theme.blue : Theme.overlay0
        }
    }

    HoverHandler {
        id: hover
        margin: 4
        onHoveredChanged: if (!hovered) root._pinned = false
    }
    // ReleaseWithinBounds takes the press: a card or a header under the "i"
    // does not get the click too.
    TapHandler {
        margin: 4
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root._pinned = !root._pinned
    }

    // A ToolTip is a Popup: it is drawn in the overlay of the window, and it
    // stays inside the window.
    ToolTip {
        id: tip
        objectName: "infoTipPopup"

        // Above the "i", or under it when there is no room above: a tip over
        // the "i" would take the hover away and flicker.
        property bool below: false

        visible: (hover.hovered || root._pinned) && root.visible
        delay: root._pinned ? 0 : 150
        timeout: -1
        margins: 8
        x: (root.width - width) / 2
        y: tip.below ? root.height + 6 : -height - 6
        padding: 10
        onAboutToShow: tip.below = root.mapToItem(null, 0, 0).y < tip.implicitHeight + 6 + tip.margins

        background: Rectangle {
            radius: Theme.radiusControl
            color: Theme.elevatedBg
            border.color: Theme.surface0
        }

        contentItem: Column {
            spacing: 6

            Text {
                objectName: "infoTipText"
                visible: text.length > 0
                width: 280
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: root.info
                font.pixelSize: 13
                color: Theme.text
            }
            Text {
                objectName: "infoTipMethod"
                visible: root.method.length > 0
                width: 280
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: qsTr("Calculation: %1").arg(root.method)
                font.pixelSize: 12
                color: Theme.overlay0
            }
        }
    }
}
