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
// A narrow page (v0.3.3): the title wraps, and when the title and the
// trailing content do not fit side by side, the trailing content goes under
// the title, in a Flow that wraps its items. Before, the buttons went past
// the right edge of the window. A trailing item is in a Flow, not a layout:
// give it `width`, not `Layout.preferredWidth`.
GridLayout {
    id: root
    Layout.fillWidth: true
    columns: root.stacked ? 1 : 2
    columnSpacing: 12
    rowSpacing: 8

    property bool showBack: false
    property string title: ""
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
            Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: Theme.radiusControl
            color: backHover.hovered ? Theme.surfaceHover : "transparent"
            Text {
                anchors.centerIn: parent
                text: "←"
                font.pixelSize: 19
                color: Theme.blue
            }
            HoverHandler { id: backHover }
            TapHandler { onTapped: root.backClicked() }
        }

        Text {
            objectName: "pageHeaderTitle"
            Layout.fillWidth: true
            text: root.title
            wrapMode: Text.WordWrap
            font.pixelSize: 24
            font.weight: Font.DemiBold
            color: Theme.text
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
        // Always visible. It was hidden when no item was visible, but the
        // items of a hidden Flow read as not visible too: on a page that
        // shows its buttons once its data is loaded (Investments: "Update the
        // values", "Buy / Sell"…), the buttons never came back. Empty, it
        // has no height and no width.
        Layout.alignment: root.stacked ? Qt.AlignLeft : (Qt.AlignRight | Qt.AlignVCenter)
        Layout.fillWidth: root.stacked
        Layout.minimumWidth: 0
        Layout.preferredWidth: root.stacked ? -1 : root.trailingWidth
        spacing: 12
    }
}
