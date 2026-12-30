import QtQuick
import QtQuick.Layouts

// ── SavingsAccountTile ───────────────────────────────────────────────────────
// A tile of an account on the Savings overview: its name and rate, its balance,
// a small line of its last 12 months, its gains this year, and how full it is
// when it has a ceiling. Its border has the colour of the account (`accent`),
// in the two themes. A click emits clicked().
//   account: an entry of SavingsController.accountRows
Rectangle {
    id: tile

    property var account: ({})
    property color accent: Theme.groupSavings
    // Its texts can be selected, also when a click opens a page
    // (TextSelectionLayer).
    property bool selectableText: true
    signal clicked()

    readonly property bool hasCeiling: (tile.account.ceilingText || "").length > 0

    implicitHeight: column.implicitHeight + 26
    radius: 14
    color: tileHover.hovered ? Theme.surfaceHover : (Theme.flatCards ? "transparent" : Theme.base)
    border.width: tileHover.hovered ? 2 : 1.5
    border.color: tile.accent

    Accessible.role: Accessible.Button
    Accessible.name: tile.account.name || ""
    Accessible.onPressAction: tile.clicked()

    HoverHandler { id: tileHover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: tile.clicked()
    }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 13; leftMargin: 15; rightMargin: 15 }
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: tile.account.name || ""
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
            Text { text: tile.account.rateText || ""; font.pixelSize: 13; color: Theme.overlay0 }
        }
        Text {
            Layout.fillWidth: true
            text: tile.account.balanceText || ""
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
            font.pixelSize: 20
            font.bold: true
            font.family: Theme.displayFamily
            color: Theme.text
        }
        Sparkline {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            values: tile.account.points || []
            color: tile.accent
            lineWidth: 2
        }
        Text {
            Layout.fillWidth: true
            text: qsTr("%1 of gains this year").arg(tile.account.yearGainText || "")
            elide: Text.ElideRight
            font.pixelSize: 13
            color: tile.account.yearGainTone > 0 ? Theme.green
                 : tile.account.yearGainTone < 0 ? Theme.red : Theme.overlay0
        }
        // With no ceiling the bar keeps its place: the last lines of the tiles
        // of a row are at the same height.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: 3
            color: tile.hasCeiling ? Theme.surface0 : "transparent"
            Rectangle {
                visible: tile.hasCeiling
                width: parent.width * (tile.account.ceilingShare || 0)
                height: parent.height
                radius: 3
                color: tile.accent
            }
        }
        Text {
            objectName: "tileCeiling"
            Layout.fillWidth: true
            text: !tile.hasCeiling ? qsTr("No ceiling")
                : (tile.account.ceilingLeftText || "").length > 0
                    ? qsTr("%1 of the ceiling, %2 left").arg(tile.account.ceilingText).arg(tile.account.ceilingLeftText)
                    : qsTr("Ceiling reached")
            wrapMode: Text.WordWrap
            font.pixelSize: 13
            color: Theme.overlay0
        }
        Text {
            visible: tile.account.inNetWorth === false
            Layout.fillWidth: true
            text: qsTr("not in your net worth")
            elide: Text.ElideRight
            font.pixelSize: 12
            color: Theme.overlay0
        }
    }
}
