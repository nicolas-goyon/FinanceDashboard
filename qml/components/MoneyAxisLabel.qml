import QtQuick

// ── MoneyAxisLabel ───────────────────────────────────────────────────────────
// The label delegate of a ValueAxis of amounts (v0.3.3 redesign): a short
// amount, as in the finance apps, "12 k" for 12000 and "1,2 M" for 1200000,
// in the locale of the app. The unit is in the title of the chart.
//
//   axisY: ValueAxis {
//       labelFormat: "%.0f"
//       labelDelegate: Component { MoneyAxisLabel {} }
//   }
//
// AbstractAxis.labelDelegate: "This component should either be a Text
// component or contain property string text so that this property will be
// assigned the value of the label" (Qt Graphs docs). The axis gives the value
// with its labelFormat ("%.0f": a plain number).
Item {
    id: root

    // Set by the axis: the value in the labelFormat of the axis.
    property string text
    // The decimals of a value under 1000: 1 for an axis of a short range.
    property int decimals: 0

    // The short form of a number: "12 k", "1,2 M", "850".
    function compact(value) {
        const abs = Math.abs(value)
        if (abs >= 1e6)
            return Number(value / 1e6).toLocaleString(Qt.locale(), 'f', abs >= 1e7 ? 0 : 1) + " M"
        if (abs >= 1e4)
            return Number(value / 1e3).toLocaleString(Qt.locale(), 'f', abs < 1e5 && abs % 1000 !== 0 ? 1 : 0) + " k"
        if (abs >= 1e3)
            return Number(value / 1e3).toLocaleString(Qt.locale(), 'f', abs % 1000 === 0 ? 0 : 1) + " k"
        return Number(value).toLocaleString(Qt.locale(), 'f', root.decimals)
    }

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    Text {
        id: label
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        text: {
            // The axis keeps its spare labels, with no text: not a "0".
            const value = Number(root.text)
            return root.text.length === 0 || isNaN(value) ? root.text : root.compact(value)
        }
        font.pixelSize: 12
        color: Theme.overlay0
    }
}
