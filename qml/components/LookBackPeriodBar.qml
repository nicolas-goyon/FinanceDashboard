import QtQuick
import QtQuick.Layouts

// ── LookBackPeriodBar ────────────────────────────────────────────────────────
// The choice of the period of the two Look back pages (calc/LookBackPeriod.h):
// a chip for each period, and the first and the last day of "Custom period".
// It changes nothing itself: the page gives the values of its controller, and
// writes the choice back.
Flow {
    id: root

    property var periodOptions: [] // [{ value, label }]
    property int period: 0
    property bool ownPeriod: false
    // "yyyy-MM-dd"
    property string startText: ""
    property string endText: ""

    signal periodPicked(int value)
    // On each change of a field, also when the date is not complete.
    signal startEdited(string text)
    signal endEdited(string text)

    spacing: 12

    Text {
        height: Theme.controlHeight
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Period")
        font.pixelSize: 14
        color: Theme.overlay0
    }
    ChipGroup {
        objectName: "periodChips"
        // In the middle of the fields.
        topPadding: 7
        model: root.periodOptions
        current: root.period
        onPicked: (value) => root.periodPicked(value)
    }
    DateField {
        objectName: "startField"
        visible: root.ownPeriod
        width: 210
        label: qsTr("From")
        labelWidth: 26
        onVisibleChanged: if (visible) text = root.startText
        onTextChanged: if (visible) root.startEdited(text)
    }
    DateField {
        objectName: "endField"
        visible: root.ownPeriod
        width: 210
        label: qsTr("To")
        labelWidth: 26
        onVisibleChanged: if (visible) text = root.endText
        onTextChanged: if (visible) root.endEdited(text)
    }
}
