import QtQuick
import FinanceDashboard

// ── DateAxisLabel ────────────────────────────────────────────────────────────
// The label delegate of a DateTimeAxis, with the month names of the language
// of the app. Qt Graphs formats a DateTimeAxis label with labelFormat, in
// English whatever the language, and in UTC: midnight of 1 January in Paris is
// 31 December there. So the axis gives the date and the time as numbers
// (labelFormat: "yyyy-MM-dd HH:mm"), and this delegate shows the local day with
// `displayFormat` in the default locale (Language sets it). A text with no time
// ("yyyy-MM-dd", the category of a bar) is the day itself.
//
//   axisX: DateTimeAxis {
//       labelFormat: "yyyy-MM-dd HH:mm"
//       labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
//   }
//
// AbstractAxis.labelDelegate: "This component should either be a Text
// component or contain property string text so that this property will be
// assigned the value of the label" (Qt Graphs docs).
Item {
    id: root

    // Set by the axis: the date in the labelFormat of the axis.
    property string text
    // How to show it ("MMM yy", "dd MMM"…): a QLocale date format.
    property string displayFormat: "MMM yy"

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    Text {
        id: label
        anchors.centerIn: parent
        // Read again when the language changes (Language.effectiveLanguage).
        text: {
            const language = Language.effectiveLanguage // dependency of the binding
            const parts = root.text.split(/[- :]/).map(Number)
            if ((parts.length !== 3 && parts.length !== 5) || language.length === 0)
                return root.text
            const date = parts.length === 5
                ? new Date(Date.UTC(parts[0], parts[1] - 1, parts[2], parts[3], parts[4]))
                : new Date(parts[0], parts[1] - 1, parts[2])
            return Qt.locale().toString(date, root.displayFormat)
        }
        font.pixelSize: 12
        color: Theme.overlay0
    }
}
