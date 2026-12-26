pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Savings — PROJECT.md page 3 ───────────────────────────────────────────────
// Value against money paid in, gains and return per year · balance lines per
// account · ceiling progress bars · gains of each year.
// From the savings accounts of the net worth (#211).

Item {
    id: page

    // A new account of the kind "savings" (the form of Manage Accounts).
    signal newAccountRequested(string kind)
    // A click on an account opens its tab (SavingsAccountPage).
    signal accountRequested(int accountId)

    SavingsController { id: controller }

    // The name and colour of slot i (controller.seriesSlots). An unused slot
    // has an empty name: its line is hidden.
    function slotName(i) {
        return i < controller.seriesSlots.length ? controller.seriesSlots[i].name : ""
    }
    function slotColor(i) {
        return i < controller.seriesSlots.length ? Theme.adapt(controller.seriesSlots[i].color) : Theme.overlay0
    }

    function fill() {
        var lines = [line0, line1, line2, line3]
        var t = controller.timestamps()
        for (var k = 0; k < lines.length; k++) {
            lines[k].clear()
            var v = controller.accountValues(k)
            for (var i = 0; i < v.length; i++)
                lines[k].append(t[i], v[i])
        }
    }

    Component.onCompleted: page.fill()
    // The page stays loaded in the StackLayout: read the data again each time
    // it is shown.
    // A new or changed account (the "＋ … account" buttons): read the data again,
    // so that the new account shows at once.
    Connections {
        target: AccountController
        function onAccountsChanged() {
            if (page.visible) {
                controller.reload()
                page.fill()
            }
        }
    }
    onVisibleChanged: {
        if (visible) {
            controller.reload()
            page.fill()
        }
    }


    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Savings")
                PillButton {
                    objectName: "newSavingsAccount"
                    height: 36
                    text: qsTr("+ Savings account")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.newAccountRequested("savings")
                }
            }

            EmptyState {
                visible: !controller.hasData
                message: qsTr("No savings account in your net worth yet. Give an account the category \"Savings\" "
                    + "(or a type such as Livret A or LDDS) in Accounts → Manage Accounts.")
            }

            RateNote {
                Layout.fillWidth: true
                note: controller.rateNote
            }

            // ── KPI cards ─────────────────────────────────────────────────────
            // A grid, not a row (v0.3.3): as many cards on a line as have 200 px
            // or more, so a narrow window puts them on two lines instead of
            // cutting their values.
            GridLayout {
                Layout.fillWidth: true
                columns: Math.max(1, Math.min(controller.kpis.length, Math.floor((width + columnSpacing) / (200 + columnSpacing))))
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: controller.kpis
                    delegate: KpiCard {
                        required property var modelData
                        Layout.fillWidth: true
                        label: modelData.label
                        value: modelData.value
                        sub: modelData.sub
                        info: modelData.info
                        method: modelData.method
                        valueColor: modelData.color
                    }
                }
            }

            // ── The accounts ──────────────────────────────────────────────────
            // Every savings account, also outside the net worth.
            ChartCard {
                objectName: "savingsAccounts"
                visible: controller.accountRows.length > 0
                Layout.fillWidth: true
                implicitHeight: accountsCol.implicitHeight + 50
                title: qsTr("Accounts")

                ColumnLayout {
                    id: accountsCol
                    anchors.fill: parent
                    spacing: 0

                    // A narrow window hides the ceiling, the rate, the money paid in
                    // and the return per year.
                    readonly property bool wide: width > 970

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 10
                        Layout.rightMargin: 10
                        Layout.bottomMargin: 6
                        spacing: 10
                        Text { Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 200; text: qsTr("Account"); font.pixelSize: 13; color: Theme.overlay0 }
                        InfoLabel {
                            visible: accountsCol.wide
                            Layout.preferredWidth: 80
                            Layout.maximumWidth: 80
                            alignRight: true
                            text: qsTr("Ceiling")
                            info: qsTr("How full the account is, when it has a ceiling (Livret A, LDDS…).")
                            method: qsTr("balance ÷ ceiling of the account: yours, or else the legal one of its type.")
                        }
                        InfoLabel {
                            visible: accountsCol.wide
                            Layout.preferredWidth: 80
                            Layout.maximumWidth: 80
                            alignRight: true
                            text: qsTr("Rate")
                            info: qsTr("The rate that your bank pays today. Set it with \"Rate and ceiling\" on the page of the account.")
                        }
                        InfoLabel {
                            visible: accountsCol.wide
                            Layout.preferredWidth: 130
                            Layout.maximumWidth: 130
                            alignRight: true
                            text: qsTr("Money paid in")
                            info: qsTr("The money that you put in the account and that is still there, without what it earned.")
                            method: qsTr("deposits − withdrawals, without the interest. The money already there when the data of the account begins counts as paid in.")
                        }
                        InfoLabel {
                            visible: accountsCol.wide
                            Layout.preferredWidth: 150
                            Layout.maximumWidth: 150
                            alignRight: true
                            text: qsTr("Return per year")
                            info: qsTr("The rate of a year that gives the same result, to compare with the rate of the bank. A dash: less than 90 days of data.")
                            method: qsTr("the yearly rate at which each deposit, from its date to today, grows to the balance.")
                        }
                        InfoLabel {
                            Layout.preferredWidth: 180
                            Layout.maximumWidth: 180
                            alignRight: true
                            text: qsTr("Gains")
                            info: qsTr("What the account earned (or lost) since its first data: the interest, and the part of the valuations that no operation explains.")
                            method: qsTr("balance − money paid in. In %: gains ÷ money paid in.")
                        }
                        Text { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("Balance"); font.pixelSize: 13; color: Theme.overlay0 }
                        Item { Layout.preferredWidth: 16 }
                    }

                    Repeater {
                        model: controller.accountRows
                        delegate: TableRow {
                            id: accountRow
                            required property var modelData
                            required property int index
                            objectName: "savingsAccountRow_" + modelData.accountId
                            rowIndex: index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 48

                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                gesturePolicy: TapHandler.ReleaseWithinBounds
                                onTapped: page.accountRequested(accountRow.modelData.accountId)
                            }

                            RowLayout {
                                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 200
                                    spacing: 0
                                    Text { Layout.fillWidth: true; text: accountRow.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 15; font.bold: true; color: Theme.text }
                                    Text {
                                        visible: text.length > 0
                                        Layout.fillWidth: true
                                        text: [accountRow.modelData.type,
                                               accountRow.modelData.inNetWorth ? "" : qsTr("not in your net worth")]
                                            .filter(function (t) { return t.length > 0 }).join(" · ")
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: 12
                                        color: Theme.overlay0
                                    }
                                }
                                Text { visible: accountsCol.wide; Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.ceilingText.length > 0 ? accountRow.modelData.ceilingText : "—"; font.pixelSize: 14; color: Theme.subtext0 }
                                Text { visible: accountsCol.wide; Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.rateText.length > 0 ? accountRow.modelData.rateText : "—"; font.pixelSize: 14; color: Theme.subtext0 }
                                Text { visible: accountsCol.wide; Layout.preferredWidth: 130; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.paidInText; font.pixelSize: 14; color: Theme.subtext0 }
                                Text { visible: accountsCol.wide; Layout.preferredWidth: 150; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.annualText; font.pixelSize: 14; color: Theme.subtext0 }
                                Text {
                                    Layout.preferredWidth: 180
                                    horizontalAlignment: Text.AlignRight
                                    text: [accountRow.modelData.gainText, accountRow.modelData.gainPctText]
                                        .filter(function (t) { return t.length > 0 }).join(" · ")
                                    font.pixelSize: 14
                                    color: accountRow.modelData.gainTone > 0 ? Theme.green
                                         : accountRow.modelData.gainTone < 0 ? Theme.red : Theme.subtext0
                                }
                                Text { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.balanceText; font.pixelSize: 15; font.bold: true; color: Theme.text }
                                Text { Layout.preferredWidth: 16; horizontalAlignment: Text.AlignRight; text: "›"; font.pixelSize: 18; color: Theme.overlay0 }
                            }
                        }
                    }
                }
            }

            // ── Balances over time ────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: 340
                title: qsTr("Balance over time — per account (€)")
                info: qsTr("The balance of the four savings accounts of your net worth that hold the most.")
                method: qsTr("the balance at the end of each month, and the balance of today for the current month.")

                GraphsView {
                    anchors.fill: parent
                    theme: ChartTheme {}

                    axisX: DateTimeAxis {
                        gridVisible: false
                        subGridVisible: false
                        min: new Date(controller.minTimeMs)
                        max: new Date(controller.maxTimeMs)
                        // Month names in the language of the app (DateAxisLabel).
                        labelFormat: "yyyy-MM-dd"
                        labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
                    }
                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: 0
                        max: controller.balanceMax
                        labelFormat: "%.0f"
                        labelDelegate: Component { MoneyAxisLabel {} }
                    }

                    // Four static lines (the four accounts with the highest
                    // balance); filled by page.fill().
                    LineSeries {
                        id: line0
                        name: page.slotName(0)
                        visible: name.length > 0
                        color: page.slotColor(0)
                        width: 2
                        pointDelegate: Component { HoverPoint { seriesName: page.slotName(0); pointColor: page.slotColor(0) } }
                    }
                    LineSeries {
                        id: line1
                        name: page.slotName(1)
                        visible: name.length > 0
                        color: page.slotColor(1)
                        width: 2
                        pointDelegate: Component { HoverPoint { seriesName: page.slotName(1); pointColor: page.slotColor(1) } }
                    }
                    LineSeries {
                        id: line2
                        name: page.slotName(2)
                        visible: name.length > 0
                        color: page.slotColor(2)
                        width: 2
                        pointDelegate: Component { HoverPoint { seriesName: page.slotName(2); pointColor: page.slotColor(2) } }
                    }
                    LineSeries {
                        id: line3
                        name: page.slotName(3)
                        visible: name.length > 0
                        color: page.slotColor(3)
                        width: 2
                        pointDelegate: Component { HoverPoint { seriesName: page.slotName(3); pointColor: page.slotColor(3) } }
                    }
                }
            }

            // ── Progress toward ceilings / goals ──────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: goalsCol.implicitHeight + 50
                title: qsTr("Progress toward the ceilings")
                info: qsTr("How full each account with a ceiling is. The interest can take the balance above the ceiling.")
                method: qsTr("balance ÷ ceiling of the account: yours, or else the legal one of its type.")

                ColumnLayout {
                    id: goalsCol
                    anchors.fill: parent
                    spacing: 14

                    EmptyState {
                        visible: controller.goals.length === 0
                        message: qsTr("No savings account with a ceiling. Set one with \"Rate and ceiling\" on the page of an account.")
                    }

                    Repeater {
                        model: controller.goals
                        delegate: ColumnLayout {
                            id: goalRow
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true
                                    text: goalRow.modelData.label
                                    font.pixelSize: 15
                                    color: Theme.text
                                }
                                Text {
                                    text: goalRow.modelData.currentText + "  /  " + goalRow.modelData.targetText
                                    font.pixelSize: 14
                                    color: Theme.overlay0
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 8
                                radius: 4
                                color: Theme.crust
                                Rectangle {
                                    width: parent.width * goalRow.modelData.pct
                                    height: parent.height
                                    radius: 4
                                    color: Theme.adapt(goalRow.modelData.color)
                                }
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // ── Gains per year ────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: 320
                title: qsTr("Gains per year (€)")
                info: qsTr("What all the savings accounts of your net worth earned (or lost) each year.")
                method: qsTr("Interest: the credits of the year whose category, name or description says \"interest\". Valuations: the part of the valuations that no operation explains, in the year of the valuation.")

                HistoryBarChart {
                    id: gainsChart
                    anchors.fill: parent
                    labels: controller.yearLabels
                    // The first series always keeps its place: with no row of
                    // interest, the valuations are the first.
                    readonly property bool hasInterest: controller.yearInterest.some(value => value !== 0)
                    firstLabel: gainsChart.hasInterest ? qsTr("Interest") : qsTr("Valuations")
                    firstValues: gainsChart.hasInterest ? controller.yearInterest : controller.yearValuationGains
                    firstColor: gainsChart.hasInterest ? Theme.green : Theme.blue
                    secondLabel: qsTr("Valuations")
                    secondValues: gainsChart.hasInterest ? controller.yearValuationGains : []
                    secondColor: Theme.blue
                    signedValues: true
                    decimals: 2
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
