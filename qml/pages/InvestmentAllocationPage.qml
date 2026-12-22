pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments → Asset Allocation ──────────────────────────────────────────
// How the value of the assets is shared today, by asset or by category, for
// an account and a category of assets (InvestmentAnalysisController). A click
// on a slice or on a row of the legend shows its share in the centre of the
// donut. Read only.
Item {
    id: page

    signal closeRequested()

    InvestmentAnalysisController {
        id: analysis
        onChanged: page.fill()
    }

    function fill() {
        var slices = analysis.allocationSlices
        var items = []
        for (var i = 0; i < slices.length; i++)
            items.push({ label: slices[i].label, value: slices[i].value })
        donut.setSlices(items)
    }

    Component.onCompleted: page.fill()

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                // No back arrow: the tabs under the top bar lead to the other pages of the section.
                title: qsTr("Asset Allocation")
                onBackClicked: page.closeRequested()
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("How the value of the assets is shared today: units held × latest price.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            Flow {
                Layout.fillWidth: true
                spacing: 12

                InvestmentFilterBar {
                    controller: analysis
                    showPeriod: false
                }
                ChipGroup {
                    topPadding: 7
                    model: [
                        { value: "asset", label: qsTr("By asset") },
                        { value: "category", label: qsTr("By category") }
                    ]
                    current: analysis.groupBy
                    onPicked: (value) => analysis.groupBy = value
                }
            }

            EmptyState {
                visible: analysis.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }
            EmptyState {
                visible: analysis.accountNames.length > 0 && analysis.allocationRows.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No asset with a value for these filters.")
            }

            KpiGrid {
                visible: analysis.allocationRows.length > 0
                Layout.fillWidth: true
                kpis: analysis.allocationKpis
            }

            ChartCard {
                visible: analysis.allocationRows.length > 0
                Layout.fillWidth: true
                implicitHeight: 340
                title: analysis.groupBy === "category" ? qsTr("Allocation by category — click a slice")
                                                       : qsTr("Allocation by asset — click a slice")

                DonutChart {
                    id: donut
                    anchors.fill: parent
                    suffix: " " + analysis.currencySymbol
                }
            }

            ChartCard {
                visible: analysis.allocationRows.length > 0
                Layout.fillWidth: true
                implicitHeight: allocationTable.implicitHeight + 50
                title: analysis.groupBy === "category" ? qsTr("Categories") : qsTr("Assets")

                DataTable {
                    id: allocationTable
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: analysis.allocationRows
                    columns: [
                        { title: analysis.groupBy === "category" ? qsTr("Category") : qsTr("Asset"), role: "name", width: 0, bold: true },
                        { title: analysis.groupBy === "category" ? qsTr("Assets") : qsTr("Category"), role: "detail", width: 130, muted: true },
                        { title: qsTr("Value"), role: "valueText", width: 120, align: "right" },
                        { title: qsTr("Share"), role: "shareText", width: 70, align: "right", bold: true,
                          info: qsTr("The weight of the line in the total."),
                          method: qsTr("value of the line ÷ value of all the lines.") },
                        { title: qsTr("Cost"), role: "costText", width: 120, align: "right", muted: true,
                          info: qsTr("What the units that you still hold cost you, with the buying fees."),
                          method: qsTr("units held × average cost of a unit.") },
                        { title: qsTr("Unrealized"), role: "gainText", width: 120, align: "right", toneRole: "tone",
                          info: qsTr("What you would gain or lose if you sold the line at the last known price."),
                          method: qsTr("value − cost. In %: gain ÷ cost.") },
                        { title: qsTr("%"), role: "gainPctText", width: 80, align: "right", toneRole: "tone" }
                    ]
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
