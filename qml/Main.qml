pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── App shell (Orbite, v0.3.3) ──────────────────────────────────────────────
// Colours and shapes: components/Theme.qml (dark Orbite, or light Carnet when
// the Settings page or the top bar chose the light theme).
//
// Layout, from top to bottom:
//   TopBar        the name of the app, the search (Ctrl+K), dark ↔ light
//   update banner when a newer version exists (#117)
//   SectionTabs   the pages of the current section, as pills (hidden when the
//                 section has one page, or a menu)
//   the page
//   Dock          one entry for each section, and "+" (import a statement). The
//                 entry of a section with `groups` opens a menu of its
//                 pages (DockMenu)
//
// ── Navigation model — single source of truth ───────────────────────────────
// `root.currentViewId` is the ONLY piece of state that says "what's on
// screen". Every page has an id in `sections` below. The StackLayout page,
// the active overlay, the current dock entry and the current tab are all
// derived from this one property: set it from any entry point (dock, menu, tab,
// Ctrl+K, a button inside a page) and everything else follows.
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
    // The serif family of the system, for the numbers and titles of the
    // light theme (Theme.displayFamily).
    Binding {
        target: Theme
        property: "serifFamily"
        value: Fonts.serif
    }

    property string currentViewId: "overview"

    // Which account (index into AccountController.accounts) the
    // AccountTransactionsPage overlay should show — set right before
    // currentViewId becomes "accountTransactions" (see the accountsPage
    // Loader's onViewTransactionsRequested below, and openView()
    // onActionTriggered handler). -1: every account, when the page is opened
    // from its tab or Ctrl+K.
    property int accountTransactionsIndex: -1

    // Where the back arrow on AccountTransactionsPage returns to:
    // "manageAccounts" when the page was opened from the "Transactions" button
    // of an account there; empty (no back arrow) when it was opened from the
    // tabs of Cash Flow or Ctrl+K (openView()).
    property string accountTransactionsReturnViewId: ""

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

    // Overlay views: full-content pages reached from a tab (or,
    // for "accountTransactions", from a button inside another overlay) that
    // replace the StackLayout rather than living in it — see the Loaders
    // below.
    readonly property var overlayViewIds: [
        "importTransactions", "manageCategories", "categoryRules",
        "manageAccounts", "accountTypes", "accountTransactions", "accountDetails", "internalTransfers", "regularOperations",
        // The pages of the Investments sub-menu, and the market explorer.
        "investmentOverview", "investmentUpdate", "investmentHistory", "investmentAsset", "portfolioVsDeposits", "assetAllocation", "monthlyPerformance",
        "investmentRetrospective", "investmentForecast", "exploreMarkets",
        "savingsForecast"
    ]
    readonly property bool isOverlayView: root.overlayViewIds.indexOf(root.currentViewId) !== -1
                                          || root.savingsAccountId >= 0 || root.currentAccountId >= 0

    // The tabs of the current accounts (Cash Flow) and of the savings accounts
    // (Savings): "currentAccount_<accounts.id>", "savingsAccount_<accounts.id>".
    // They follow the list of the accounts (a new one, a new name).
    readonly property string currentAccountPrefix: "currentAccount_"
    readonly property string savingsAccountPrefix: "savingsAccount_"
    function accountViews(kind, prefix) {
        return AccountController.accounts
            .filter((account) => account.kind === kind)
            .map((account) => ({ id: prefix + account.id, label: account.name }))
    }
    // The tab of a savings account has the colour of the type of the account
    // around it, and a menu (AccountTabMenu).
    function savingsViews() {
        return AccountController.accounts
            .filter((account) => account.kind === "savings")
            .map((account) => ({
                id: root.savingsAccountPrefix + account.id, label: account.name, hasMenu: true,
                outline: account.typeColor.length > 0 ? Theme.adapt(account.typeColor) : Theme.surface1
            }))
    }
    // The account of a tab, -1 when the view is not a tab with this prefix.
    function accountOfView(viewId, prefix) {
        return viewId.startsWith(prefix) ? Number(viewId.slice(prefix.length)) : -1
    }
    readonly property int currentAccountId: root.accountOfView(root.currentViewId, root.currentAccountPrefix)
    readonly property int savingsAccountId: root.accountOfView(root.currentViewId, root.savingsAccountPrefix)

    // The sections of the dock, and the pages of each section (its tabs).
    // The first page of a section opens when its dock entry is clicked. The
    // id of a page is the id of a StackLayout page (`stackViewIds`) or of an
    // overlay (`overlayViewIds`).
    // A section with `groups` has no tabs: its dock entry opens the menu of its
    // pages (DockMenu), and each page has the `group` of its column.
    readonly property var sections: [
        { id: "overview", label: qsTr("Home"), icon: "home", views: [
            { id: "overview", label: qsTr("Overview") },
            { id: "accountDetails", label: qsTr("Account Details") }
        ] },
        // The overview, one tab for each current account, then the operations
        // of every account (savings too), their categories and their import.
        { id: "cashflow", label: qsTr("Cash Flow"), icon: "flow", views: [
            { id: "cashflow", label: qsTr("Overview") }
        ].concat(root.accountViews("current", root.currentAccountPrefix), [
            { id: "accountTransactions", label: qsTr("All operations") },
            // The subscriptions, bills, income and transfers that come back.
            { id: "regularOperations", label: qsTr("Regular Operations") },
            { id: "manageCategories", label: qsTr("Categories") },
            // "Always put this merchant in this category", made in the import review.
            { id: "categoryRules", label: qsTr("Category rules") },
            // #207: the moves between two accounts of the net worth.
            { id: "internalTransfers", label: qsTr("Internal Transfers") },
            { id: "importTransactions", label: qsTr("Import a statement") }
        ]) },
        // The overview, one tab for each savings account, and their forecast.
        { id: "savings", label: qsTr("Savings"), icon: "savings", views: [
            { id: "savings", label: qsTr("Overview") }
        ].concat(root.savingsViews(), [
            { id: "savingsForecast", label: qsTr("Forecast") }
        ]) },
        // Its pages are in the menu of its dock entry (DockMenu), by group, and
        // it has no tabs.
        { id: "investments", label: qsTr("Investments"), icon: "invest", groups: [
            { id: "direct", label: qsTr("Direct access") },
            { id: "portfolio", label: qsTr("Portfolio") },
            { id: "performance", label: qsTr("Performance") }
        ], views: [
            { id: "investmentOverview", group: "direct", label: qsTr("Overview") },
            // The lines of every account, by account (InvestmentsPage).
            { id: "investments", group: "portfolio", label: qsTr("My positions") },
            // The prices: online, and typed by hand (InvestmentUpdatePage).
            { id: "investmentUpdate", group: "portfolio", label: qsTr("Update") },
            // Every buy, sell and price of an account, to change; the import.
            { id: "investmentHistory", group: "portfolio", label: qsTr("History") },
            // The page of one line: opened from a line, not in the menu (hidden).
            { id: "investmentAsset", label: qsTr("Line"), hidden: true },
            { id: "portfolioVsDeposits", group: "portfolio", label: qsTr("Portfolio vs Deposits (P&L)") },
            { id: "assetAllocation", group: "portfolio", label: qsTr("Asset Allocation") },
            { id: "monthlyPerformance", group: "performance", label: qsTr("Monthly Performance") },
            { id: "investmentRetrospective", group: "performance", label: qsTr("Look back") },
            { id: "investmentForecast", group: "performance", label: qsTr("Forecast") },
            { id: "exploreMarkets", group: "direct", label: qsTr("Explore the markets") }
        ] },
        { id: "projects", label: qsTr("Projects"), icon: "projects", views: [
            { id: "projects", label: qsTr("Projects") }
        ] },
        // The accounts and their lists, apart from the settings of the app.
        { id: "accounts", label: qsTr("Accounts"), icon: "wallet", views: [
            { id: "manageAccounts", label: qsTr("Manage Accounts") },
            { id: "accountTypes", label: qsTr("Account types & categories") }
        ] },
        { id: "admin", label: qsTr("Settings"), icon: "settings", views: [
            // The language and the theme of the app.
            { id: "settings", label: qsTr("Settings") },
            // The update check and the versions of the channel (#117).
            { id: "updates", label: qsTr("Updates") },
            { id: "databaseManagement", label: qsTr("Database Management") }
        ] }
    ]

    // The pages of the StackLayout, in the order of its children below.
    readonly property var stackViewIds: [
        "overview", "cashflow", "savings", "investments", "projects",
        "databaseManagement", "updates", "settings"
    ]
    readonly property int stackIndex: Math.max(0, root.stackViewIds.indexOf(root.currentViewId))

    // The section that holds the page on screen.
    readonly property var currentSection: {
        for (const section of root.sections)
            for (const view of section.views)
                if (view.id === root.currentViewId)
                    return section
        return root.sections[0]
    }

    // Every page, for the command palette (Ctrl+K).
    readonly property var paletteEntries: {
        let list = []
        for (const section of root.sections)
            for (const view of section.views.filter((v) => !v.hidden))
                list.push({ id: view.id, label: view.label, section: section.label })
        return list
    }

    // The page of one investment line (InvestmentAssetPage), and the tab that
    // opened it (its back arrow returns there).
    property int investmentAssetId: -1
    property string investmentAssetReturnViewId: "investments"
    function openInvestmentAsset(assetId, returnViewId) {
        root.investmentAssetId = assetId
        root.investmentAssetReturnViewId = returnViewId
        root.currentViewId = "investmentAsset"
    }

    // Opens a page. "All operations" opened from the tabs or Ctrl+K shows
    // every account, and no back arrow.
    function openView(viewId) {
        if (viewId === "accountTransactions") {
            root.accountTransactionsIndex = -1
            root.accountTransactionsReturnViewId = ""
        }
        root.currentViewId = viewId
    }

    // Opens the page of an account, from its card on the Overview: its tab of
    // Cash Flow or Savings, or "My positions" with the lines of this account.
    // group: 0 day-to-day, 1 savings, 2 investments.
    function openAccount(accountId, group) {
        if (group === 2) {
            // The page first: it reads the accounts again when it is shown.
            root.openView("investments")
            investmentsPage.showAccount(accountId)
        } else {
            root.openView((group === 1 ? root.savingsAccountPrefix : root.currentAccountPrefix) + accountId)
        }
    }

    // ── Top bar ───────────────────────────────────────────────────────────────
    TopBar {
        id: topBar
        anchors { top: parent.top; left: parent.left; right: parent.right }
        appName: Application.displayName
        onSearchClicked: palette.open()
        onThemeToggled: Appearance.theme = Theme.dark ? "light" : "dark"
    }

    Shortcut {
        sequence: "Ctrl+K"
        context: Qt.ApplicationShortcut
        onActivated: palette.open()
    }

    // "+ … account" of Cash Flow, Savings and Investments: the form of Manage
    // Accounts, with the kind of the section.
    AccountFormDialog { id: quickAccountDialog }

    CommandPalette {
        id: palette
        parent: Overlay.overlay
        entries: root.paletteEntries
        // Ctrl+K works while the menu of the dock is open.
        onAboutToShow: dockMenu.close()
        onViewChosen: (viewId) => root.openView(viewId)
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
        anchors { top: topBar.bottom; left: parent.left; right: parent.right }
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

    // ── Tabs of the section ──────────────────────────────────────────────────
    SectionTabs {
        id: sectionTabs
        anchors {
            top: updateBanner.bottom; left: parent.left; right: parent.right
            topMargin: visible ? 12 : 0; leftMargin: 20; rightMargin: 20
        }
        height: visible ? implicitHeight : 0
        visible: root.currentSection.views.length > 1 && root.currentSection.groups === undefined
        views: root.currentSection.views.filter((v) => !v.hidden)
        currentViewId: root.currentViewId
        onViewSelected: (viewId) => root.openView(viewId)
        onViewMenuRequested: (viewId) => accountTabMenu.openFor(root.accountOfView(viewId, root.savingsAccountPrefix))
        // The regular operations to confirm.
        badges: ({ regularOperations: regularBadge.suggestionCount })
    }
    // The right click on the tab of a savings account.
    AccountTabMenu {
        id: accountTabMenu
        onAccountRemoved: (accountId) => {
            if (root.savingsAccountId === accountId)
                root.openView("savings")
        }
    }
    // The number of prices is on the dock, so on every page: read again each time
    // a page opens. The regular operations: each time a page of Cash Flow opens.
    PriceUpdateController { id: priceBadge }
    RegularOperationsController { id: regularBadge }
    Connections {
        target: root
        function onCurrentViewIdChanged() {
            priceBadge.reload()
            // The page itself tells when it has read the data.
            if (root.currentSection.id === "cashflow" && root.currentViewId !== "regularOperations")
                regularBadge.reload()
        }
    }

    // The top of the pages: below the tabs, or below the banner.
    Item {
        id: pageTop
        anchors { top: sectionTabs.bottom; left: parent.left; right: parent.right }
        height: sectionTabs.visible ? 4 : 0
    }

    // ── Dock ─────────────────────────────────────────────────────────────────
    // The bottom strip keeps the dock off the pages: no page goes under it.
    Rectangle {
        id: dockStrip
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
        height: dock.implicitHeight + 20
        color: Theme.crust

        Dock {
            id: dock
            anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 6 }
            width: implicitWidth
            height: implicitHeight
            availableWidth: root.width - 24
            sections: root.sections
            currentSectionId: root.currentSection.id
            openMenuId: dockMenu.visible ? dockMenu.section.id : ""
            // The lines whose price, typed by hand, is older than a week.
            badges: ({ investments: priceBadge.dueCount })
            onSectionSelected: (sectionId) => {
                const section = root.sections.find((s) => s.id === sectionId)
                if (section.groups !== undefined) {
                    dockMenu.section = section
                    dockMenu.open()
                } else {
                    root.openView(section.views[0].id)
                }
            }
            onAddClicked: root.openView("importTransactions")

            DockMenu {
                id: dockMenu
                property var section: ({ id: "", groups: [], views: [] })
                groups: section.groups
                views: section.views.filter((v) => !v.hidden)
                // The page of a line keeps the page that opened it.
                currentViewId: root.currentViewId === "investmentAsset" ? root.investmentAssetReturnViewId : root.currentViewId
                badges: ({ investmentUpdate: priceBadge.dueCount })
                roomWidth: root.width - 40
                roomHeight: root.height - dockStrip.height - topBar.height
                onViewSelected: (viewId) => root.openView(viewId)
            }
        }
    }

    // ── Page content ─────────────────────────────────────────────────────────
    StackLayout {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        visible: !root.isOverlayView
        currentIndex: root.stackIndex

        OverviewPage {
            onAccountRequested: (accountId, group) => root.openAccount(accountId, group)
        }
        CashFlowPage {
            onImportRequested: root.openView("importTransactions")
            onAccountRequested: (accountId) => root.openView(root.currentAccountPrefix + accountId)
            onNewAccountRequested: (kind) => quickAccountDialog.openForNew("", kind)
        }
        SavingsPage {
            onNewAccountRequested: (kind) => quickAccountDialog.openForNew("", kind)
            onAccountRequested: (accountId) => root.openView(root.savingsAccountPrefix + accountId)
        }
        InvestmentsPage {
            id: investmentsPage
            onAssetRequested: (assetId) => root.openInvestmentAsset(assetId, "investments")
            onHistoryRequested: root.openView("investmentHistory")
        }
        ProjectsPage                  {}
        DatabaseManagementPage        { prodDatabasePath: root.prodDatabasePath }
        UpdatesPage                   {}
        SettingsPage                  {}
    }

    // ── Overlay — Import Transactions (a tab of `sections`). Loaded the first time it is shown, then kept: the
    //    review of a statement survives a visit to another page, for example
    //    to add a missing category (#64). "Done" on the report resets it. ────
    Loader {
        id: importPageLoader
        property bool kept: false
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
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
            // "Done" on the report: the saved transactions.
            onCloseRequested: root.openView("accountTransactions")
        }
    }

    // ── Overlay — Manage Categories (a tab of `sections`). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "manageCategories"
        visible: active
        sourceComponent: categoriesPageComponent
    }

    Component {
        id: categoriesPageComponent
        CategoriesManagePage {
            onCloseRequested: root.openView("accountTransactions")
        }
    }

    // ── Overlay — Category Rules (a tab of `sections`). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "categoryRules"
        visible: active
        sourceComponent: CategoryRulesPage {}
    }

    // ── Overlay — Manage Accounts (a tab of `sections`). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "manageAccounts"
        visible: active
        sourceComponent: accountsPageComponent
    }

    Component {
        id: accountsPageComponent
        AccountsManagePage {
            onCloseRequested: root.currentViewId = "overview"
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

    // ── Overlay — All operations (a tab of Cash Flow, and "Transactions" on a
    //    row of Manage Accounts). Lazily loaded/unloaded via Loader.active. ──
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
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
            showBackButton: root.accountTransactionsReturnViewId.length > 0
            onCloseRequested: root.currentViewId = root.accountTransactionsReturnViewId
        }
    }

    // ── Overlay — Internal Transfers (#207). Lazily loaded/unloaded via
    //    Loader.active. ──────────────────────────────────────────────────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "internalTransfers"
        visible: active
        sourceComponent: internalTransfersPageComponent
    }

    Component {
        id: internalTransfersPageComponent
        InternalTransfersPage {
            onCloseRequested: root.openView("accountTransactions")
        }
    }

    // ── Overlay — Regular Operations (a tab of Cash Flow). Lazily
    //    loaded/unloaded via Loader.active. ──────────────────────────────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "regularOperations"
        visible: active
        sourceComponent: RegularOperationsPage {
            onEdited: regularBadge.reload()
        }
    }

    // ── Overlay — Account Types & Categories (a tab of `sections`). Lazily loaded/unloaded via Loader.active. ──────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "accountTypes"
        visible: active
        sourceComponent: accountTypesPageComponent
    }

    Component {
        id: accountTypesPageComponent
        AccountTypesCategoriesPage {
            onCloseRequested: root.currentViewId = "manageAccounts"
        }
    }

    // ── Overlay — one current account (a tab of Cash Flow): the Cash Flow
    //    page of this account, with its operations. ──────────────────────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentAccountId >= 0
        visible: active
        sourceComponent: CashFlowPage {
            accountId: root.currentAccountId
            onImportRequested: root.openView("importTransactions")
        }
    }

    // ── Overlay — one savings account (a tab of Savings). Lazily
    //    loaded/unloaded via Loader.active; another account keeps the page. ──
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.savingsAccountId >= 0
        visible: active
        sourceComponent: SavingsAccountPage { accountId: root.savingsAccountId }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "savingsForecast"
        visible: active
        sourceComponent: SavingsForecastPage {}
    }

    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentUpdate"
        visible: active
        sourceComponent: InvestmentUpdatePage {}
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentHistory"
        visible: active
        sourceComponent: InvestmentHistoryPage {
            onAssetRequested: (assetId) => root.openInvestmentAsset(assetId, "investmentHistory")
        }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentAsset"
        visible: active
        sourceComponent: InvestmentAssetPage {
            assetId: root.investmentAssetId
            onBackRequested: root.openView(root.investmentAssetReturnViewId)
            onHistoryRequested: root.openView("investmentHistory")
        }
    }

    // ── Overlays — the pages of the Investments sub-menu: Portfolio vs
    //    Deposits, Asset Allocation, Monthly Performance (read only,
    //    InvestmentAnalysisController). Lazily loaded/unloaded via
    //    Loader.active. ──────────────────────────────────────────────────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentOverview"
        visible: active
        sourceComponent: InvestmentOverviewPage {
            onUpdateRequested: root.openView("investmentUpdate")
            onAssetCategoriesRequested: root.openView("accountTypes")
            onNewAccountRequested: (kind) => quickAccountDialog.openForNew("", kind)
        }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "portfolioVsDeposits"
        visible: active
        sourceComponent: InvestmentPerformancePage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "assetAllocation"
        visible: active
        sourceComponent: InvestmentAllocationPage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "monthlyPerformance"
        visible: active
        sourceComponent: InvestmentMonthlyPage {
            onCloseRequested: root.currentViewId = "investments"
        }
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentRetrospective"
        visible: active
        sourceComponent: InvestmentRetrospectivePage {}
    }
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
        }
        active: root.currentViewId === "investmentForecast"
        visible: active
        sourceComponent: InvestmentForecastPage {}
    }

    // ── Overlay — Explore the markets. Loaded the first time it is shown,
    //    then kept, as Import Transactions: the list, the filters and the
    //    asset that is open survive a visit to another page, and the market
    //    data is not read again. ──────────────────────────────────────────
    Loader {
        id: marketsLoader
        property bool kept: false
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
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

    // ── Overlay — Account Details (a tab of `sections`). Lazily loaded/unloaded via Loader.active. Own
    //    tab under Home (not Account Management — this is a
    //    read-only analysis view, not an admin/CRUD page).
    //    Backing QML type/file is still AccountHistoryPage.qml — same
    //    "label renamed, class name unchanged" precedent as
    //    SnapshotImportController backing "Import Transactions". ──────────
    Loader {
        anchors {
            top: pageTop.bottom; bottom: dockStrip.top
            left: parent.left; right: parent.right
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

    // Every text of the window can be selected and copied, the popups included.
    TextSelectionLayer {}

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
