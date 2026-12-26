pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Projects — PROJECT.md page 5 ──────────────────────────────────────────────
// LIST view: all projects as cards + "New project" form (Popup).
// DETAIL view: KPIs · projection vs target chart · loan simulator.
// Projects are [MOCK]; loan scenarios use the real annuity formula (C++).

Item {
    id: page

    property bool showDetail: false

    // Reads a number typed in French or English: "3,5", "3.5", "40 000"
    // (spaces, no-break spaces and narrow no-break spaces are thousands
    // separators). Returns NaN for anything else, so a field never reads
    // "3,5" as 3 or "40 000" as 40 without a message (#75).
    function parseNumber(text) {
        var s = text.trim().replace(/[\s\u00a0\u202f]/g, "").replace(",", ".")
        return /^-?\d+(\.\d+)?$/.test(s) ? Number(s) : NaN
    }
    function parseWholeNumber(text) {
        var s = text.trim().replace(/[\s\u00a0\u202f]/g, "")
        return /^\d+$/.test(s) ? Number(s) : NaN
    }

    ProjectsController { id: controller }

    function rebuildChart() {
        projectionSeries.clear()
        targetSeries.clear()
        var t = controller.projectionTimestamps()
        var v = controller.projectionValues()
        for (var i = 0; i < t.length; i++)
            projectionSeries.append(t[i], v[i])
        if (t.length > 0) {
            targetSeries.append(t[0], controller.targetAmount)
            targetSeries.append(t[t.length - 1], controller.targetAmount)
        }
    }

    Component.onCompleted: rebuildChart()
    // The page stays loaded: the accounts can change on another one.
    onVisibleChanged: {
        if (visible)
            controller.reload()
    }
    Connections {
        target: controller
        function onProjectChanged() { page.rebuildChart() }
    }

    // ══════════════════════════ LIST VIEW ════════════════════════════════════
    ScrollView {
        visible: !page.showDetail
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Projects")
                mock: true

                PillButton {
                    text: qsTr("＋  New project")
                    variant: "primary"
                    height: 32
                    onClicked: newProjectDialog.open()
                }
            }

            Flow {
                Layout.fillWidth: true
                Layout.minimumWidth: 0 // else the layout keeps it as wide as one line
                spacing: 14

                Repeater {
                    model: controller.projectCards
                    delegate: Rectangle {
                        id: projectCard
                        property bool selectableText: true // see TextSelectionLayer
                        required property var modelData
                        required property int index

                        width: 320
                        height: cardCol.implicitHeight + 28
                        radius: 8
                        color: cardHover.hovered ? Theme.surfaceHover : Theme.base
                        border.color: cardHover.hovered ? Theme.blue : Theme.surface0

                        HoverHandler { id: cardHover }
                        TapHandler {
                            onTapped: {
                                controller.currentProject = projectCard.index
                                page.showDetail = true
                            }
                        }

                        ColumnLayout {
                            id: cardCol
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true
                                    text: projectCard.modelData.name
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: Theme.text
                                    elide: Text.ElideRight
                                }
                                StatusBadge {
                                    // Was "#3d1a28" with no border — a transposed-digit
                                    // typo (every other danger badge in the app uses
                                    // "#3d2028") and the one badge missing a border.
                                    // Routing through StatusBadge fixes both.
                                    variant: projectCard.modelData.onTrack ? "success" : "danger"
                                    pillHeight: 20
                                    text: projectCard.modelData.onTrack ? qsTr("on track") : qsTr("gap %1").arg(projectCard.modelData.gapText)
                                }
                            }

                            Text {
                                visible: text.length > 0
                                Layout.fillWidth: true
                                text: projectCard.modelData.accountText
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }

                            // Progress bar (earmarked / target)
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 8
                                    radius: 4
                                    color: Theme.crust
                                    Rectangle {
                                        width: parent.width * projectCard.modelData.progressPct
                                        height: parent.height
                                        radius: 4
                                        color: Theme.blue
                                    }
                                }
                                Text {
                                    text: Math.round(projectCard.modelData.progressPct * 100) + " %"
                                    font.pixelSize: 14
                                    color: Theme.overlay0
                                }
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                rowSpacing: 3
                                columnSpacing: 16

                                Text { text: qsTr("Target");     font.pixelSize: 13; color: Theme.overlay0 }
                                Text { text: projectCard.modelData.targetText;     font.pixelSize: 15; font.bold: true; color: Theme.text }
                                Text { text: qsTr("Saved");      font.pixelSize: 13; color: Theme.overlay0 }
                                Text { text: projectCard.modelData.earmarkedText + "   (" + projectCard.modelData.monthlyText + ")"; font.pixelSize: 15; color: Theme.text }
                                Text { text: qsTr("Target date"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { text: projectCard.modelData.targetDateText; font.pixelSize: 15; color: Theme.text }
                                Text { text: qsTr("Completion"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { text: projectCard.modelData.completionText; font.pixelSize: 15; color: projectCard.modelData.onTrack ? Theme.green : Theme.yellow }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ══════════════════════════ DETAIL VIEW ══════════════════════════════════
    ScrollView {
        visible: page.showDetail
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            RowLayout {
                spacing: 12
                PillButton {
                    text: qsTr("←  All projects")
                    variant: "neutral"
                    onClicked: page.showDetail = false
                }
                Text {
                    text: controller.projectNames[controller.currentProject] ?? ""
                    font.pixelSize: 23
                    font.bold: true
                    color: Theme.text
                }
                Item { Layout.fillWidth: true }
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

            Text {
                objectName: "projectAccountNote"
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: controller.accountNote
                font.pixelSize: 13
                color: Theme.overlay0
            }

            // ── Projection vs target ──────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: 340
                title: qsTr("Projected savings vs target (€)")
                info: qsTr("What you will have saved each month until the target date, against the target (red line).")
                method: qsTr("amount already saved, plus one contribution each month, plus the interest when the project is on a savings account.")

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
                        max: controller.chartMax
                        labelFormat: "%.0f"
                        labelDelegate: Component { MoneyAxisLabel {} }
                    }

                    LineSeries {
                        id: projectionSeries
                        name: qsTr("Projected savings")
                        color: Theme.blue
                        width: 2
                        pointDelegate: Component {
                            HoverPoint { seriesName: qsTr("Projected"); pointColor: Theme.blue }
                        }
                    }
                    LineSeries {
                        id: targetSeries
                        name: qsTr("Target")
                        color: Theme.red
                        width: 1.5
                    }
                }
            }

            // ── Loan simulator ────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: loanCol.implicitHeight + 50
                title: qsTr("Loan simulator — funding the gap")

                ColumnLayout {
                    id: loanCol
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        spacing: 10
                        Text { text: qsTr("Annual rate:"); font.pixelSize: 15; color: Theme.overlay0 }
                        // Set from the controller, not bound: a keystroke breaks a binding.
                        // After each edit the field shows the rate that the controller
                        // applies, so a refused value does not stay on screen (#66).
                        TextField {
                            id: rateField
                            Layout.preferredWidth: 80
                            Component.onCompleted: text = controller.loanRatePct.toFixed(2)
                            color: Theme.text
                            font.pixelSize: 15
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            background: Rectangle {
                                color: Theme.inputBg
                                radius: Theme.radiusControl
                                border.color: rateField.activeFocus ? Theme.blue : Theme.surface1
                            }
                            onEditingFinished: {
                                var v = page.parseNumber(text)
                                if (!isNaN(v))
                                    controller.loanRatePct = v
                                text = controller.loanRatePct.toFixed(2)
                            }
                            Connections {
                                target: controller
                                function onLoanChanged() {
                                    if (!rateField.activeFocus)
                                        rateField.text = controller.loanRatePct.toFixed(2)
                                }
                            }
                        }
                        Text { text: qsTr("%   —   rates are entered manually (no market data)"); font.pixelSize: 14; color: Theme.overlay0 }
                        Item { Layout.fillWidth: true }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        color: Theme.mantle
                        radius: 4
                        RowLayout {
                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                            Text { Layout.preferredWidth: 180; text: qsTr("Scenario");        font.pixelSize: 14; font.bold: true; color: Theme.overlay0 }
                            InfoLabel {
                                Layout.fillWidth: true
                                alignRight: true
                                text: qsTr("Monthly payment")
                                font.pixelSize: 14
                                font.bold: true
                                info: qsTr("The fixed amount to pay back each month.")
                                method: qsTr("the payment that clears the loan and its interest in equal monthly amounts, at the annual rate ÷ 12.")
                            }
                            InfoLabel {
                                Layout.preferredWidth: 140
                                Layout.maximumWidth: 140
                                alignRight: true
                                text: qsTr("Total interest")
                                font.pixelSize: 14
                                font.bold: true
                                info: qsTr("What the loan costs you.")
                                method: qsTr("total cost − amount borrowed.")
                            }
                            InfoLabel {
                                Layout.preferredWidth: 140
                                Layout.maximumWidth: 140
                                alignRight: true
                                text: qsTr("Total cost")
                                font.pixelSize: 14
                                font.bold: true
                                info: qsTr("All that you pay back, the loan and its interest.")
                                method: qsTr("monthly payment × number of months.")
                            }
                        }
                    }
                    Repeater {
                        model: controller.loanScenarios
                        delegate: TableRow {
                            id: loanRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 34
                            rowIndex: index
                            radius: 4
                            RowLayout {
                                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                Text { Layout.preferredWidth: 180; text: loanRow.modelData.label;         font.pixelSize: 15; color: Theme.text }
                                Text { Layout.fillWidth: true;     text: loanRow.modelData.monthly;       font.pixelSize: 15; font.bold: true; color: Theme.blue; horizontalAlignment: Text.AlignRight }
                                Text { Layout.preferredWidth: 140; text: loanRow.modelData.totalInterest; font.pixelSize: 15; color: Theme.red; horizontalAlignment: Text.AlignRight }
                                Text { Layout.preferredWidth: 140; text: loanRow.modelData.totalCost;     font.pixelSize: 15; color: Theme.text; horizontalAlignment: Text.AlignRight }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: saveVsBorrow.implicitHeight + 20
                        color: Theme.mantle
                        radius: 6
                        border.color: Theme.surface0
                        Text {
                            id: saveVsBorrow
                            anchors { fill: parent; margins: 10 }
                            text: "⚖  " + controller.saveVsBorrowText
                            wrapMode: Text.WordWrap
                            font.pixelSize: 15
                            color: Theme.text
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ══════════════════════════ NEW PROJECT DIALOG ═══════════════════════════
    FormDialog {
        id: newProjectDialog
        dialogTitle: qsTr("New project")
        saveText: qsTr("Create")
        preferredWidth: 420

        FormRow { id: fName;      label: qsTr("Name");                     labelWidth: 180; placeholderText: qsTr("e.g. House deposit") }
        FormRow { id: fTarget;    label: qsTr("Target amount (€)");        labelWidth: 180; placeholderText: "40000" }
        FormRow { id: fMonths;    label: qsTr("Months until target");      labelWidth: 180; placeholderText: "36" }
        RowLayout {
            visible: controller.savingsAccounts.length > 1
            Layout.fillWidth: true
            spacing: 10
            Text { Layout.preferredWidth: 180; text: qsTr("Savings account"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: fAccount
                objectName: "projectAccount"
                Layout.fillWidth: true
                model: controller.savingsAccounts
                textRole: "name"
                // The balance and the usual payment of the account, to correct.
                onActivated: {
                    const account = controller.savingsAccounts[currentIndex]
                    if (account.id >= 0) {
                        fEarmarked.text = String(account.balance)
                        fMonthly.text = String(account.monthly)
                    }
                }
            }
        }
        Text {
            visible: fAccount.currentIndex > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("The projection follows the rate and the ceiling of this account. Lower \"Already saved\" if only a part of it is for the project.")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        FormRow { id: fEarmarked; label: qsTr("Already saved (€)");        labelWidth: 180; placeholderText: "0" }
        FormRow { id: fMonthly;   label: qsTr("Monthly contribution (€)"); labelWidth: 180; placeholderText: "300" }

        // Why Create did nothing (#75). Empty when the form is correct.
        Text {
            id: newProjectError
            Layout.fillWidth: true
            visible: text.length > 0
            wrapMode: Text.WordWrap
            font.pixelSize: 13
            color: Theme.red
        }

        onAboutToShow: {
            controller.reload()
            fAccount.currentIndex = 0
        }
        onOpened: newProjectError.text = ""

        onSaveClicked: {
            var target = page.parseNumber(fTarget.text)
            var months = page.parseWholeNumber(fMonths.text)
            // An empty optional field is 0.
            var saved = fEarmarked.text.trim().length > 0 ? page.parseNumber(fEarmarked.text) : 0
            var monthly = fMonthly.text.trim().length > 0 ? page.parseNumber(fMonthly.text) : 0
            var bad = []
            if (fName.text.trim().length === 0) bad.push(qsTr("a name"))
            if (isNaN(target) || target <= 0) bad.push(qsTr("a target amount above 0"))
            if (isNaN(months) || months < 1 || months > 1200) bad.push(qsTr("a number of months from 1 to 1200"))
            if (isNaN(saved)) bad.push(qsTr("a number for \"Already saved\""))
            if (isNaN(monthly)) bad.push(qsTr("a number for \"Monthly contribution\""))
            if (bad.length > 0) {
                newProjectError.text = qsTr("Enter %1. Numbers can be written 40 000 or 3,5.").arg(bad.join(", "))
                return
            }
            if (!controller.addProject(fName.text, target, months, saved, monthly,
                                       controller.savingsAccounts[Math.max(0, fAccount.currentIndex)].id)) {
                newProjectError.text = qsTr("The project was not created. Check the values.")
                return
            }
            fName.text = ""
            fTarget.text = ""
            fMonths.text = ""
            fEarmarked.text = ""
            fMonthly.text = ""
            close()
            page.showDetail = true   // controller selected the new one
        }
    }
}
