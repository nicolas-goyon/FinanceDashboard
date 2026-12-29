pragma Singleton

import QtQuick

// ── ProjectColors ────────────────────────────────────────────────────────────
// The colours of the accounts, the loans and the parts of a project. The last
// one is for the rest (ProjectController::kColors). A chart of the outlook has one
// more curve (ProjectController::kCurves).
QtObject {
    readonly property var all: [Theme.groupDayToDay, Theme.groupSavings, Theme.groupInvestments, Theme.categoryFour, Theme.overlay0]

    readonly property var curves: [...all, Theme.text]

    function curve(index) {
        return curves[Math.max(0, Math.min(curves.length - 1, index))]
    }
    function of(index) {
        return all[Math.max(0, Math.min(all.length - 1, index))]
    }
}
