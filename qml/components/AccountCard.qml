import QtQuick
import QtQuick.Layouts

// ── AccountCard ──────────────────────────────────────────────────────────────
// A card of an account on the Overview: its name and type, its balance, its
// change this month, and a small line of its last 12 months in the colour of
// its group. Under the cursor, its border (dark) or its rule (light) takes the
// accent colour. A click emits clicked().
//   account: { name, type, group, balanceText, changeText, changeColor, points }
//   (NetWorthController.accountCards)
Rectangle {
    id: card

    property var account: ({})
    // Its texts can be selected, also when a click opens a page
    // (TextSelectionLayer).
    property bool selectableText: true
    signal clicked()
    readonly property color groupColor: [Theme.groupDayToDay, Theme.groupSavings,
                                         Theme.groupInvestments][account.group || 0]

    implicitHeight: 118
    color: Theme.flatCards ? "transparent" : (cardHover.hovered ? Theme.surfaceHover : Theme.base)
    radius: Theme.cardRadius
    border.width: Theme.flatCards ? 0 : 1
    border.color: cardHover.hovered ? Theme.accent : Theme.surface0

    Accessible.role: Accessible.Button
    Accessible.name: card.account.name || ""
    Accessible.onPressAction: card.clicked()

    HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: card.clicked()
    }

    Rectangle {
        visible: Theme.flatCards
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: cardHover.hovered ? Theme.accent : Theme.surface0
    }

    ColumnLayout {
        anchors { fill: parent; margins: 14; leftMargin: Theme.flatCards ? 0 : 16; rightMargin: Theme.flatCards ? 0 : 16 }
        spacing: 2

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Rectangle { width: 9; height: 9; radius: 3; color: card.groupColor }
            Text {
                Layout.fillWidth: true
                text: card.account.name || ""
                elide: Text.ElideRight
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
        }
        Text {
            Layout.fillWidth: true
            text: card.account.type || ""
            elide: Text.ElideRight
            font.pixelSize: 12
            color: Theme.overlay0
        }
        Item { Layout.fillHeight: true }
        // The small line is right after the balance, not at the right edge
        // of the card: with no panel (Theme.flatCards), it was next to the
        // name of the next account and looked like a part of it.
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                id: balance
                Layout.fillWidth: true
                // Its width at the full size: it gets smaller only when
                // the card is too narrow.
                Layout.maximumWidth: Math.ceil(balanceMetrics.advanceWidth) + 2
                text: card.account.balanceText || ""
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 14
                font.pixelSize: 22
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
                TextMetrics {
                    id: balanceMetrics
                    font: balance.font
                    text: balance.text
                }
            }
            Sparkline {
                Layout.preferredWidth: 64
                Layout.preferredHeight: 26
                Layout.alignment: Qt.AlignVCenter
                values: card.account.points || []
                color: card.groupColor
                lineWidth: 1.6
            }
            Item { Layout.fillWidth: true }
        }
        Text {
            Layout.fillWidth: true
            text: card.account.changeText || ""
            elide: Text.ElideRight
            font.pixelSize: 12
            color: Theme.adapt(card.account.changeColor || "")
        }
    }
}
