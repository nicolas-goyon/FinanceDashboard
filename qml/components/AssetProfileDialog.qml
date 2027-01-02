pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── AssetProfileDialog ───────────────────────────────────────────────────────
// Where the companies of each line are, what they do and the currency that the
// value depends on (AssetProfileController). When the online link or the name
// of the fund tells them, the empty lists are filled with a proposal, marked as such. "Save" writes the choices
// and the proposals.
//   openFor(assetId): one line, or -1 for every line held
//   saved():          the choices are written
FormDialog {
    id: root

    signal saved()

    function openFor(assetId) {
        profiles.load(assetId)
        open()
    }

    preferredWidth: 940
    dialogTitle: profiles.count === 1 ? qsTr("Classify the line") : qsTr("Classify the lines")
    headerText: profiles.running ? qsTr("Reading the proposals…") : ""

    AssetProfileController { id: profiles }

    // The four columns do not fit in a narrow window: the lists go under the name.
    readonly property bool wide: root.width > 760

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The risk currency is the one of the companies that you hold, not the one of the price. An ETF of American "
            + "stocks with a price in euros has a risk in dollars, except when it is hedged against the exchange rate.")
        font.pixelSize: 13
        color: Theme.overlay0
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        visible: profiles.proposedCount > 0 || profiles.missingCount > 0
        text: {
            const parts = []
            if (profiles.proposedCount > 0)
                parts.push(qsTr("%n value(s) proposed from the online link or from the name of the fund: check them.", "", profiles.proposedCount))
            if (profiles.missingCount > 0)
                parts.push(qsTr("%n value(s) to choose: neither the online link nor the name gives them.", "", profiles.missingCount))
            return parts.join(" ")
        }
        font.pixelSize: 13
        color: Theme.text
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        visible: profiles.failed
        text: qsTr("Could not read some proposals. You can choose the values yourself.")
        font.pixelSize: 13
        color: Theme.red
    }

    RowLayout {
        visible: root.wide && profiles.count > 1
        spacing: 10
        ColumnTitle { Layout.fillWidth: true; Layout.preferredWidth: 1; text: qsTr("Line") }
        ColumnTitle { Layout.preferredWidth: 190; text: qsTr("Location") }
        ColumnTitle { Layout.preferredWidth: 190; text: qsTr("Sector") }
        ColumnTitle { Layout.preferredWidth: 190; text: qsTr("Risk currency") }
    }

    Repeater {
        model: profiles
        delegate: GridLayout {
            id: line
            required property int index
            required property string name
            required property string detail
            required property string region
            required property string sector
            required property string currency
            required property bool regionProposed
            required property bool sectorProposed
            required property bool currencyProposed

            Layout.fillWidth: true
            columns: root.wide ? 4 : 1
            columnSpacing: 10
            rowSpacing: 4

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: line.name
                    font.pixelSize: 14
                    font.bold: true
                    color: Theme.text
                }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: line.detail
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
            }
            Choice {
                options: profiles.regionOptions
                value: line.region
                proposed: line.regionProposed
                onChosen: (value) => profiles.setValue(line.index, AssetProfileController.Region, value)
            }
            Choice {
                options: profiles.sectorOptions
                value: line.sector
                proposed: line.sectorProposed
                onChosen: (value) => profiles.setValue(line.index, AssetProfileController.Sector, value)
            }
            Choice {
                options: profiles.currencyOptions
                value: line.currency
                proposed: line.currencyProposed
                onChosen: (value) => profiles.setValue(line.index, AssetProfileController.Currency, value)
            }
        }
    }

    Text {
        visible: profiles.error.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: profiles.error
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (profiles.save()) {
            root.saved()
            root.close()
        }
    }

    component ColumnTitle: Text {
        font.pixelSize: 13
        color: Theme.overlay0
    }

    component Choice: ColumnLayout {
        id: choice
        property var options: []
        property string value: ""
        property bool proposed: false
        signal chosen(string value)

        Layout.preferredWidth: 190
        Layout.fillWidth: !root.wide
        Layout.alignment: Qt.AlignTop
        spacing: 1

        SelectBox {
            Layout.fillWidth: true
            model: choice.options
            textRole: "label"
            valueRole: "value"
            currentIndex: choice.options.findIndex(option => option.value === choice.value)
            onActivated: choice.chosen(currentValue)
        }
        Text {
            text: choice.proposed ? qsTr("proposed") : (choice.value.length === 0 ? qsTr("to choose") : " ")
            font.pixelSize: 11
            color: choice.proposed ? Theme.blue : Theme.yellow
        }
    }
}
