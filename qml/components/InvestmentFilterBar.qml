import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── InvestmentFilterBar ──────────────────────────────────────────────────────
// The filters of the "Portfolio vs Deposits" and "Monthly Performance" pages
// (InvestmentAnalysisController): the account, the category of the assets and
// the period. A Flow: the filters go to a second line in a narrow window.
Flow {
    id: root

    required property InvestmentAnalysisController controller

    spacing: 12

    // [{ value, label }]: the periods, in months (0: since the first operation).
    readonly property var periods: [
        { value: 6, label: qsTr("6 M") },
        { value: 12, label: qsTr("1 Y") },
        { value: 24, label: qsTr("2 Y") },
        { value: 36, label: qsTr("3 Y") },
        { value: 60, label: qsTr("5 Y") },
        { value: 0, label: qsTr("All") }
    ]

    function categoryIndex() {
        var options = root.controller.categoryOptions
        for (var i = 0; i < options.length; ++i)
            if (options[i].value === root.controller.category)
                return i
        return 0
    }

    SelectBox {
        visible: root.controller.accountNames.length > 1
        width: 220
        model: root.controller.accountNames
        currentIndex: root.controller.accountIndex
        onActivated: root.controller.accountIndex = currentIndex
    }
    SelectBox {
        visible: root.controller.categoryOptions.length > 2
        width: 200
        model: root.controller.categoryOptions
        textRole: "label"
        valueRole: "value"
        currentIndex: root.categoryIndex()
        onActivated: root.controller.category = currentValue
    }
    ChipGroup {
        // Aligned with the middle of the combo boxes (40 px high).
        topPadding: 7
        model: root.periods
        current: root.controller.months
        onPicked: (value) => root.controller.months = value
    }
}
