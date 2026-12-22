pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

// ── SelectBox ────────────────────────────────────────────────────────────────
// The drop-down list of the app (v0.3.3 redesign): a ComboBox drawn with the
// colours of Theme, in the dark and in the light theme. Before it, the lists
// kept the grey look of the Basic style in both themes.
//
// Use it as a ComboBox (same properties, signals and models: a list of
// strings, or a list of objects with `textRole`). AddOptionComboBox and
// ColorComboBox are SelectBoxes too.
//
// Follows "Customizing ComboBox" of the Qt Quick Controls docs
// (https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-combobox):
// delegate, indicator, contentItem, background and popup. The text of a row
// is `textAt(index)`, so the delegate works with every kind of model.
ComboBox {
    id: control

    implicitHeight: Theme.controlHeight
    font.pixelSize: 14
    leftPadding: 12
    rightPadding: 12 + indicatorItem.width + spacing
    spacing: 8

    delegate: ItemDelegate {
        id: row
        required property int index
        width: ListView.view ? ListView.view.width : control.width
        height: 34
        highlighted: control.highlightedIndex === row.index
        contentItem: Text {
            text: control.textAt(row.index)
            color: control.currentIndex === row.index ? Theme.blue : Theme.text
            font.pixelSize: control.font.pixelSize
            font.bold: control.currentIndex === row.index
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: Theme.radiusControl - 2
            color: row.highlighted || row.hovered ? Theme.surfaceHover : "transparent"
        }
    }

    indicator: Chevron {
        id: indicatorItem
        x: control.width - width - 12
        y: control.topPadding + (control.availableHeight - height) / 2
        color: control.enabled ? Theme.overlay0 : Theme.surface1
        rotation: control.popup.visible ? 180 : 0
    }

    contentItem: Text {
        text: control.displayText
        font: control.font
        color: control.enabled ? Theme.text : Theme.overlay0
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        implicitWidth: 140
        implicitHeight: Theme.controlHeight
        radius: Theme.radiusControl
        color: control.hovered || control.pressed ? Theme.surfaceHover : Theme.inputBg
        border.width: control.visualFocus || control.popup.visible ? 2 : 1
        border.color: control.visualFocus || control.popup.visible ? Theme.blue : Theme.surface1
    }

    // The themed popup, with no last row "＋ New…". AddOptionComboBox and
    // ColorComboBox give it an `addText`.
    popup: AddOptionPopup {
        comboBox: control
    }
}
