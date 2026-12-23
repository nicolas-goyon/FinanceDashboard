pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import FinanceDashboard

// ── DatabaseSyncCard ─────────────────────────────────────────────────────────
// "Sync two computers" of the Database Management page: export the data to a
// file encrypted with a password, import this file on the other computer
// (DatabaseSyncController).
//
//   Export: the password (two times), then the place of the file.
//   Import: the file, its password, the comparison with the data of this
//   computer, then the replacement.
ChartCard {
    id: root

    // The database was replaced: the page reloads the singletons.
    signal databaseReset()

    title: qsTr("Sync two computers")
    implicitHeight: syncCol.implicitHeight + 60

    DatabaseSyncController {
        id: sync
        onDatabaseReset: root.databaseReset()
    }

    component PasswordField: InputField {
        property bool shown: false
        Layout.fillWidth: true
        echoMode: shown ? TextInput.Normal : TextInput.Password
        inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
    }

    component ShowPassword: CheckBox {
        text: qsTr("Show the password")
        font.pixelSize: 13
        leftPadding: 0
        palette.windowText: Theme.text
    }

    component Note: Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        font.pixelSize: 13
        color: Theme.overlay0
    }

    ColumnLayout {
        id: syncCol
        anchors.fill: parent
        spacing: 12

        Note {
            text: qsTr("Export your data to an encrypted file, copy the file to your other computer, then import it "
                + "there. An import replaces all the data: it does not merge the changes of the two computers. So "
                + "export after your changes, and import before you continue on the other computer.")
        }

        Flow {
            Layout.fillWidth: true
            spacing: 10
            PillButton {
                text: qsTr("Export…")
                variant: "primary"
                onClicked: exportDialog.openNew()
            }
            PillButton {
                text: qsTr("Import…")
                variant: "neutral"
                onClicked: openFileDialog.open()
            }
        }

        // What the last export or import did, or why it failed.
        Note {
            visible: sync.report.length > 0
            text: sync.report
            color: sync.failed ? Theme.red : Theme.subtext0
        }
    }

    // ── Export ───────────────────────────────────────────────────────────────
    FormDialog {
        id: exportDialog
        dialogTitle: qsTr("Export the data")
        saveText: qsTr("Choose the file…")
        preferredWidth: 440

        readonly property string problem: sync.passwordProblem(exportPassword.text, exportAgain.text)
        saveEnabled: problem.length === 0

        function openNew() {
            exportPassword.clear()
            exportAgain.clear()
            exportShow.checked = false
            open()
        }
        onOpened: exportPassword.forceActiveFocus()

        onSaveClicked: {
            saveFileDialog.selectedFile = sync.suggestedFile()
            saveFileDialog.open()
        }

        Note {
            text: qsTr("The password encrypts the file. The other computer asks for it. The app does not keep it: "
                + "without it, nobody can read the file, not even you.")
        }
        PasswordField {
            id: exportPassword
            shown: exportShow.checked
            placeholderText: qsTr("Password")
            onAccepted: exportAgain.forceActiveFocus()
        }
        PasswordField {
            id: exportAgain
            shown: exportShow.checked
            placeholderText: qsTr("Password again")
            onAccepted: {
                if (exportDialog.saveEnabled)
                    exportDialog.saveClicked()
            }
        }
        ShowPassword { id: exportShow }
        Note {
            // Always there, so that the dialog keeps its height.
            text: exportPassword.text.length > 0 ? exportDialog.problem : ""
            color: Theme.yellow
        }
    }

    FileDialog {
        id: saveFileDialog
        title: qsTr("Export the data")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "fdsync"
        nameFilters: [qsTr("Sync files (*.fdsync)")]
        onAccepted: {
            sync.exportTo(selectedFile, exportPassword.text)
            exportPassword.clear()
            exportAgain.clear()
            exportDialog.close()
        }
    }

    // ── Import ───────────────────────────────────────────────────────────────
    FileDialog {
        id: openFileDialog
        title: qsTr("Choose the sync file")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Sync files (*.fdsync)"), qsTr("All files (*)")]
        onAccepted: passwordDialog.openFor(selectedFile)
    }

    FormDialog {
        id: passwordDialog
        dialogTitle: qsTr("Import the data")
        saveText: qsTr("Open")
        preferredWidth: 440
        saveEnabled: importPassword.text.length > 0

        property url file
        property string error: ""

        function openFor(url) {
            file = url
            error = ""
            importPassword.clear()
            importShow.checked = false
            open()
        }
        // Not in openFor(): the file dialog gives the focus back when it closes.
        onOpened: importPassword.forceActiveFocus()

        onSaveClicked: {
            error = sync.openFile(file, importPassword.text)
            if (error.length > 0) {
                importPassword.selectAll()
                importPassword.forceActiveFocus()
                return
            }
            importPassword.clear()
            close()
            compareDialog.open()
        }

        Note {
            text: sync.fileName(passwordDialog.file)
            color: Theme.text
        }
        PasswordField {
            id: importPassword
            shown: importShow.checked
            placeholderText: qsTr("Password of the file")
            onAccepted: {
                if (passwordDialog.saveEnabled)
                    passwordDialog.saveClicked()
            }
        }
        ShowPassword { id: importShow }
        Note {
            text: passwordDialog.error
            color: Theme.red
        }
    }

    FormDialog {
        id: compareDialog
        dialogTitle: qsTr("Replace the data of this computer?")
        saveText: qsTr("Replace the data")
        saveEnabled: sync.canImport
        preferredWidth: 560

        onSaveClicked: {
            sync.importOpened()
            close()
        }
        onClosed: sync.discardOpened()

        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 16
            rowSpacing: 8

            Item { Layout.preferredWidth: 1; Layout.preferredHeight: 1 }
            Note { text: qsTr("This computer"); font.bold: true; color: Theme.subtext0; Layout.preferredWidth: 1 }
            Note { text: qsTr("The file"); font.bold: true; color: Theme.subtext0; Layout.preferredWidth: 1 }

            Repeater {
                // Three cells for each line of the comparison.
                model: sync.comparison.reduce((cells, line) => cells.concat([line.label, line.here, line.file]), [])
                delegate: Note {
                    required property string modelData
                    required property int index
                    Layout.preferredWidth: 1
                    text: modelData
                    color: index % 3 === 0 ? Theme.overlay0 : Theme.text
                }
            }
        }
        Note {
            text: sync.stateText
            font.pixelSize: 14
            color: sync.losesData ? Theme.red : Theme.text
        }
        Note {
            visible: sync.canImport
            text: qsTr("The data of this computer from before the import are kept in a file next to the database.")
        }
    }
}
