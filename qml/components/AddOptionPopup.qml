pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

// ── AddOptionPopup ───────────────────────────────────────────────────────────
// The popup of a ComboBox, with a last row "＋ New…" that adds an option to the
// list (#237). AddOptionComboBox and ColorComboBox use it. With an empty
// `addText`, there is no last row: the popup is the same as the Basic one.
//
// It is also the popup of every SelectBox (v0.3.3 redesign): a card of the
// theme (elevated background, border, radius) under the box, with a gap of
// 4 px. It started as a copy of the popup of the Basic style (qtdeclarative
// 6.10, src/quickcontrols/basic/ComboBox.qml); the ListView `footer` is the
// last row. The last row is a footer,
// not an item of the model, so the model, `count` and `currentIndex` of the
// ComboBox do not change, and a click on it does not emit `activated`.
// A click closes the popup, then emits `addClicked()`: the caller opens its
// dialog, adds the option and selects it.
Popup {
    id: root

    // The ComboBox of this popup.
    required property ComboBox comboBox
    // Text of the last row, for example qsTr("＋ New category…"). Empty: no
    // last row.
    property string addText: ""

    signal addClicked()

    y: root.comboBox.height + 4
    width: Math.max(root.comboBox.width, 180)
    height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding,
                     root.comboBox.Window.height - topMargin - bottomMargin)
    topMargin: 8
    bottomMargin: 8
    padding: 4
    palette: root.comboBox.palette

    contentItem: ListView {
        id: list
        clip: true
        implicitHeight: contentHeight
        model: root.comboBox.delegateModel
        currentIndex: root.comboBox.highlightedIndex
        highlightMoveDuration: 0
        footer: root.addText.length > 0 ? addRowComponent : null

        ScrollIndicator.vertical: ScrollIndicator { }
    }

    background: Rectangle {
        color: Theme.elevatedBg
        radius: Theme.radiusControl
        border.color: Theme.surface0
    }

    Component {
        id: addRowComponent

        ItemDelegate {
            id: addRow
            width: list.width
            text: root.addText
            // The font of the ComboBox, as the rows of the Basic style.
            font: root.comboBox.font

            height: 36
            contentItem: Text {
                text: addRow.text
                color: Theme.blue
                font: addRow.font
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: Theme.radiusControl - 2
                color: addRow.hovered ? Theme.surfaceHover : "transparent"
                Rectangle {
                    width: parent.width
                    height: 1
                    color: Theme.surface0
                }
            }

            onClicked: {
                root.close()
                root.addClicked()
            }
        }
    }
}
