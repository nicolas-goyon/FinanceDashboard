import QtQuick
import QtQuick.Layouts

// ── MonthField ───────────────────────────────────────────────────────────────
// A month and a year, in two lists.
//   year, month: the date. With `optional`, year 0 is no limit
//   picked(year, month): the user chose another one
RowLayout {
    id: root

    property int year: 0
    property int month: 1
    property int firstYear: new Date().getFullYear()
    property int yearCount: 41
    property bool optional: false

    signal picked(int year, int month)

    readonly property var years: {
        const list = root.optional ? [{ value: 0, label: qsTr("no limit") }] : []
        // A date outside the range stays in the list.
        if (root.year > 0 && root.year < root.firstYear)
            list.push({ value: root.year, label: String(root.year) })
        for (let i = 0; i < root.yearCount; ++i)
            list.push({ value: root.firstYear + i, label: String(root.firstYear + i) })
        if (root.year >= root.firstYear + root.yearCount)
            list.push({ value: root.year, label: String(root.year) })
        return list
    }
    readonly property var months: {
        const list = []
        for (let i = 0; i < 12; ++i)
            list.push(Qt.locale().standaloneMonthName(i, Locale.LongFormat))
        return list
    }

    // A choice breaks the binding of currentIndex: set it from here.
    function show() {
        monthBox.currentIndex = root.month - 1
        yearBox.currentIndex = root.years.findIndex((entry) => entry.value === root.year)
    }

    spacing: 6
    onYearChanged: root.show()
    onMonthChanged: root.show()
    Component.onCompleted: root.show()

    SelectBox {
        id: monthBox
        objectName: "monthFieldMonth"
        visible: root.year > 0
        Layout.fillWidth: true
        Layout.maximumWidth: 150
        Layout.minimumWidth: 60
        model: root.months
        onActivated: (index) => {
            root.picked(root.year, index + 1)
            root.show()
        }
    }
    SelectBox {
        id: yearBox
        objectName: "monthFieldYear"
        Layout.preferredWidth: 100
        Layout.fillWidth: root.year === 0
        model: root.years
        textRole: "label"
        // A new list puts the index back to 0.
        onCountChanged: root.show()
        onModelChanged: root.show()
        onActivated: (index) => {
            root.picked(root.years[index].value, root.month)
            root.show()
        }
    }
}
