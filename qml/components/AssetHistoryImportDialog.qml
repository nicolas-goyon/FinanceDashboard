pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import FinanceDashboard

// ── AssetHistoryImportDialog ─────────────────────────────────────────────────
// "Import the history" of the Investments page: many buys, sells and price
// updates of the selected investment account in one step, from a CSV file
// (maintainer choice, 2026-12-18: a file in a simple fixed format, no paste
// field). The preview (InvestmentsController.previewHistory(), the
// format is in src/import/AssetHistoryImport.h) shows each line: new, already
// in the account (not added again), or an error. Import is off while a line
// has an error, and saves the new lines in one SQL transaction
// (InvestmentsController.importHistory()).
FormDialog {
    id: root

    required property InvestmentsController investments
    // Proposes to link the buys and the sells to the operations of the other accounts.
    required property TransferLinkDialog linker
    // What the last import added, for the page (InvestmentsController.importResult).
    signal imported(string summary)

    dialogTitle: qsTr("Import the history")
    preferredWidth: 860

    property string message: ""
    // The text and the name of the opened file ("" before a file is opened).
    property string fileText: ""
    property string fileName: ""
    property var preview: ({ error: "", rows: [], newCount: 0, duplicateCount: 0, errorCount: 0, newAssets: [] })

    readonly property int newCount: root.preview.newCount
    readonly property int errorCount: root.preview.errorCount
    saveText: root.newCount > 0 ? qsTr("Import %n operation(s)", "", root.newCount) : qsTr("Import")
    saveEnabled: root.fileText.trim().length > 0 && root.preview.error.length === 0
                 && root.errorCount === 0 && root.newCount > 0

    function openNew() {
        message = ""
        root.fileText = ""
        root.fileName = ""
        root.refresh()
        open()
    }

    function refresh() {
        root.preview = root.fileText.trim().length > 0
            ? root.investments.previewHistory(root.fileText)
            : { error: "", rows: [], newCount: 0, duplicateCount: 0, errorCount: 0, newAssets: [] }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Select a history file")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("CSV or text files (*.csv *.txt *.tsv)"), qsTr("All files (*)")]
        onAccepted: {
            var text = root.investments.readHistoryFile(fileDialog.selectedFile)
            root.message = root.investments.error
            if (root.message.length === 0) {
                root.fileText = text
                var path = fileDialog.selectedFile.toString()
                root.fileName = decodeURIComponent(path.substring(path.lastIndexOf("/") + 1))
            } else {
                root.fileText = ""
                root.fileName = ""
            }
            root.refresh()
        }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: qsTr("One operation per line: date; asset; operation; quantity; unit price; fees (optional); category "
            + "(optional, for a new asset). Operation: buy (achat), sell (vente) or price (cours). Save the file as CSV "
            + "from your spreadsheet. A first line with column names can give another order.")
        font.pixelSize: 13
        color: Theme.overlay0
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: qsTr("Example:") + "\n2024-03-15;ETF World;buy;2,5;101,20;1,99\n2024-06-02;ETF World;sell;1;110;1,99"
        font.family: "monospace"
        font.pixelSize: 12
        color: Theme.subtext0
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        PillButton {
            text: qsTr("Open a file…")
            variant: "neutral"
            onClicked: fileDialog.open()
        }
        Text {
            Layout.fillWidth: true
            text: root.fileName.length > 0 ? root.fileName : qsTr("No file opened")
            elide: Text.ElideMiddle
            font.pixelSize: 13
            color: root.fileName.length > 0 ? Theme.text : Theme.overlay0
        }
    }

    // ── The preview ──────────────────────────────────────────────────────────
    Text {
        visible: root.preview.error.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.preview.error
        font.pixelSize: 13
        color: Theme.red
    }
    Flow {
        visible: root.preview.rows.length > 0
        Layout.fillWidth: true
        spacing: 8
        StatusBadge {
            text: qsTr("%n new", "", root.newCount)
            variant: root.newCount > 0 ? "success" : "neutral"
        }
        StatusBadge {
            visible: root.preview.duplicateCount > 0
            text: qsTr("%n already in the account", "", root.preview.duplicateCount)
        }
        StatusBadge {
            visible: root.errorCount > 0
            text: qsTr("%n error(s)", "", root.errorCount)
            variant: "danger"
        }
        StatusBadge {
            visible: root.preview.newAssets.length > 0
            text: qsTr("New asset(s): %1").arg(root.preview.newAssets.join(", "))
            variant: "warning"
        }
    }

    RowLayout {
        visible: root.preview.rows.length > 0
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.preferredWidth: 40; text: qsTr("Line"); font.pixelSize: 12; color: Theme.overlay0 }
        Text { Layout.preferredWidth: 90; text: qsTr("Date"); font.pixelSize: 12; color: Theme.overlay0 }
        Text { Layout.fillWidth: true; text: qsTr("Asset"); font.pixelSize: 12; color: Theme.overlay0 }
        Text { Layout.preferredWidth: 90; text: qsTr("Operation"); font.pixelSize: 12; color: Theme.overlay0 }
        Text { Layout.preferredWidth: 90; text: qsTr("Units"); font.pixelSize: 12; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
        Text { Layout.preferredWidth: 90; text: qsTr("Unit price"); font.pixelSize: 12; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
        Text { Layout.preferredWidth: 70; text: qsTr("Fees"); font.pixelSize: 12; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
    }
    ListView {
        id: previewList
        visible: root.preview.rows.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, 260)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.preview.rows
        ScrollBar.vertical: ScrollBar { policy: previewList.contentHeight > previewList.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

        delegate: ColumnLayout {
            id: line
            required property var modelData
            width: previewList.width - 12
            spacing: 2

            readonly property bool isError: line.modelData.status === "error"
            readonly property bool isDuplicate: line.modelData.status === "duplicate"
            readonly property color textColor: line.isError ? Theme.red : (line.isDuplicate ? Theme.overlay0 : Theme.text)

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { Layout.preferredWidth: 40; text: line.modelData.line; font.pixelSize: 13; color: Theme.overlay0 }
                Text { Layout.preferredWidth: 90; text: line.modelData.dateText; font.pixelSize: 13; color: line.textColor }
                Text {
                    Layout.fillWidth: true
                    text: line.modelData.asset + (line.modelData.newAsset && !line.isError ? "  " + qsTr("(new)") : "")
                    elide: Text.ElideRight
                    font.pixelSize: 13
                    color: line.textColor
                }
                Text { Layout.preferredWidth: 90; text: line.modelData.kindText; font.pixelSize: 13; color: line.textColor }
                Text { Layout.preferredWidth: 90; text: line.modelData.unitsText; font.pixelSize: 13; color: line.textColor; horizontalAlignment: Text.AlignRight }
                Text { Layout.preferredWidth: 90; text: line.modelData.priceText; font.pixelSize: 13; color: line.textColor; horizontalAlignment: Text.AlignRight }
                Text { Layout.preferredWidth: 70; text: line.modelData.feesText; font.pixelSize: 13; color: line.textColor; horizontalAlignment: Text.AlignRight }
            }
            Text {
                visible: line.isError || line.isDuplicate
                Layout.fillWidth: true
                Layout.leftMargin: 48
                wrapMode: Text.WordWrap
                text: line.isError ? line.modelData.message : qsTr("Already in the account: not added again.")
                font.pixelSize: 12
                color: line.isError ? Theme.red : Theme.overlay0
            }
        }
    }

    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        root.linker.begin()
        if (root.investments.importHistory(root.fileText)) {
            root.imported(root.investments.importResult)
            close()
            root.linker.propose()
        } else {
            root.message = root.investments.error
            root.refresh()
        }
    }
}
