import QtQuick

// ── PeriodStepper ────────────────────────────────────────────────────────────
// "‹ Dec. 26 ›": a period (a month on Cash Flow) between two round arrow
// buttons, in one pill. The arrows have no box: a round fill shows under the
// pointer, and an arrow that cannot move is faint. previousClicked() and
// nextClicked() say which arrow the user clicked.
Rectangle {
    id: root

    property string text: ""
    property bool canGoBack: true
    property bool canGoForward: true
    // The width of the label, so that the arrows do not move between periods.
    property real labelWidth: 90

    signal previousClicked()
    signal nextClicked()

    implicitWidth: stepRow.implicitWidth + 8
    implicitHeight: 36
    radius: height / 2
    color: Theme.mantle
    border.color: Theme.surface0

    component Arrow: Rectangle {
        id: arrow
        property bool forward: false
        property bool active: true
        signal clicked()

        width: 28
        height: 28
        radius: 14
        color: arrowHover.hovered && arrow.active ? Theme.surfaceHover : "transparent"
        Accessible.role: Accessible.Button
        Accessible.name: arrow.forward ? qsTr("Next") : qsTr("Previous")

        Chevron {
            anchors.centerIn: parent
            // A small offset: the point of the arrow is in the middle.
            anchors.horizontalCenterOffset: arrow.forward ? 1 : -1
            width: 10
            height: 6
            rotation: arrow.forward ? -90 : 90
            color: arrow.active ? Theme.text : Theme.surface1
        }
        HoverHandler {
            id: arrowHover
            cursorShape: arrow.active ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            enabled: arrow.active
            onTapped: arrow.clicked()
        }
    }

    Row {
        id: stepRow
        anchors.centerIn: parent
        spacing: 2
        Arrow {
            objectName: "previousPeriod"
            anchors.verticalCenter: parent.verticalCenter
            active: root.canGoBack
            onClicked: root.previousClicked()
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(implicitWidth + 8, root.labelWidth)
            horizontalAlignment: Text.AlignHCenter
            text: root.text
            font.pixelSize: 15
            font.bold: true
            color: Theme.text
        }
        Arrow {
            objectName: "nextPeriod"
            forward: true
            anchors.verticalCenter: parent.verticalCenter
            active: root.canGoForward
            onClicked: root.nextClicked()
        }
    }
}
