pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Savings — PROJECT.md page 3 ───────────────────────────────────────────────
// Balance lines per account · ceiling progress bars · yearly interest bars.
// From the savings accounts of the net worth (#211).

Item {
    id: page

    // A new account of the kind "savings" (the form of Manage Accounts).
    signal newAccountRequested(string kind)
    // A click on an account opens its tab (SavingsAccountPage).
    signal accountRequested(int accountId)

    SavingsController { id: controller }

    // The name and colour of slot i (controller.seriesSlots). An unused slot
    // has an empty name: its line and its bars are hidden.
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
        yearAxis.categories = controller.yearLabels
        var sets = [interest0, interest1, interest2, interest3]
        for (var j = 0; j < sets.length; j++)
            sets[j].values = controller.interestValues(j)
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

                    // A narrow window hides the interest and the ceiling.
                    readonly property bool wide: width > 780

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
                            info: qsTr("How full the account is, for a regulated account (Livret A, LDDS…).")
                            method: qsTr("balance ÷ legal ceiling of the type of account.")
                        }
                        InfoLabel {
                            visible: accountsCol.wide
                            Layout.preferredWidth: 180
                            Layout.maximumWidth: 180
                            alignRight: true
                            text: qsTr("Interest this year")
                            info: qsTr("The interest that the account received this year.")
                            method: qsTr("the sum of the credits since 1 January whose category, name or description says \"interest\".")
                        }
                        InfoLabel {
                            Layout.preferredWidth: 180
                            Layout.maximumWidth: 180
                            alignRight: true
                            text: qsTr("Change this year")
                            info: qsTr("How much the balance changed this year, with the interest. The money already there when the data of the account begins does not count.")
                            method: qsTr("balance today − balance on 1 January, or the first balance when the account starts later.")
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
                                Text { visible: accountsCol.wide; Layout.preferredWidth: 180; horizontalAlignment: Text.AlignRight; text: accountRow.modelData.interestText; font.pixelSize: 14; color: Theme.subtext0 }
                                Text {
                                    Layout.preferredWidth: 180
                                    horizontalAlignment: Text.AlignRight
                                    text: accountRow.modelData.changeText
                                    font.pixelSize: 14
                                    color: accountRow.modelData.changeTone > 0 ? Theme.green
                                         : accountRow.modelData.changeTone < 0 ? Theme.red : Theme.subtext0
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
                info: qsTr("How full each regulated account is. The interest can take the balance above the ceiling.")
                method: qsTr("balance ÷ legal ceiling of the type of account.")

                ColumnLayout {
                    id: goalsCol
                    anchors.fill: parent
                    spacing: 14

                    EmptyState {
                        visible: controller.goals.length === 0
                        message: qsTr("No regulated savings account (Livret A, LDDS, LEP, PEL, CEL, Livret Jeune).")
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

            // ── Interest per year ─────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: 320
                title: qsTr("Interest earned per year (€)")
                info: qsTr("The interest that the same four accounts received each year.")
                method: qsTr("the sum of the credits of the year whose category, name or description says \"interest\".")

                GraphsView {
                    anchors.fill: parent
                    theme: ChartTheme {}

                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: 0
                        max: controller.interestMax
                        labelFormat: "%.0f"
                        labelDelegate: Component { MoneyAxisLabel {} }
                    }

                    BarSeries {
                        barDelegate: Component { HoverBar {} }

                        // Filled by page.fill().
                        axisX: BarCategoryAxis { id: yearAxis; gridVisible: false; subGridVisible: false }
                        BarSet { id: interest0; label: page.slotName(0); color: page.slotColor(0) }
                        BarSet { id: interest1; label: page.slotName(1); color: page.slotColor(1) }
                        BarSet { id: interest2; label: page.slotName(2); color: page.slotColor(2) }
                        BarSet { id: interest3; label: page.slotName(3); color: page.slotColor(3) }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
