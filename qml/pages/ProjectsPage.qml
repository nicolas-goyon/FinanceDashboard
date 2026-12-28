pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Projects — PROJECT.md page 5 ─────────────────────────────────────────────
// The list of the projects, the choice of a style for a new one, and one project:
// its header, its tabs (Home, Calculations, Presentation, Resources) and the current tab.
Item {
    id: page

    // "list", "styles" or "project".
    property string view: "list"
    property string tab: "home"
    // The income, the figures and Undo are at the top of the tabs that change them.
    readonly property bool editing: page.tab === "home" || page.tab === "calculations"

    // The field of a formula that has the focus, or null.
    readonly property ProjectField focusedField: page.Window.activeFocusItem as ProjectField

    ProjectsController { id: list }
    ProjectController { id: current }

    // A field gives its text when it loses the focus.
    function commit() {
        page.forceActiveFocus()
    }
    function openProject(id) {
        current.projectId = id
        page.tab = "home"
        page.view = "project"
    }
    function openList() {
        page.commit()
        list.reload()
        page.view = "list"
    }
    // The name and the removal of a project: the open one, or a card of the list.
    function askName(id, name) {
        renameDialog.projectId = id
        renameDialog.name = name
        renameDialog.open()
    }
    function askRemoval(id, name) {
        removeDialog.projectId = id
        removeDialog.name = name
        removeDialog.open()
    }
    function openTab(tab) {
        page.commit()
        page.tab = tab
    }

    // The page stays loaded: the accounts can change on another one.
    onVisibleChanged: {
        if (!visible)
            return
        list.reload()
        current.reload()
        if (page.view === "project" && current.projectId < 0)
            page.view = "list"
    }

    // ══════════════════════════ The list, and the styles ═════════════════════
    ScrollView {
        id: listScroll
        visible: page.view !== "project"
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: listScroll.availableWidth - 40
            spacing: 16

            PageHeader {
                title: page.view === "styles" ? qsTr("New project") : qsTr("Projects")
                showBack: page.view === "styles"
                onBackClicked: page.view = "list"

                PillButton {
                    objectName: "newProject"
                    visible: page.view === "list"
                    text: qsTr("＋  New project")
                    onClicked: page.view = "styles"
                }
            }
            Text {
                visible: page.view === "styles"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("A style gives the first lines. You can change, add and remove all of them after.")
                font.pixelSize: 14
                color: Theme.overlay0
            }
            NoteBox { visible: text.length > 0; tone: -1; text: list.error }
            EmptyState {
                visible: page.view === "list" && list.cards.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No project yet. A project is a small sheet: what it costs, what you will have saved, and what to borrow.")
            }

            GridLayout {
                id: cards
                Layout.fillWidth: true
                columns: Math.max(1, Math.floor((width + columnSpacing) / (300 + columnSpacing)))
                columnSpacing: 16
                rowSpacing: 16

                Repeater {
                    model: page.view === "list" ? list.cards : []
                    delegate: Card {
                        id: card
                        required property var modelData
                        objectName: "projectCard_" + modelData.id
                        onClicked: page.openProject(card.modelData.id)
                        onMenuRequested: {
                            cardMenu.projectId = card.modelData.id
                            cardMenu.name = card.modelData.name
                            cardMenu.popup()
                        }

                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: card.modelData.style; font.pixelSize: 13; color: Theme.overlay0 }
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: card.modelData.name
                            font.pixelSize: 18
                            font.bold: true
                            font.family: Theme.displayFamily
                            color: Theme.text
                        }
                        Text { text: card.modelData.total; font.pixelSize: 24; font.bold: true; font.family: Theme.displayFamily; color: Theme.text }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: card.modelData.loan; font.pixelSize: 14; color: Theme.subtext0 }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            implicitHeight: 6
                            radius: 3
                            color: Theme.surface0
                            Rectangle {
                                width: parent.width * card.modelData.progress
                                height: parent.height
                                radius: 3
                                color: Theme.groupSavings
                            }
                        }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: card.modelData.savings; font.pixelSize: 13; color: Theme.overlay0 }
                    }
                }
                Repeater {
                    model: page.view === "styles" ? list.styles : []
                    delegate: Card {
                        id: styleCard
                        required property var modelData
                        objectName: "projectStyle_" + modelData.style
                        onClicked: {
                            const id = list.create(styleCard.modelData.style)
                            if (id >= 0)
                                page.openProject(id)
                        }

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: styleCard.modelData.title
                            font.pixelSize: 18
                            font.bold: true
                            font.family: Theme.displayFamily
                            color: Theme.text
                        }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: styleCard.modelData.question; font.pixelSize: 14; color: Theme.text }
                        Repeater {
                            model: styleCard.modelData.contents
                            delegate: Text {
                                required property string modelData
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: "·  " + modelData
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                        }
                    }
                }
                // One card does not take the whole line.
                Repeater {
                    model: Math.max(0, cards.columns - (page.view === "list" ? list.cards.length : list.styles.length))
                    delegate: Item { Layout.fillWidth: true; Layout.preferredWidth: 1 }
                }
            }
            Item { Layout.preferredHeight: 8 }
        }
    }

    component Card: Rectangle {
        id: cardRoot
        default property alias content: cardColumn.data
        signal clicked()
        signal menuRequested() // a right click

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        implicitHeight: cardColumn.implicitHeight + 32
        radius: Theme.radiusDialog
        color: cardHover.hovered ? Theme.surfaceHover : Theme.base
        border.color: cardHover.hovered ? Theme.blue : Theme.surface0

        ColumnLayout {
            id: cardColumn
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            spacing: 5
        }
        HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: cardRoot.clicked() }
        TapHandler {
            acceptedButtons: Qt.RightButton
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: cardRoot.menuRequested()
        }
    }

    ActionMenu {
        id: cardMenu
        objectName: "projectCardMenu"
        // A click outside only closes the menu: it does not open a project.
        modal: true
        Overlay.modal: Item {}
        property int projectId: -1
        property string name
        MenuAction { text: qsTr("Duplicate"); onTriggered: list.duplicate(cardMenu.projectId) }
        MenuAction { text: qsTr("Rename"); onTriggered: page.askName(cardMenu.projectId, cardMenu.name) }
        MenuAction { text: qsTr("Remove"); danger: true; onTriggered: page.askRemoval(cardMenu.projectId, cardMenu.name) }
    }

    // ══════════════════════════ One project ══════════════════════════════════
    ScrollView {
        id: scroll
        visible: page.view === "project"
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: formulaBar.top }
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            id: column
            x: 20; y: 20
            width: scroll.availableWidth - 40
            spacing: 16

            Text { text: current.styleText; font.pixelSize: 13; color: Theme.overlay0; Layout.bottomMargin: -12 }
            PageHeader {
                title: current.name
                showBack: true
                onBackClicked: page.openList()

                PillButton {
                    objectName: "projectUndo"
                    visible: current.canUndo && page.editing
                    text: qsTr("Undo")
                    variant: "neutral"
                    onClicked: {
                        page.commit()
                        current.undo()
                    }
                }
                RowActionsMenu {
                    objectName: "projectMenu"
                    MenuAction {
                        text: qsTr("Duplicate")
                        onTriggered: {
                            page.commit()
                            current.reload() // saves the slider that still moves
                            const id = list.duplicate(current.projectId)
                            if (id >= 0)
                                page.openProject(id)
                        }
                    }
                    MenuAction { text: qsTr("Rename"); onTriggered: page.askName(current.projectId, current.name) }
                    MenuAction { text: qsTr("Remove"); danger: true; onTriggered: page.askRemoval(current.projectId, current.name) }
                }
            }
            NoteBox { visible: text.length > 0; tone: -1; text: current.error }
            SectionTabs {
                Layout.fillWidth: true
                views: [
                    { id: "home", label: qsTr("Home") },
                    { id: "calculations", label: qsTr("Calculations") },
                    { id: "presentation", label: qsTr("Presentation") },
                    { id: "resources", label: qsTr("Resources") }
                ]
                currentViewId: page.tab
                onViewSelected: (viewId) => page.openTab(viewId)
            }
            // ── The income of the project ─────────────────────────────────────
            ColumnLayout {
                visible: page.editing
                Layout.fillWidth: true
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { text: qsTr("Monthly income"); font.pixelSize: 14; font.bold: true; color: Theme.text }
                    ProjectField {
                        objectName: "projectIncome"
                        Layout.preferredWidth: 120
                        horizontalAlignment: Text.AlignRight
                        value: current.income.text
                        onCommitted: (text) => current.setIncome(text)
                    }
                    GhostButton {
                        objectName: "projectIncomeReset"
                        visible: current.income.custom
                        text: qsTr("Use my average")
                        textColor: Theme.blue
                        onClicked: {
                            page.commit()
                            current.setIncome("")
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
                Text {
                    objectName: "projectIncomeNote"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: current.income.note
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
            }
            KpiGrid {
                visible: page.editing
                Layout.fillWidth: true
                kpis: current.kpis
                maxColumns: 5
                minimumCardWidth: 150
            }
            Loader {
                id: tabLoader
                Layout.fillWidth: true
                active: page.view === "project"
                sourceComponent: page.tab === "calculations" ? calculations
                               : (page.tab === "presentation" ? presentation
                               : (page.tab === "resources" ? resources : home))
            }
            Item { Layout.preferredHeight: 12 }
        }
    }
    Component {
        id: home
        ProjectHomePage { project: current }
    }
    Component {
        id: calculations
        ProjectCalculationsPage {
            project: current
            onHomeRequested: page.openTab("home")
            onScrollRequested: (item) => {
                const flick = scroll.contentItem as Flickable
                const wanted = item.mapToItem(flick.contentItem, 0, 0).y - 12
                flick.contentY = Math.max(0, Math.min(wanted, flick.contentHeight - flick.height))
            }
        }
    }
    Component {
        id: presentation
        ProjectPresentationPage { project: current }
    }
    Component {
        id: resources
        ProjectResourcesPage { project: current }
    }

    ProjectFormulaBar {
        id: formulaBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 20; rightMargin: 20 }
        project: current
        field: page.focusedField !== null && page.focusedField.formula ? page.focusedField : null
    }

    FormDialog {
        id: renameDialog
        property int projectId: -1
        property string name
        dialogTitle: qsTr("Rename the project")
        saveEnabled: nameRow.text.trim().length > 0
        onAboutToShow: nameRow.text = renameDialog.name
        onOpened: nameRow.field.forceActiveFocus()
        onSaveClicked: {
            // The open project can undo its change.
            if (page.view === "project")
                current.setName(nameRow.text)
            else
                list.rename(renameDialog.projectId, nameRow.text)
            close()
        }
        Connections {
            target: nameRow.field
            function onAccepted() {
                if (renameDialog.saveEnabled)
                    renameDialog.saveClicked()
            }
        }
        FormRow { id: nameRow; Layout.fillWidth: true; label: qsTr("Name"); field.maximumLength: 80 }
    }
    ConfirmDialog {
        id: removeDialog
        property int projectId: -1
        property string name
        dialogTitle: qsTr("Remove the project?")
        message: qsTr("\"%1\", its lines and its loans are removed. Your accounts do not change.").arg(removeDialog.name)
        confirmText: qsTr("Remove")
        onConfirmed: {
            if (list.remove(removeDialog.projectId))
                page.view = "list"
        }
    }
}
