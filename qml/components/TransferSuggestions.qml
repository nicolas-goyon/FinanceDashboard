pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── TransferSuggestions ──────────────────────────────────────────────────────
// The pairs that TransfersController suggests, each with "Link" and "Not a
// transfer". Used by the Internal Transfers page and by TransferLinkDialog.
ColumnLayout {
    id: root

    required property TransfersController controller

    spacing: 6

    Repeater {
        model: root.controller.suggestions
        delegate: TableRow {
            id: suggestionRow
            required property var modelData
            required property int index
            Layout.fillWidth: true
            Layout.preferredHeight: rowFlow.implicitHeight + 16
            rowIndex: index

            // The buttons go under the text when the row is narrow.
            GridLayout {
                id: rowFlow
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 10 }
                columns: suggestionRow.width < 520 ? 1 : 2
                columnSpacing: 10
                rowSpacing: 6

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            Layout.alignment: Qt.AlignTop
                            text: suggestionRow.modelData.amountText
                            font.pixelSize: 15
                            font.bold: true
                            color: Theme.text
                        }
                        Text {
                            Layout.fillWidth: true
                            text: suggestionRow.modelData.fromAccount + "  →  " + suggestionRow.modelData.toAccount
                            textFormat: Text.PlainText
                            font.pixelSize: 14
                            color: Theme.text
                            wrapMode: Text.WordWrap
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: suggestionRow.modelData.dateText + " · " + suggestionRow.modelData.fromName + " / "
                              + suggestionRow.modelData.toName
                              + (suggestionRow.modelData.days > 0
                                  ? " · " + qsTr("%1 day(s) apart").arg(suggestionRow.modelData.days) : "")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: Theme.overlay0
                        elide: Text.ElideRight
                    }
                    Text {
                        visible: !suggestionRow.modelData.exact
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The amounts are close, not equal: %1 on the other side.").arg(suggestionRow.modelData.otherAmountText)
                        font.pixelSize: 12
                        color: Theme.yellow
                    }
                }
                Row {
                    spacing: 8
                    GhostButton {
                        objectName: "confirmTransfer"
                        text: qsTr("✓ Link")
                        textColor: Theme.green
                        onClicked: root.controller.confirm(suggestionRow.index)
                    }
                    GhostButton {
                        objectName: "refuseTransfer"
                        text: qsTr("Not a transfer")
                        variant: "danger"
                        onClicked: root.controller.refuse(suggestionRow.index)
                    }
                }
            }
        }
    }
}
