pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── DateField ────────────────────────────────────────────────────────────────
// A FormRow for a date: the label, a "yyyy-MM-dd" TextField and a calendar
// button. The button opens a month calendar (MonthGrid + DayOfWeekRow of
// QtQuick.Controls) under the field; a click on a day writes it in the field
// and closes the calendar. The field stays editable, so a date can still be
// typed. `text` is always "yyyy-MM-dd" (what the controllers parse with
// Qt::ISODate). The calendar opens on the month of the date in the field, or on
// the current month when the field is empty or not a date.
// The calendar keeps inside the window (`margins`), so it does not overflow at
// the bottom of a dialog or of a small window.
RowLayout {
    id: root
    spacing: 10

    property string label: ""
    property real labelWidth: 70
    property alias text: dateInput.text
    property alias placeholderText: dateInput.placeholderText
    property alias field: dateInput
    // The calendar popup, for the tests.
    readonly property alias picker: picker

    // "yyyy-MM-dd" of a year, a month (0-11) and a day.
    function isoOf(year, month, day) {
        return year + "-" + (month < 9 ? "0" : "") + (month + 1) + "-" + (day < 10 ? "0" : "") + day
    }

    // { year, month (0-11), day } of the field, or null when it is not a date.
    function parsed() {
        const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(dateInput.text.trim())
        if (!m)
            return null
        const y = Number(m[1]), mo = Number(m[2]) - 1, d = Number(m[3])
        const check = new Date(y, mo, d)
        if (check.getFullYear() !== y || check.getMonth() !== mo || check.getDate() !== d)
            return null
        return { year: y, month: mo, day: d }
    }

    Text {
        Layout.preferredWidth: root.labelWidth
        text: root.label
        font.pixelSize: 15
        color: Theme.overlay0
    }
    TextField {
        id: dateInput
        Layout.fillWidth: true
        placeholderText: "yyyy-MM-dd"
        placeholderTextColor: Theme.surface1
        color: Theme.text
        font.pixelSize: 15
        background: Rectangle {
            color: Theme.inputBg
            radius: Theme.radiusControl
            border.color: dateInput.activeFocus ? Theme.blue : Theme.surface1
        }
    }

    // The calendar button: a small drawn calendar (no icon font or emoji, which
    // do not show on every system).
    Rectangle {
        id: pickerButton
        Layout.preferredWidth: dateInput.implicitHeight
        Layout.preferredHeight: dateInput.implicitHeight
        radius: 4
        color: buttonHover.hovered || picker.visible ? Theme.surfaceHover : Theme.inputBg
        border.color: picker.visible ? Theme.blue : Theme.surface0

        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Choose a date")
        ToolTip.visible: buttonHover.hovered
        ToolTip.text: qsTr("Choose a date")
        ToolTip.delay: 600

        Rectangle {
            anchors.centerIn: parent
            width: 16
            height: 15
            radius: 2
            color: "transparent"
            border.color: buttonHover.hovered || picker.visible ? Theme.blue : Theme.subtext0
            border.width: 1.5
            Rectangle {
                anchors { left: parent.left; right: parent.right; top: parent.top }
                height: 5
                radius: 2
                color: parent.border.color
            }
        }

        HoverHandler { id: buttonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: picker.visible ? picker.close() : picker.open()
        }
    }

    Popup {
        id: picker
        // Under the field, its right side on the right side of the button.
        parent: dateInput
        x: dateInput.width + root.spacing + pickerButton.width - width
        y: dateInput.height + 4
        width: 280
        padding: 12
        // Keep the calendar inside the window: Qt moves it up or left when it
        // would go out (Popup.margins, -1 by default = no limit).
        margins: 8
        focus: true

        // The month (0-11) and the year that the calendar shows.
        property int shownMonth: 0
        property int shownYear: 2000
        readonly property var selected: picker.visible ? root.parsed() : null

        function showMonth(year, month) {
            const d = new Date(year, month, 1)
            shownYear = d.getFullYear()
            shownMonth = d.getMonth()
        }

        onAboutToShow: {
            const p = root.parsed()
            const today = new Date()
            showMonth(p ? p.year : today.getFullYear(), p ? p.month : today.getMonth())
        }

        background: Rectangle { color: Theme.elevatedBg; border.color: Theme.surface0; radius: Theme.radiusDialog }

        contentItem: ColumnLayout {
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                GhostButton {
                    text: "‹"
                    fontSize: 16
                    implicitWidth: 28
                    implicitHeight: 26
                    Accessible.name: qsTr("Previous month")
                    onClicked: picker.showMonth(picker.shownYear, picker.shownMonth - 1)
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: grid.title
                    font.pixelSize: 15
                    font.bold: true
                    font.capitalization: Font.Capitalize
                    color: Theme.text
                    elide: Text.ElideRight
                }
                GhostButton {
                    text: "›"
                    fontSize: 16
                    implicitWidth: 28
                    implicitHeight: 26
                    Accessible.name: qsTr("Next month")
                    onClicked: picker.showMonth(picker.shownYear, picker.shownMonth + 1)
                }
            }

            DayOfWeekRow {
                Layout.fillWidth: true
                locale: grid.locale
                spacing: grid.spacing
                padding: 0
                delegate: Text {
                    required property string shortName
                    text: shortName
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
            }

            MonthGrid {
                id: grid
                Layout.fillWidth: true
                // Six rows of 30 px: MonthGrid has no useful implicit height of its own
                // here (its cells take the height of the grid).
                Layout.preferredHeight: 6 * 30 + 5 * spacing
                spacing: 2
                padding: 0
                month: picker.shownMonth
                year: picker.shownYear
                // The language of the app (Language sets QLocale::setDefault()).
                locale: Qt.locale()

                delegate: Rectangle {
                    id: dayCell
                    required property int day
                    required property int month
                    required property int year
                    required property bool today

                    readonly property bool inMonth: dayCell.month === picker.shownMonth
                    readonly property bool isSelected: picker.selected !== null
                        && picker.selected.year === dayCell.year
                        && picker.selected.month === dayCell.month
                        && picker.selected.day === dayCell.day

                    implicitHeight: 30
                    radius: 4
                    color: dayCell.isSelected ? Theme.primaryBg
                         : dayHover.hovered ? Theme.surfaceHover : "transparent"
                    border.color: dayCell.today ? Theme.blue : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: dayCell.day
                        font.pixelSize: 13
                        font.bold: dayCell.isSelected || dayCell.today
                        color: dayCell.isSelected ? Theme.blue
                             : dayCell.inMonth ? Theme.text : Theme.surface1
                    }

                    HoverHandler { id: dayHover }
                }

                // MonthGrid gives the date of the cell at midnight. Read the day in
                // UTC when that midnight is UTC, else in local time, so the day
                // does not shift by one in a time zone far from UTC.
                onClicked: (date) => {
                    const utc = date.getUTCHours() === 0 && date.getUTCMinutes() === 0
                    dateInput.text = utc ? root.isoOf(date.getUTCFullYear(), date.getUTCMonth(), date.getUTCDate())
                                     : root.isoOf(date.getFullYear(), date.getMonth(), date.getDate())
                    picker.close()
                }
            }

            GhostButton {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Today")
                textColor: Theme.blue
                onClicked: {
                    const t = new Date()
                    dateInput.text = root.isoOf(t.getFullYear(), t.getMonth(), t.getDate())
                    picker.close()
                }
            }
        }
    }
}
