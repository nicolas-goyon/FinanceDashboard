pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── AllocationCard ───────────────────────────────────────────────────────────
// How the portfolio is shared by one criterion (type, region, sector,
// currency): one row a group with its share, its value, its gain and a bar.
// With more than `maxGroups` groups, the last ones are on one row "Others (n)":
// a click shows them all. A click on a group chooses it (the page then puts the
// other lines in the background), and a second click removes the choice.
//
//   groups:      the rows of AllocationController (typeGroups…)
//   byCount:     the share of the number of lines, not of the value
//   showGain:    the last column is the gain in %, else the number of lines
//   selectedKey: the key of the chosen group; undefined for none
//   picked(key): a click on a group (the page sets `selectedKey`)
// The default property is the content under the rows.
ChartCard {
    id: root

    property var groups: []
    property bool byCount: false
    property bool showGain: true
    property var selectedKey: undefined
    property int maxGroups: 6
    property bool expanded: false
    default property alias footer: footerColumn.data

    signal picked(string key)

    readonly property bool foldable: root.groups.length > root.maxGroups
    readonly property bool folded: root.foldable && !root.expanded
    readonly property var shownGroups: root.folded ? root.groups.slice(0, root.maxGroups - 1) : root.groups
    // The sum of the groups that are not shown.
    readonly property var others: {
        const rest = root.folded ? root.groups.slice(root.maxGroups - 1) : []
        return rest.reduce((sum, group) => ({ count: sum.count + group.count, share: sum.share + group.share,
                                              countShare: sum.countShare + group.countShare }),
                           { count: 0, share: 0, countShare: 0 })
    }

    function shareText(share) {
        return (share * 100).toLocaleString(Qt.locale(), 'f', 1) + " %"
    }

    implicitHeight: body.implicitHeight + 58

    ColumnLayout {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top }
        spacing: 0

        Repeater {
            model: root.shownGroups
            delegate: GroupRow {
                required property var modelData
                objectName: "allocationGroup"
                label: modelData.label
                share: root.byCount ? modelData.countShare : modelData.share
                shareText: root.byCount ? modelData.countShareText : modelData.shareText
                valueText: root.byCount || !root.showGain ? modelData.countText : modelData.valueText
                lastText: root.showGain ? modelData.gainPctText : modelData.valueText
                tone: root.showGain ? modelData.tone : 0
                selected: root.selectedKey === modelData.key
                onClicked: root.picked(modelData.key)
            }
        }
        GroupRow {
            objectName: "allocationOthers"
            visible: root.folded
            label: qsTr("Others (%1)").arg(root.groups.length - root.shownGroups.length)
            share: root.byCount ? root.others.countShare : root.others.share
            shareText: root.shareText(share)
            valueText: qsTr("show")
            onClicked: root.expanded = true
        }
        Text {
            visible: root.foldable && root.expanded
            Layout.topMargin: 6
            Layout.leftMargin: 6
            text: qsTr("Show less")
            font.pixelSize: 13
            color: Theme.blue
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.expanded = false }
        }
        ColumnLayout {
            id: footerColumn
            Layout.fillWidth: true
            Layout.topMargin: children.length > 0 ? 10 : 0
            spacing: 8
        }
    }

    component GroupRow: Rectangle {
        id: row
        property bool selectableText: true // see TextSelectionLayer
        property string label: ""
        property real share: 0
        property string shareText: ""
        property string valueText: ""
        property string lastText: ""
        property int tone: 0
        property bool selected: false
        signal clicked()

        Layout.fillWidth: true
        implicitHeight: 48
        radius: Theme.radiusControl
        color: row.selected ? Theme.selectedBg : (rowHover.hovered ? Theme.rowHover : "transparent")

        RowLayout {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 6; topMargin: 8 }
            spacing: 6
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: row.label
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
            Text { text: row.shareText; font.pixelSize: 14; font.bold: true; color: Theme.text }
            Text {
                Layout.preferredWidth: 56
                horizontalAlignment: Text.AlignRight
                text: row.valueText
                font.pixelSize: 13
                color: Theme.overlay0
            }
            Text {
                visible: row.lastText.length > 0
                Layout.preferredWidth: 52
                horizontalAlignment: Text.AlignRight
                text: row.lastText
                font.pixelSize: 13
                color: row.tone > 0 ? Theme.green : (row.tone < 0 ? Theme.red : Theme.overlay0)
            }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 6; bottomMargin: 8 }
            height: 6
            radius: 3
            color: Theme.surface0
            Rectangle {
                width: Math.max(row.share > 0 ? 3 : 0, parent.width * Math.min(1, row.share))
                height: parent.height
                radius: 3
                color: Theme.groupDayToDay
            }
        }
        HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: row.clicked() }
    }
}
