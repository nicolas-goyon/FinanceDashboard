pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── App shell ─────────────────────────────────────────────────────────────────
// Replaces the Qt Widgets MainWindow. Colours: components/Theme.qml
// (Catppuccin Mocha, or Latte when the Settings page chose the light theme).
//
// Layout: left sidebar (collapsible category list) instead of a top TabBar.
// Each of the 9 categories mirrors a PROJECT.md page, a Transactions/
// Account/Database Management split page or the Updates page (#117) 1:1. Clicking a category label selects its page;
// clicking the small arrow expands/collapses its action list without changing
// the page.
//
// ── Navigation model — single source of truth ───────────────────────────────
// `root.currentViewId` is the ONLY piece of state that says "what's on
// screen". Every category and every wired action has a matching id in the
// `categories` array below; both the StackLayout's current page and every
// overlay's active flag are derived from this one property, and so is the
// sidebar highlight (SidebarCategory.current / currentActionId, computed by
// `Sidebar.categoryHolds()`). Earlier this app tracked navigation as
// `currentIndex` (StackLayout position) PLUS five independent
// `showXxxOverlay` booleans that every entry point had to clear by hand —
// clicking a sidebar *action* (e.g. "Manage Accounts") only ever flipped an
// overlay flag and never touched `currentIndex`, so the sidebar kept
// highlighting whatever category was selected *before*, not the one whose
// action you were actually looking at. Collapsing all of that into one
// `currentViewId` string removes the class of bug entirely: there is now
// exactly one thing to set from any navigation entry point, and the sidebar
// reads the same value used to pick the visible page.
ApplicationWindow {
    id: root
    visible: true
    width: 1280
    height: 780
    // "Finance Dashboard", or "Finance Dashboard (Test)" for the Test app (#130):
    // main.cpp sets it from the identity of the build (QtQuick Application
    // singleton: https://doc.qt.io/qt-6/qml-qtquick-application.html).
    title: Application.displayName
    color: Theme.crust

    // The colours of the Qt Quick Controls of the Basic style (text fields,
    // check boxes, scroll bars, menus, tooltips, and the lists that are not a
    // SelectBox yet) follow the theme: without it they kept the grey palette of
    // Qt, the same in the dark and in the light theme. Popups and dialogs get
    // the palette of the window. Roles: https://doc.qt.io/qt-6/qml-palette.html
    palette {
        window: Theme.elevatedBg
        windowText: Theme.text
        base: Theme.inputBg
        alternateBase: Theme.mantle
        text: Theme.text
        button: Theme.neutralBg
        buttonText: Theme.text
        brightText: Theme.textOnAccent
        highlight: Theme.accent
        highlightedText: Theme.textOnAccent
        accent: Theme.accent
        light: Theme.surfaceHover
        midlight: Theme.surface0
        mid: Theme.surface1
        dark: Theme.overlay0
        shadow: Theme.crust
        placeholderText: Theme.overlay0
        toolTipBase: Theme.elevatedBg
        toolTipText: Theme.text
        link: Theme.blue
        linkVisited: Theme.mauve
    }

    // Light or dark, as chosen on the Settings page: Theme.qml has the two
    // palettes, the Appearance singleton keeps the choice.
    Binding {
        target: Theme
        property: "dark"
        value: Appearance.dark
    }

    property string currentViewId: "overview"

    // Which account (index into AccountController.accounts) the
    // AccountTransactionsPage overlay should show — set right before
    // currentViewId becomes "accountTransactions" (see the accountsPage
    // Loader's onViewTransactionsRequested below, and the sidebar
    // onActionTriggered handler). -1 lets the page itself fall back to the
    // first account (see AccountTransactionsPage.qml's own default), which is
    // what happens when it's reached directly from the sidebar rather than
    // via a specific account's "Transactions" button.
    property int accountTransactionsIndex: -1

    // Where the back arrow on AccountTransactionsPage returns to — it has two
    // entry points since the 2026-07-18 restructure: the sidebar's own
    // "View & Edit Transactions" action (back → "transactionsManagement",
    // its category landing page) and Manage Accounts' per-row "Transactions"
    // button (back → "manageAccounts", unchanged from before the restructure).
    property string accountTransactionsReturnViewId: "transactionsManagement"

    // Set by main.cpp when this start upgraded the database
    // (Database::upgradeReport(): versions, backup copy, duplicates removed).
    // databaseNoticePopup below shows it once.
    property string databaseNotice: ""

    // Set by main.cpp in the Test app only (#130): the database of the prod
    // app, for "Copy my prod database" on the Database Management page. Empty
    // in the prod app, which then has no such action.
    property string prodDatabasePath: ""

    // Set by main.cpp: true in the Test app (#130). UpdateController follows
    // the Experimental or Preprod channel there, and Stable in the prod app
    // (#117, #129).
    property bool isTestApp: false

    // The update check at start (#117): UpdateController waits a few seconds,
    // and does nothing when the user turned the check off.
    Component.onCompleted: {
        UpdateController.testApp = root.isTestApp
        UpdateController.startupCheck()
    }

    // Overlay views: full-content pages reached from a sidebar action (or,
    // for "accountTransactions", from a button inside another overlay) that
    // replace the StackLayout rather than living in it — see the Loaders
    // below.
    readonly property var overlayViewIds: [
        "importTransactions", "manageCategories",
        "manageAccounts", "accountTypes", "accountTransactions", "accountDetails", "internalTransfers",
        // The pages of the Investments sub-menu, and the market explorer.
        "portfolioVsDeposits", "assetAllocation", "monthlyPerformance", "exploreMarkets"
    ]
    readonly property bool isOverlayView: root.overlayViewIds.indexOf(root.currentViewId) !== -1

    // One entry per StackLayout page, in the same order as its children
    // below — `stackIndex` looks a category up positionally, same
    // "array-order = child-order" contract the previous currentIndex model
    // used, just keyed by id instead of a bare int so callers never juggle
    // magic numbers.
    readonly property var categories: [
        {
            id: "overview", label: qsTr("Overview"),
            actions: [
                { id: "netWorthTrend", label: qsTr("Net Worth Trend") },
                { id: "allocationBreakdown", label: qsTr("Allocation Breakdown") },
                { id: "monthlyNetChange", label: qsTr("Monthly Net Change") },
                { id: "kpiSummary", label: qsTr("KPI Summary") },
                // Moved here from Account Management (2026-07-18) — this is a
                // day-to-day "look at my data" view (per-account balance
                // history/current balance), not an admin/CRUD operation like
                // its former siblings ("Manage Accounts", "Account types &
                // categories"), so it belongs with the other analysis pages
                // rather than the account-admin category.
                { id: "accountDetails", label: qsTr("Account Details") }
            ]
        },
        {
            id: "cashflow", label: qsTr("Cash Flow"),
            actions: [
                { id: "incomeVsExpenses", label: qsTr("Income vs Expenses") },
                { id: "spendingByCategory", label: qsTr("Spending by Category") },
                { id: "categoryTrends", label: qsTr("Category Trends") },
                { id: "biggestExpenses", label: qsTr("Biggest Expenses") }
            ]
        },
        {
            id: "savings", label: qsTr("Savings"),
            actions: [
                { id: "balanceHistory", label: qsTr("Balance History") },
                { id: "livretCeilingsGoals", label: qsTr("Livret Ceilings & Goals") },
                { id: "interestEarned", label: qsTr("Interest Earned") },
                { id: "blendedYield", label: qsTr("Blended Yield") }
            ]
        },
        {
            id: "investments", label: qsTr("Investments"),
            actions: [
                { id: "portfolioVsDeposits", label: qsTr("Portfolio vs Deposits (P&L)") },
                { id: "assetAllocation", label: qsTr("Asset Allocation") },
                { id: "monthlyPerformance", label: qsTr("Monthly Performance") },
                // The stocks, ETFs, funds, indices and crypto of Yahoo Finance
                // (MarketExplorerPage.qml).
                { id: "exploreMarkets", label: qsTr("Explore the markets") }
            ]
        },
        {
            id: "projects", label: qsTr("Projects"),
            actions: [
                { id: "projectOverview", label: qsTr("Project Overview") },
                { id: "loanSimulator", label: qsTr("Loan Simulator") },
                { id: "saveVsBorrowComparison", label: qsTr("Save vs Borrow Comparison") }
            ]
        },
        {
            // Renamed from "Transactions Management" (2026-07-18) — the old
            // name implied it manages saved transactions, but its actions are
            // actually import + categorization + (now) the transaction table
            // itself. Id kept as "transactionsManagement" — only the label
            // changed, same "label ≠ id/class name" precedent as
            // SnapshotImportController backing "Import Transactions".
            id: "transactionsManagement", label: qsTr("Transactions"),
            actions: [
                { id: "importTransactions", label: qsTr("Import Transactions") },
                { id: "manageCategories", label: qsTr("Categories & Subcategories") },
                // Moved here from Account Management (2026-07-18, product
                // feedback) — viewing/editing the saved transaction table is
                // a transaction-domain action, not account-admin, so it now
                // lives alongside Import Transactions / Categories &
                // Subcategories as a real sidebar action instead of being
                // reachable only via a button inside Manage Accounts. Still
                // also reachable that way (Manage Accounts → "Transactions"
                // button) — see the dual return-view handling in the
                // accountTransactions Loader/Component below.
                { id: "accountTransactions", label: qsTr("View & Edit Transactions") },
                // #207: the moves between two accounts of the net worth.
                { id: "internalTransfers", label: qsTr("Internal Transfers") }
            ]
        },
        {
            // "ADMIN" divider (rendered by the sidebar Repeater below) starts
            // here — Account Management and Database Management are
            // destructive/CRUD operations on the app's own data model, not
            // day-to-day analysis or data entry, per product feedback
            // (2026-07-18).
            id: "accountManagement", label: qsTr("Account Management"),
            sectionLabel: qsTr("ADMIN"),
            actions: [
                { id: "manageAccounts", label: qsTr("Manage Accounts") },
                { id: "accountTypes", label: qsTr("Account types & categories") }
            ]
        },
        {
            id: "databaseManagement", label: qsTr("Database Management"),
            actions: []
        },
        {
            // The update check and the versions of the channel (#117).
            id: "updates", label: qsTr("Updates"),
            actions: []
        },
        {
            // The language of the app, and the other preferences of this
            // computer.
            id: "settings", label: qsTr("Settings"),
            actions: []
        }
    ]

    // Position of the category whose id === currentViewId, for
    // StackLayout.currentIndex. Falls back to 0 (Overview) when currentViewId
    // is an overlay id — harmless since the StackLayout is hidden behind the
    // overlay in that case anyway (see `isOverlayView` above).
    readonly property int stackIndex: {
        for (var i = 0; i < root.categories.length; ++i)
            if (root.categories[i].id === root.currentViewId)
                return i
        return 0
    }

    // ── Sidebar ───────────────────────────────────────────────────────────────
    // One category open at a time, and a scroll bar in a small window: see
    // components/Sidebar.qml (#241).
    Sidebar {
        id: sidebar
        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
        // 264 px (240 before v0.3.3): with the labels on two lines at most,
        // no entry of the sidebar is cut.
        width: 264
        categories: root.categories
        currentViewId: root.currentViewId
        onCategorySelected: (categoryId) => root.currentViewId = categoryId
        onActionTriggered: (actionId) => {
            // Only the actions with a page change the view. The other
            // actions of the first 5 categories do nothing yet. To add
            // one: add its page and its id here and in `categories`.
            if (root.overlayViewIds.indexOf(actionId) !== -1) {
                if (actionId === "accountTransactions") {
                    // Opened from the sidebar, not from the "Transactions"
                    // button of an account: the page takes its default
                    // account, and "back" returns to Transactions.
                    root.accountTransactionsIndex = -1
                    root.accountTransactionsReturnViewId = "transactionsManagement"
                }
                root.currentViewId = actionId
            }
        }
    }

    Rectangle {
        id: sidebarDivider
        anchors { top: parent.top; bottom: parent.bottom; left: sidebar.right }
        width: 1; color: Theme.surface0
    }

    // ── Update banner (#117) ─────────────────────────────────────────────────
    // Above the page content, when a newer version of the channel exists, and
    // during its installation (UpdateController.installState), but not on the
    // Updates page itself. The pages and the overlays start below it; with no
    // banner, its height is 0. The setup and the AppImage show "Install"; then
    // the download, "Install and restart" (setup) or "Restart now" (AppImage).
    // Nothing is downloaded or restarted without a click (decisions of
    // 2026-10-20).
    Rectangle {
        id: updateBanner
        anchors { top: parent.top; left: sidebarDivider.right; right: parent.right }
        height: UpdateController.bannerVisible && root.currentViewId !== "updates" ? 40 : 0
        visible: height > 0
        color: UpdateController.installState === "failed" ? Theme.dangerBannerBg : Theme.selectedBg

        RowLayout {
            anchors { fill: parent; leftMargin: 20; rightMargin: 12 }
            spacing: 12

            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: UpdateController.installState === "idle"
                    ? qsTr("%1 %2 is available.").arg(Application.displayName).arg(UpdateController.latestVersion)
                    : UpdateController.installState === "downloading"
                        ? UpdateController.installText + " " + Math.round(UpdateController.installProgress * 100) + " %"
                        : UpdateController.installText
                font.pixelSize: 14
                color: Theme.text
            }
            PillButton {
                visible: UpdateController.installState === "idle" && UpdateController.installsItself
                text: qsTr("Install")
                variant: "primary"
                fontSize: 13
                Layout.preferredHeight: 28
                onClicked: UpdateController.install()
            }
            PillButton {
                visible: UpdateController.installState === "ready"
                text: qsTr("Install and restart")
                variant: "primary"
                fontSize: 13
                Layout.preferredHeight: 28
                onClicked: UpdateController.restartNow()
            }
            PillButton {
                visible: UpdateController.installState === "installed"
                text: qsTr("Restart now")
                variant: "primary"
                fontSize: 13
                Layout.preferredHeight: 28
                onClicked: UpdateController.restartNow()
            }
            GhostButton {
                visible: UpdateController.installState === "downloading"
                text: qsTr("Cancel")
                onClicked: UpdateController.cancelInstall()
            }
            PillButton {
                visible: UpdateController.installState === "idle" || UpdateController.installState === "failed"
                text: qsTr("See the versions")
                variant: UpdateController.installsItself ? "neutral" : "primary"
                fontSize: 13
                Layout.preferredHeight: 28
                onClicked: root.currentViewId = "updates"
            }
            GhostButton {
                visible: UpdateController.installState === "idle" || UpdateController.installState === "failed"
                text: "×"
                fontSize: 15
                onClicked: UpdateController.dismissBanner()
            }
        }
    }

    // ── Page content ─────────────────────────────────────────────────────────
    StackLayout {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        visible: !root.isOverlayView
        currentIndex: root.stackIndex

        OverviewPage                  {}
        CashFlowPage                  {}
        SavingsPage                   {}
        InvestmentsPage               {}
        ProjectsPage                  {}
        TransactionsManagementPage    {}
        AccountManagementLandingPage  {}
        DatabaseManagementPage        { prodDatabasePath: root.prodDatabasePath }
        UpdatesPage                   {}
        SettingsPage                  {}
    }

    // ── Overlay — Import Transactions (see SidebarCategory.actionTriggered
    //    handling above). Loaded the first time it is shown, then kept: the
    //    review of a statement survives a visit to another page, for example
    //    to add a missing category (#64). "Done" on the report resets it. ────
    Loader {
        id: importPageLoader
        property bool kept: false
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: kept || root.currentViewId === "importTransactions"
        visible: root.currentViewId === "importTransactions"
        sourceComponent: importPageComponent
    }
    // Sets `kept` after the view change, not in onLoaded: onLoaded runs while
    // `active` is evaluated, and changing `kept` there is a binding loop.
    Connections {
        target: root
        function onCurrentViewIdChanged() {
            if (root.currentViewId === "importTransactions")
                importPageLoader.kept = true
        }
    }

    Component {
        id: importPageComponent
        ImportSnapshotPage {
            onCloseRequested: root.currentViewId = "transactionsManagement"
        }
    }

    // ── Overlay — Manage Categories (see SidebarCategory.actionTriggered
    //    handling above). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "manageCategories"
        visible: active
        sourceComponent: categoriesPageComponent
    }

    Component {
        id: categoriesPageComponent
        CategoriesManagePage {
            onCloseRequested: root.currentViewId = "transactionsManagement"
        }
    }

    // ── Overlay — Manage Accounts (see SidebarCategory.actionTriggered
    //    handling above). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "manageAccounts"
        visible: active
        sourceComponent: accountsPageComponent
    }

    Component {
        id: accountsPageComponent
        AccountsManagePage {
            onCloseRequested: root.currentViewId = "accountManagement"
            // "Transactions" on an account row routes to a full page, not a
            // modal (product decision) — remember which account and that back should
            // return here, then switch views.
            onViewTransactionsRequested: (accountIndex) => {
                root.accountTransactionsIndex = accountIndex
                root.accountTransactionsReturnViewId = "manageAccounts"
                root.currentViewId = "accountTransactions"
            }
        }
    }

    // ── Overlay — View & Edit Transactions (Transactions category's own
    //    sidebar action *and* reachable from Manage Accounts' per-row
    //    "Transactions" button — see the sidebar's onActionTriggered handler
    //    and accountsPageComponent's onViewTransactionsRequested above).
    //    Lazily loaded/unloaded via Loader.active. ───────────────────────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "accountTransactions"
        visible: active
        sourceComponent: accountTransactionsPageComponent
    }

    Component {
        id: accountTransactionsPageComponent
        AccountTransactionsPage {
            accountIndex: root.accountTransactionsIndex
            // Back arrow's target depends on how this page was reached — see
            // accountTransactionsReturnViewId's own doc comment above.
            onCloseRequested: root.currentViewId = root.accountTransactionsReturnViewId
        }
    }

    // ── Overlay — Internal Transfers (#207). Lazily loaded/unloaded via
    //    Loader.active. ──────────────────────────────────────────────────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "internalTransfers"
        visible: active
        sourceComponent: internalTransfersPageComponent
    }

    Component {
        id: internalTransfersPageComponent
        InternalTransfersPage {
            onCloseRequested: root.currentViewId = "transactionsManagement"
        }
    }

    // ── Overlay — Account Types & Categories (see SidebarCategory.actionTriggered
    //    handling above). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "accountTypes"
        visible: active
        sourceComponent: accountTypesPageComponent
    }

    Component {
        id: accountTypesPageComponent
        AccountTypesCategoriesPage {
            onCloseRequested: root.currentViewId = "accountManagement"
        }
    }

    // ── Overlays — the pages of the Investments sub-menu: Portfolio vs
    //    Deposits, Asset Allocation, Monthly Performance (read only,
    //    InvestmentAnalysisController). Lazily loaded/unloaded via
    //    Loader.active. ──────────────────────────────────────────────────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "portfolioVsDeposits"
        visible: active
        sourceComponent: InvestmentPerformancePage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "assetAllocation"
        visible: active
        sourceComponent: InvestmentAllocationPage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "monthlyPerformance"
        visible: active
        sourceComponent: InvestmentMonthlyPage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }

    // ── Overlay — Explore the markets. Loaded the first time it is shown,
    //    then kept, as Import Transactions: the list, the filters and the
    //    asset that is open survive a visit to another page, and the market
    //    data is not read again. ──────────────────────────────────────────
    Loader {
        id: marketsLoader
        property bool kept: false
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: kept || root.currentViewId === "exploreMarkets"
        visible: root.currentViewId === "exploreMarkets"
        sourceComponent: MarketExplorerPage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    // Sets `kept` after the view change (see importPageLoader above).
    Connections {
        target: root
        function onCurrentViewIdChanged() {
            if (root.currentViewId === "exploreMarkets")
                marketsLoader.kept = true
        }
    }

    // ── Overlay — Account Details (see SidebarCategory.actionTriggered
    //    handling above). Lazily loaded/unloaded via Loader.active. Own
    //    sidebar action under Overview (not Account Management — this is a
    //    read-only analysis view, not an admin/CRUD page).
    //    Backing QML type/file is still AccountHistoryPage.qml — same
    //    "sidebar label renamed, class name unchanged" precedent as
    //    SnapshotImportController backing "Import Transactions". ──────────
    Loader {
        anchors {
            top: updateBanner.bottom; bottom: parent.bottom
            left: sidebarDivider.right; right: parent.right
        }
        active: root.currentViewId === "accountDetails"
        visible: active
        sourceComponent: accountHistoryPageComponent
    }

    Component {
        id: accountHistoryPageComponent
        AccountHistoryPage {
            onCloseRequested: root.currentViewId = "overview"
        }
    }

    // ── Database upgrade notice ──────────────────────────────────────────────
    // Opens at start-up when databaseNotice is set (see above): the user sees
    // once that the database changed, where the copy from before is, and how
    // many duplicate transactions were removed. Same look as ConfirmDialog.
    Popup {
        id: databaseNoticePopup
        anchors.centerIn: Overlay.overlay
        width: Math.min(460, parent.width - 48)
        padding: 20
        modal: true

        background: Rectangle { color: Theme.elevatedBg; border.color: Theme.surface0; radius: Theme.radiusDialog }
        Overlay.modal: Rectangle { color: Theme.scrim }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Database upgraded")
                font.pixelSize: 19
                font.bold: true
                color: Theme.text
            }
            Text {
                Layout.fillWidth: true
                // Text.Wrap, not WordWrap: the notice has a long path with no
                // space, which WordWrap cannot break (it went past the dialog).
                wrapMode: Text.Wrap
                text: root.databaseNotice
                font.pixelSize: 14
                color: Theme.subtext0
            }
            RowLayout {
                Layout.topMargin: 6
                Item { Layout.fillWidth: true }
                PillButton { text: qsTr("OK"); variant: "primary"; onClicked: databaseNoticePopup.close() }
            }
        }

        Component.onCompleted: {
            if (root.databaseNotice.length > 0) {
                open()
            }
        }
    }
}
