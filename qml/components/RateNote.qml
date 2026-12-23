import QtQuick
import FinanceDashboard

// What a page of totals says about the accounts in another currency
// (NetWorthScope::note()): the rate of the conversion, or, as a warning, the
// accounts that the totals leave out because no rate is known. Hidden when
// every account has the main currency.
Rectangle {
    id: root

    property var note: ({ text: "", warning: false })

    readonly property bool warning: root.note.warning === true

    visible: (root.note.text || "").length > 0
    implicitHeight: noteText.implicitHeight + (root.warning ? 20 : 0)
    radius: 10
    color: root.warning ? Theme.dangerBg : "transparent"

    Text {
        id: noteText
        objectName: "rateNoteText"
        anchors {
            left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
            leftMargin: root.warning ? 14 : 0; rightMargin: root.warning ? 14 : 0
        }
        text: root.note.text || ""
        wrapMode: Text.WordWrap
        font.pixelSize: 13
        color: root.warning ? Theme.red : Theme.overlay0
    }
}
