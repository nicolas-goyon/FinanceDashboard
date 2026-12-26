pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── CategoryDonutCard ────────────────────────────────────────────────────────
// The categories of an account as a donut (DonutChart). A click on a category
// shows its subcategories under the donut.
//   items: [{ label, value, detail }], `detail` is the text of the
//   subcategories. The colours are those of the categories.
ChartCard {
    id: root

    property var items: []
    property string suffix: " €"
    property string emptyText: ""

    // The items of the selected category, "" with none.
    property string detail: ""

    implicitHeight: 300

    function fill() {
        donut.setSlices(root.items.map((item) => ({
            label: item.label, value: item.value, color: CategoryController.categoryColor(item.label)
        })))
    }
    onItemsChanged: root.fill()
    Component.onCompleted: root.fill()

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        EmptyState {
            visible: root.items.length === 0
            message: root.emptyText
        }
        DonutChart {
            id: donut
            visible: root.items.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            suffix: root.suffix
            onSliceSelected: (slice) => {
                const item = slice === null ? undefined : root.items.find((i) => i.label === slice.label)
                root.detail = item === undefined ? "" : item.label + ": " + item.detail
            }
        }
        Text {
            visible: root.items.length > 0
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: root.detail.length > 0 ? root.detail : qsTr("Click a category to see its subcategories")
            font.pixelSize: 12
            color: Theme.overlay0
        }
        Item { visible: root.items.length === 0; Layout.fillHeight: true }
    }
}
