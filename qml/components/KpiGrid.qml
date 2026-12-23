pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── KpiGrid ──────────────────────────────────────────────────────────────────
// A grid of KpiCard: as many cards on a line as have
// `minimumCardWidth` px or more, so a
// narrow window puts them on two lines instead of cutting their values (as on
// the Investments page).
//   kpis: [{ label, value, sub, tone, info, method }] — tone: 1 gain (green),
//   -1 loss (red); info, method: the texts of the "i" (InfoTip), or left out
GridLayout {
    id: root

    property var kpis: []
    // The most cards on a line (3 for 6 cards: two even lines).
    property int maxColumns: 4
    property real minimumCardWidth: 200

    columns: Math.max(1, Math.min(root.kpis.length, root.maxColumns,
                                  Math.floor((width + columnSpacing) / (root.minimumCardWidth + columnSpacing))))
    columnSpacing: 12
    rowSpacing: 12

    Repeater {
        model: root.kpis
        delegate: KpiCard {
            required property var modelData
            Layout.fillWidth: true
            // The cards of a line have the same height.
            Layout.fillHeight: true
            label: modelData.label
            value: modelData.value
            sub: modelData.sub
            info: modelData.info || ""
            method: modelData.method || ""
            valueColor: modelData.tone > 0 ? Theme.green : (modelData.tone < 0 ? Theme.red : Theme.text)
        }
    }
}
