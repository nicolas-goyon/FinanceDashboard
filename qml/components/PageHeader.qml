import QtQuick
import QtQuick.Layouts

// ── PageHeader ───────────────────────────────────────────────────────────────
// Shared page-header row: optional back arrow, title, optional "[MOCK]"
// marker, a stretch, then any caller-supplied trailing content (add
// buttons, status badges, filters — ordinary children, laid out after the
// stretch in declaration order via the default property, same slot
// convention as ChartCard.content). `showBack: true` on pages reached by
// drilling into a sidebar action (Categories/Accounts/AccountTypes/Import/
// AccountTransactions); left false on top-level category pages and the 5
// mock analytics pages.
//
// `group`: the group of the page in the menu of its section (DockMenu), in
// small letters above the title.
//
// A narrow page (v0.3.3): the title wraps, and when the title and the
// trailing content do not fit side by side, the trailing content goes under
// the title, in a Flow that wraps its items. Before, the buttons went past
// the right edge of the window. A trailing item is in a Flow, not a layout:
// give it `width`, not `Layout.preferredWidth`.
//
// The Flow stays visible, also with no visible item. A hidden Flow hides its
// children too, so `trailingWidth` stays 0 and the buttons never come back
// when they become visible after the page loads.
GridLayout {
    id: root
    Layout.fillWidth: true
    columns: root.stacked ? 1 : 2
    columnSpacing: 12
    rowSpacing: 8

    property bool showBack: false
    property string title: ""
    property string group: ""
    property bool mock: false
    default property alias content: trailingRow.data

    signal backClicked()

    // The width of the trailing items on one line.
    readonly property real trailingWidth: {
        let w = 0
        let n = 0
        for (let i = 0; i < trailingRow.children.length; ++i) {
            const child = trailingRow.children[i]
            if (!child.visible)
                continue
            w += child.width
            ++n
        }
        return n > 0 ? w + trailingRow.spacing * (n - 1) : 0
    }
    // True when the title and the trailing items do not fit on one line.
    readonly property bool stacked: titleRow.implicitWidth + root.columnSpacing + root.trailingWidth > root.width

    RowLayout {
        id: titleRow
        Layout.fillWidth: true
        spacing: 12

        Rectangle {
            visible: root.showBack
            Layout.alignment: Qt.AlignTop
            width: 26; height: 26; radius: 4
            color: backHover.hovered ? Theme.surfaceHover : "transparent"
            Text {
                anchors.centerIn: parent
                text: "←"
                font.pixelSize: 19
                color: Theme.blue
            }
            HoverHandler { id: backHover }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.backClicked() }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                objectName: "pageHeaderGroup"
                visible: root.group.length > 0
                Layout.fillWidth: true
                text: root.group
                elide: Text.ElideRight
                font.pixelSize: 13
                color: Theme.overlay0
            }
            Text {
                objectName: "pageHeaderTitle"
                Layout.fillWidth: true
                text: root.title
                wrapMode: Text.WordWrap
                font.pixelSize: 26
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
            }
        }

        Text {
            visible: root.mock
            text: qsTr("[MOCK]")
            font.pixelSize: 14
            color: Theme.red
        }
    }

    Flow {
        id: trailingRow
        objectName: "pageHeaderTrailing"
        Layout.alignment: root.stacked ? Qt.AlignLeft : (Qt.AlignRight | Qt.AlignVCenter)
        Layout.fillWidth: root.stacked
        Layout.minimumWidth: 0
        Layout.preferredWidth: root.stacked ? -1 : root.trailingWidth
        spacing: 12
    }
}
