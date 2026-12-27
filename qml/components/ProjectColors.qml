pragma Singleton

import QtQuick

// ── ProjectColors ────────────────────────────────────────────────────────────
// The colours of the accounts, the loans and the parts of a project. The last
// one is for the rest (ProjectController::kColors).
QtObject {
    readonly property var all: [Theme.groupDayToDay, Theme.groupSavings, Theme.groupInvestments, Theme.categoryFour, Theme.overlay0]

    function of(index) {
        return all[Math.max(0, Math.min(all.length - 1, index))]
    }
}
