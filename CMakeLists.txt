cmake_minimum_required(VERSION 3.21)

# ── Version — single source of truth is version.json ─────────────────────────
# The version is NOT typed here. version.json's "current" field is read below
# and fed straight into project(... VERSION ...), so the build, the installers,
# the release tag and the changelog can never drift apart. The release flow
# sets it (see CI-CD.md); change it with `python tools/version.py bump`, never
# by editing a number in this file.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.json" FD_VERSION_JSON)
string(JSON FD_VERSION GET "${FD_VERSION_JSON}" current)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/version.json")

project(FinanceDashboard VERSION ${FD_VERSION} LANGUAGES C CXX)
message(STATUS "FinanceDashboard version ${PROJECT_VERSION} (from version.json)")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── App identity — prod or test (#130) ────────────────────────────────────────
# The Test app ("Finance Dashboard Test") installs next to the prod app and
# runs at the same time, with its own:
#   - application name: its data folder and settings are separate
#     (QStandardPaths::AppDataLocation, QSettings);
#   - Windows setup identity: AppId, install folder, Start menu folder,
#     shortcuts and uninstall entry;
#   - Linux desktop entry, icon and AppStream id (the AppImage);
#   - icon (an orange "TEST" band, packaging/icons/make-icons.py) and window
#     title ("Finance Dashboard (Test)").
# The experimental and preprod builds use it (#129). One identity for each
# build directory:  cmake -B build-test -DFD_APP_IDENTITY=test
# The .deb and the .tar.gz are for the prod app only.
set(FD_APP_IDENTITY "prod" CACHE STRING "The identity of the app: prod or test (#130)")
set_property(CACHE FD_APP_IDENTITY PROPERTY STRINGS prod test)
# The application name of the prod app: its data folder. The Test app copies
# the prod database from there ("Copy my prod database", #130).
set(FD_PROD_APP_NAME "FinanceDashboard")
if(FD_APP_IDENTITY STREQUAL "prod")
    set(FD_APP_IS_TEST      0)
    set(FD_APP_NAME         "${FD_PROD_APP_NAME}")     # data folder, settings, package and file names
    set(FD_APP_DISPLAY_NAME "Finance Dashboard")       # shortcuts, Start menu folder
    set(FD_APP_WINDOW_TITLE "Finance Dashboard")
    set(FD_APP_FILE_ID      "finance-dashboard")       # desktop entry and icon files
    set(FD_APP_METAINFO_ID  "io.github.nicolas_goyon.FinanceDashboard")
    # The AppId MUST stay the same for the lifetime of the product: see the
    # CPack part below.
    set(FD_INNOSETUP_APP_ID "9F2B4E7C-3A61-4C0D-9E8B-5D7A1C46F0B3")
elseif(FD_APP_IDENTITY STREQUAL "test")
    set(FD_APP_IS_TEST      1)
    set(FD_APP_NAME         "FinanceDashboardTest")
    set(FD_APP_DISPLAY_NAME "Finance Dashboard Test")
    set(FD_APP_WINDOW_TITLE "Finance Dashboard (Test)")
    set(FD_APP_FILE_ID      "finance-dashboard-test")
    set(FD_APP_METAINFO_ID  "io.github.nicolas_goyon.FinanceDashboardTest")
    set(FD_INNOSETUP_APP_ID "30296817-401F-4AB5-8B40-42BF8DC81C7F")
else()
    message(FATAL_ERROR "FD_APP_IDENTITY is \"${FD_APP_IDENTITY}\": use prod or test.")
endif()
message(STATUS "App identity: ${FD_APP_IDENTITY} (${FD_APP_DISPLAY_NAME})")

# ── Pre-release suffix (#129) ─────────────────────────────────────────────────
# The experimental and preprod pre-releases of the Test app add a SemVer
# suffix to the version of version.json: 0.2.2-exp.57, 0.2.2-exp.61.pr12,
# 0.2.2-rc.70 (the number is the run number of the CI workflow). CI computes
# it (tools/release_flow.py channel) and passes it with
# -DFD_VERSION_SUFFIX=-exp.57. It goes into the version of the app
# (QCoreApplication::applicationVersion(), which the updater compares, #117),
# the setup and the package file names. Empty for a release and a local build.
set(FD_VERSION_SUFFIX "" CACHE STRING "Pre-release suffix of the version (#129): -exp.<run>, -exp.<run>.pr<number> or -rc.<run>")
if(NOT FD_VERSION_SUFFIX STREQUAL "")
    # SemVer identifiers: a number with no leading zero, or digits and letters
    # with at least one letter.
    if(NOT FD_VERSION_SUFFIX MATCHES "^-(exp|rc)(\\.(0|[1-9][0-9]*|[0-9A-Za-z]*[A-Za-z][0-9A-Za-z]*))+$")
        message(FATAL_ERROR "FD_VERSION_SUFFIX is \"${FD_VERSION_SUFFIX}\": use -exp.<run>, -exp.<run>.pr<number> or -rc.<run>.")
    endif()
    if(NOT FD_APP_IDENTITY STREQUAL "test")
        message(FATAL_ERROR "FD_VERSION_SUFFIX is for the pre-releases, which are Test app builds: add "
                            "-DFD_APP_IDENTITY=test, or clear the suffix with -DFD_VERSION_SUFFIX= (a build "
                            "directory keeps it).")
    endif()
endif()
set(FD_FULL_VERSION "${PROJECT_VERSION}${FD_VERSION_SUFFIX}")
message(STATUS "Version of the packages: ${FD_FULL_VERSION}")

include(GNUInstallDirs)

# The layout of the install tree, the same for every package and for the
# Docker build (#93):
#   FinanceDashboard[.exe]           the launcher: checks the requirements of the
#                                    app, then starts it (launcher/)
#   app/FinanceDashboardApp[.exe]    the app
#   app/*.dll (Windows), app/lib/ (Linux), app/plugins/, app/qml/, app/qt.conf
#   app/requirements.txt             the list of files that the launcher checks
#   share/                           Linux: desktop entry, icon, metainfo
# Qt's deploy script takes its bin and lib folders from these two variables
# (QT_DEPLOY_BIN_DIR, QT_DEPLOY_LIB_DIR), so set them before find_package().
# The plugins and qml folders are set next to install(SCRIPT) below.
set(FD_APP_DIR "app")
set(FD_APP_EXE_NAME "FinanceDashboardApp")
set(CMAKE_INSTALL_BINDIR "${FD_APP_DIR}")
set(CMAKE_INSTALL_LIBDIR "${FD_APP_DIR}/lib")

# Qt Quick / QML + Qt Graphs (2D). Qt Charts and Widgets are no longer used.
find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick Qml Graphs Sql QuickControls2 Network Concurrent LinguistTools)

qt_standard_project_setup(REQUIRES 6.10)

# QTP0004: auto-generate qmldir for QML files in subdirectories
qt_policy(SET QTP0004 NEW)

# QML modules build into <build>/qml/<URI path>. For an executable, the default
# is <build>/<URI path>, here <build>/FinanceDashboard: a folder with the name
# of the project in the build folder, next to the executables. Qt adds this
# directory to the import path of qmllint and qmlcachegen.
# https://doc.qt.io/qt-6/cmake-variable-qt-qml-output-directory.html
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

# ── UI-independent C++ (db / models / utils / predict / import) ──────────────
# The app below and the tests (tests/CMakeLists.txt) compile this same list, so
# a file added here is in both. Absolute paths, because tests/ is another
# source directory.
set(FD_CORE_SOURCES
    src/models/ImportedStatement.h
    src/models/ImportLog.h
    src/models/Category.h
    src/models/Account.h
    src/models/DefaultCategories.h
    src/models/DefaultCategories.cpp
    src/models/CategoryUpgrade.h
    src/models/CategoryUpgrade.cpp
    src/models/DefaultAccounts.h
    src/models/DefaultAccounts.cpp
    src/models/Transaction.h
    src/models/CategoryRule.h
    src/models/AssetProfile.h
    src/models/InvestmentGoal.h
    src/models/Project.h
    src/models/RegularOperation.h
    src/models/SavingsRate.h
    src/models/Transfer.h
    src/models/Investment.h
    src/db/tables/CategoriesTable.h
    src/db/tables/CategoriesTable.cpp
    src/db/tables/SubcategoriesTable.h
    src/db/tables/SubcategoriesTable.cpp
    src/db/tables/AccountsTable.h
    src/db/tables/AccountsTable.cpp
    src/db/tables/AccountHashesTable.h
    src/db/tables/AccountHashesTable.cpp
    src/db/tables/AccountCategoriesTable.h
    src/db/tables/AccountCategoriesTable.cpp
    src/db/tables/AccountTypesTable.h
    src/db/tables/AccountTypesTable.cpp
    src/db/tables/TransactionsTable.h
    src/db/tables/TransactionsTable.cpp
    src/db/tables/AccountBalanceCheckpointsTable.h
    src/db/tables/AccountBalanceCheckpointsTable.cpp
    src/db/tables/CategoryRulesTable.h
    src/db/tables/CategoryRulesTable.cpp
    src/db/tables/SettingsTable.h
    src/db/tables/SettingsTable.cpp
    src/db/tables/InvestmentAssetsTable.h
    src/db/tables/InvestmentAssetsTable.cpp
    src/db/tables/AssetCategoriesTable.h
    src/db/tables/AssetCategoriesTable.cpp
    src/db/tables/AssetOnlinePricesTable.h
    src/db/tables/AssetOnlinePricesTable.cpp
    src/db/tables/InvestmentGoalsTable.h
    src/db/tables/InvestmentGoalsTable.cpp
    src/db/tables/RegularOperationsTable.h
    src/db/tables/RegularOperationsTable.cpp
    src/db/tables/TransferRefusalsTable.h
    src/db/tables/TransferRefusalsTable.cpp
    src/db/tables/SavingsRatesTable.h
    src/db/tables/SavingsRatesTable.cpp
    src/db/tables/ProjectsTable.h
    src/db/tables/ProjectsTable.cpp
    src/db/tables/AssetOperationsTable.h
    src/db/tables/AssetOperationsTable.cpp
    src/db/tables/SqlPrepare.h
    src/db/tables/SqlText.h
    src/db/ProjectUpgrade.h
    src/db/ProjectUpgrade.cpp
    src/db/Database.h
    src/db/Database.cpp
    src/utils/Formatter.h
    src/utils/Money.h
    src/utils/AccountHashing.h
    src/calc/TransferMatcher.h
    src/calc/TransferMatcher.cpp
    src/calc/RegularCalc.h
    src/calc/RegularCalc.cpp
    src/calc/RoundUps.h
    src/calc/RoundUps.cpp
    src/calc/NetWorthCalc.h
    src/calc/NetWorthCalc.cpp
    src/calc/CashFlowCalc.h
    src/calc/CashFlowCalc.cpp
    src/calc/SavingsCalc.h
    src/calc/SavingsCalc.cpp
    src/calc/SavingsForecast.h
    src/calc/SavingsForecast.cpp
    src/calc/LoanCalc.h
    src/calc/LoanCalc.cpp
    src/calc/ProjectSavings.h
    src/calc/ProjectSavings.cpp
    src/calc/ProjectSheet.h
    src/calc/ProjectSheet.cpp
    src/calc/ProjectScript.h
    src/calc/ProjectScript.cpp
    src/calc/InvestmentCalc.h
    src/calc/InvestmentCalc.cpp
    src/calc/InvestorProfile.h
    src/calc/InvestorProfile.cpp
    src/calc/YearGains.h
    src/calc/YearGains.cpp
    src/calc/Retrospective.h
    src/calc/Retrospective.cpp
    src/calc/Forecast.h
    src/calc/Forecast.cpp
    src/utils/StatusMessage.h
    src/utils/StatusMessage.cpp
    # Category prediction. UI-independent
    # and Qt-Core-only — no QML_ELEMENT, no QObject; SnapshotImportController
    # below owns an instance and does the QML plumbing.
    src/predict/LabelNormalizer.h
    src/predict/LabelNormalizer.cpp
    src/predict/CategoryPredictor.h
    src/predict/CategoryPredictor.cpp
    # Statement-import template system.
    # UI-independent — no QML_ELEMENT here, that's SnapshotImportController below.
    src/import/ImportTemplate.h
    src/import/ImportTemplateRegistry.h
    src/import/ImportTemplateRegistry.cpp
    src/import/SumeriaCcpCsvExtractionTemplate.h
    src/import/SumeriaCcpCsvExtractionTemplate.cpp
    # Removes the bank identifiers of every imported row (#202).
    src/import/StatementSanitizer.h
    src/import/StatementSanitizer.cpp
    # Bulk import of the history of an investment account.
    src/import/AssetHistoryImport.h
    src/import/AssetHistoryImport.cpp
    # The update check (#117): versions, the list of releases, the kind of
    # installation and the package of a new version. Qt Core only, no network
    # — UpdateController and UpdateInstaller below download.
    src/update/SemVer.h
    src/update/SemVer.cpp
    src/update/ReleaseFeed.h
    src/update/ReleaseFeed.cpp
    src/update/UpdatePackage.h
    src/update/UpdatePackage.cpp
    # The encrypted file that carries the database to another computer.
    src/sync/SyncFile.h
    src/sync/SyncFile.cpp
    # Argon2id and XChaCha20-Poly1305 (src/third_party/monocypher/README.md).
    src/third_party/monocypher/monocypher.h
    src/third_party/monocypher/monocypher.c
)
list(TRANSFORM FD_CORE_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
# Argon2id is slow on purpose (0.2 s), and 8 times slower without optimization:
# a Debug build optimizes this one file. Not with MSVC: /O2 does not go with
# the /RTC1 of its Debug flags. (tests/CMakeLists.txt does the same: a source
# property is only for the targets of its directory.)
set(FD_MONOCYPHER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/monocypher/monocypher.c")
if(NOT MSVC)
    set_source_files_properties("${FD_MONOCYPHER_SOURCE}" PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()

# ── Executable — entry point + start-up stage + the core above ──────────────────
qt_add_executable(FinanceDashboard
    src/main.cpp
    # Start-up stage: requirement checks + initialization, run before the main
    # window loads.
    src/startup/StartupChecks.h
    src/startup/StartupChecks.cpp
    # The network access of the QML engine: local files and resources only
    # (#117, ARCHITECTURE.MD § Network rule).
    src/startup/LocalOnlyNetwork.h
    src/startup/LocalOnlyNetwork.cpp
    ${FD_CORE_SOURCES}
)

# NOTE — tools/predictor_selftest.cpp is deliberately NOT listed above. It has
# its own main() and is a standalone sanity harness for src/predict/; adding it
# here would give the app two entry points. It is no longer hand-run only:
# tests/CMakeLists.txt builds it as its own target and registers it with CTest
# (`cmake -DFD_BUILD_TESTS=ON`, then `ctest`), and CI runs it on every push.

# ── QML module — controllers (QML_ELEMENT) + QML UI ───────────────────────────
# Theme.qml is a QML singleton (`pragma Singleton`): every colour of the QML (#79).
set_source_files_properties(qml/components/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# ChartFill.qml too: the value of a point under an AreaSeries.
set_source_files_properties(qml/components/ChartFill.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# ProjectColors.qml too: the colours of the parts of a project.
set_source_files_properties(qml/components/ProjectColors.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# HistoryTotals.qml too: the totals of each month of the rows of a table.
set_source_files_properties(qml/components/HistoryTotals.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(FinanceDashboard
    URI FinanceDashboard
    VERSION 1.0
    SOURCES
        # PROJECT.md pages (mock data — UI pass)
        # One subfolder per page/domain under src/controllers/ (see ARCHITECTURE.MD § Directory map).
        src/controllers/common/KpiHelp.h
        src/controllers/common/NetWorthScope.h
        src/controllers/common/NetWorthScope.cpp
        src/controllers/overview/NetWorthController.h
        src/controllers/overview/NetWorthController.cpp
        src/controllers/cashflow/CashFlowController.h
        src/controllers/cashflow/CashFlowController.cpp
        # The payments that come back: subscriptions, rents, salaries.
        src/controllers/cashflow/RegularOperationsController.h
        src/controllers/cashflow/RegularOperationsController.cpp
        src/controllers/cashflow/CurrentAccountController.h
        src/controllers/cashflow/CurrentAccountController.cpp
        src/controllers/savings/SavingsText.h
        src/controllers/savings/SavingsController.h
        src/controllers/savings/SavingsController.cpp
        # The page of one savings account.
        src/controllers/savings/SavingsAccountController.h
        src/controllers/savings/SavingsAccountController.cpp
        src/controllers/savings/SavingsForecastController.h
        src/controllers/savings/SavingsForecastController.cpp
        src/controllers/investments/InvestmentsController.h
        src/controllers/investments/InvestmentsController.cpp
        # "Portfolio vs Deposits" and "Monthly Performance" (read only).
        src/controllers/investments/InvestmentAnalysisController.h
        src/controllers/investments/InvestmentAnalysisController.cpp
        # "Asset Allocation", and the form that classifies the lines.
        src/calc/Allocation.h
        src/calc/Allocation.cpp
        src/controllers/investments/AllocationController.h
        src/controllers/investments/AllocationController.cpp
        src/controllers/investments/AssetProfileController.h
        src/controllers/investments/AssetProfileController.cpp
        src/controllers/investments/AssetProfileText.h
        src/controllers/investments/AssetProfileText.cpp
        src/controllers/investments/RetrospectiveController.h
        src/controllers/investments/RetrospectiveController.cpp
        src/controllers/investments/ForecastController.h
        src/controllers/investments/ForecastController.cpp
        src/controllers/investments/InvestmentOverviewController.h
        src/controllers/investments/InvestmentOverviewController.cpp
        src/controllers/investments/AssetDetailController.h
        src/controllers/investments/AssetDetailController.cpp
        src/controllers/investments/AssetPriceController.h
        src/controllers/investments/AssetPriceController.cpp
        # The "My positions" and "Update" tabs of Investments.
        src/controllers/investments/PositionsController.h
        src/controllers/investments/PositionsController.cpp
        src/controllers/investments/PriceUpdateController.h
        src/controllers/investments/PriceUpdateController.cpp
        src/controllers/investments/TradeAmountController.h
        src/controllers/investments/TradeAmountController.cpp
        # The link of an asset to an asset of the market data source.
        src/controllers/investments/AssetLinkController.h
        src/controllers/investments/AssetLinkController.cpp
        src/controllers/investments/OnlineHistoryController.h
        src/controllers/investments/OnlineHistoryController.cpp
        # The EUR/USD rate of the Investments page.
        src/controllers/market/EuroRateController.h
        src/controllers/market/EuroRateController.cpp
        src/controllers/market/EuroHistoryController.h
        src/controllers/market/EuroHistoryController.cpp
        # Investments → Explore the markets: the list and one asset. The
        # data comes from src/market/ (Yahoo Finance, ARCHITECTURE.MD
        # § Network rule).
        src/controllers/market/MarketExplorerController.h
        src/controllers/market/MarketExplorerController.cpp
        src/controllers/market/MarketAssetController.h
        src/controllers/market/MarketAssetController.cpp
        src/market/MarketTypes.h
        src/market/MarketTypes.cpp
        src/market/MarketStats.h
        src/market/MarketStats.cpp
        src/market/MarketFormat.h
        src/market/MarketFormat.cpp
        src/market/CurrencyConversion.h
        src/market/CurrencyConversion.cpp
        src/market/YahooFinance.h
        src/market/YahooFinance.cpp
        src/market/MarketDataProvider.h
        src/market/YahooFinanceProvider.h
        src/market/YahooFinanceProvider.cpp
        src/market/Watchlist.h
        src/market/Watchlist.cpp
        src/market/SavedRates.h
        src/market/SavedRates.cpp
        src/controllers/projects/ProjectsController.h
        src/controllers/projects/ProjectsController.cpp
        # One project: its data and the rest of the app, its first lines, its pages.
        src/controllers/projects/ProjectCase.h
        src/controllers/projects/ProjectCase.cpp
        src/controllers/projects/ProjectTemplates.h
        src/controllers/projects/ProjectTemplates.cpp
        src/controllers/projects/ProjectResources.h
        src/controllers/projects/ProjectResources.cpp
        src/controllers/projects/ProjectText.h
        # The Script tab: the errors while the user types, and the colours.
        src/controllers/projects/ProjectLibrary.h
        src/controllers/projects/ProjectLibrary.cpp
        src/controllers/projects/ProjectScriptChecker.h
        src/controllers/projects/ProjectScriptChecker.cpp
        src/controllers/projects/ProjectScriptColors.h
        src/controllers/projects/ProjectScriptColors.cpp
        src/controllers/projects/ProjectController.h
        src/controllers/projects/ProjectController.cpp
        src/controllers/dataentry/SnapshotImportController.h
        src/controllers/dataentry/SnapshotImportController.cpp
        src/controllers/dataentry/CategoryController.h
        src/controllers/dataentry/CategoryController.cpp
        src/controllers/dataentry/CategoryRulesController.h
        src/controllers/dataentry/CategoryRulesController.cpp
        src/controllers/dataentry/AccountController.h
        src/controllers/dataentry/AccountController.cpp
        src/controllers/dataentry/TransfersController.h
        src/controllers/dataentry/TransfersController.cpp
        src/controllers/database/DatabaseManagementController.h
        src/controllers/database/DatabaseManagementController.cpp
        # "Sync two computers" of the same page.
        src/controllers/sync/DatabaseSyncController.h
        src/controllers/sync/DatabaseSyncController.cpp
        src/controllers/updates/UpdateController.h
        src/controllers/updates/UpdateController.cpp
        src/controllers/updates/UpdateInstaller.h
        src/controllers/updates/UpdateInstaller.cpp
        # Fonts that QML cannot name (fixed-pitch font of the system, #77).
        src/controllers/ui/Fonts.h
        src/controllers/ui/Language.h
        src/controllers/ui/Language.cpp
        # The light or dark theme of the Settings page (Theme.qml has the colours).
        src/controllers/ui/Appearance.h
        src/controllers/ui/Appearance.cpp
        # The Text under the pointer, for TextSelectionLayer.qml.
        src/controllers/ui/TextPicker.h
        src/controllers/ui/TextPicker.cpp
    QML_FILES
        qml/Main.qml
        qml/StartupErrorWindow.qml
        qml/components/KpiCard.qml
        qml/components/InfoTip.qml
        qml/components/RateNote.qml
        qml/components/InfoLabel.qml
        qml/components/ChartCard.qml
        qml/components/ChartTheme.qml
        qml/components/ChartFill.qml
        qml/components/HistoryTotals.qml
        qml/components/HistoryBarChart.qml
        qml/components/PaidInChart.qml
        qml/components/CategoryDonutCard.qml
        qml/components/DonutChart.qml
        qml/components/HoverPoint.qml
        qml/components/HoverBar.qml
        qml/components/MoneyFlow.qml
        qml/components/Icon.qml
        qml/components/CountBadge.qml
        qml/components/Dock.qml
        qml/components/DockMenu.qml
        qml/components/SectionTabs.qml
        qml/components/SectionCard.qml
        qml/components/NoteBox.qml
        qml/components/MonthField.qml
        qml/components/PartsBar.qml
        qml/components/ProjectColors.qml
        qml/components/ProjectField.qml
        qml/components/ProjectFormulaBar.qml
        qml/components/ProjectLineRow.qml
        qml/components/ProjectTable.qml
        qml/components/ProjectCalendar.qml
        qml/components/ProjectFigures.qml
        qml/components/ProjectLoanCard.qml
        qml/components/ProjectEventDate.qml
        qml/components/ProjectEventCard.qml
        qml/components/ProjectEventSheet.qml
        qml/components/ProjectScriptEditor.qml
        qml/components/ProjectScriptPanel.qml
        qml/components/ProjectSavingsChart.qml
        qml/components/ProjectLoansChart.qml
        qml/components/ProjectSituations.qml
        qml/components/ProjectTimeChart.qml
        qml/components/ProjectGraph.qml
        qml/components/ProjectRentComparison.qml
        qml/components/TopBar.qml
        qml/components/ChartLegend.qml
        qml/components/ReferenceDialog.qml
        qml/components/WaterfallChart.qml
        qml/components/CommandPalette.qml
        qml/components/ColorComboBox.qml
        qml/components/CategoryUpgradeDialog.qml
        qml/components/AddOptionPopup.qml
        qml/components/AddOptionComboBox.qml
        qml/components/SelectBox.qml
        qml/components/Chevron.qml
        qml/components/NewOptionDialog.qml
        qml/components/PageHeader.qml
        qml/components/PillButton.qml
        qml/components/GhostButton.qml
        qml/components/MenuAction.qml
        qml/components/ActionMenu.qml
        qml/components/RowActionsMenu.qml
        qml/components/StatusBadge.qml
        qml/components/AccountKindBadge.qml
        qml/components/AccountCard.qml
        qml/components/AccountFormDialog.qml
        qml/components/AccountOrderDialog.qml
        qml/components/AccountTabMenu.qml
        qml/components/DateAxisLabel.qml
        qml/components/MoneyAxisLabel.qml
        qml/components/TableScrollView.qml
        qml/components/ColumnHeaderCell.qml
        qml/components/FormRow.qml
        qml/components/DateField.qml
        qml/components/ColorPickerRow.qml
        qml/components/FormDialog.qml
        qml/components/ConfirmDialog.qml
        qml/components/AssetHistoryImportDialog.qml
        qml/components/AssetLinkDialog.qml
        qml/components/DatabaseSyncCard.qml
        qml/components/AssetProfileDialog.qml
        qml/components/AllocationCard.qml
        qml/components/ValueSlider.qml
        qml/components/EmptyState.qml
        qml/components/ChipGroup.qml
        qml/components/SliderField.qml
        qml/components/GoalDialog.qml
        qml/components/KpiGrid.qml
        qml/components/InputField.qml
        qml/components/InvestmentFilterBar.qml
        qml/components/DataTable.qml
        qml/components/TableRow.qml
        qml/components/PeriodStepper.qml
        qml/components/OperationEditDialog.qml
        qml/components/TransactionTable.qml
        qml/components/Sparkline.qml
        qml/components/TradeAmountFields.qml
        qml/components/SavingsOperationDialog.qml
        qml/components/TransferLinkDialog.qml
        qml/components/TransferSuggestions.qml
        qml/components/SavingsValuationDialog.qml
        qml/components/SavingsTermsDialog.qml
        qml/components/TextSelectionLayer.qml
        qml/components/Theme.qml
        qml/pages/OverviewPage.qml
        qml/pages/CashFlowPage.qml
        qml/pages/RegularOperationsPage.qml
        qml/pages/SavingsPage.qml
        qml/pages/SavingsAccountPage.qml
        qml/pages/SavingsForecastPage.qml
        qml/pages/InvestmentsPage.qml
        qml/pages/InvestmentOverviewPage.qml
        qml/pages/InvestmentHistoryPage.qml
        qml/pages/InvestmentUpdatePage.qml
        qml/pages/InvestmentAssetPage.qml
        qml/pages/InvestmentPerformancePage.qml
        qml/pages/InvestmentAllocationPage.qml
        qml/pages/InvestmentMonthlyPage.qml
        qml/pages/InvestmentRetrospectivePage.qml
        qml/pages/InvestmentForecastPage.qml
        qml/pages/MarketExplorerPage.qml
        qml/pages/MarketAssetView.qml
        qml/pages/ProjectsPage.qml
        qml/pages/ProjectHomePage.qml
        qml/pages/ProjectCalculationsPage.qml
        qml/pages/ProjectPresentationPage.qml
        qml/pages/ProjectScriptPage.qml
        qml/pages/ProjectResourcesPage.qml
        qml/pages/DatabaseManagementPage.qml
        qml/pages/UpdatesPage.qml
        qml/pages/ImportSnapshotPage.qml
        qml/pages/CategoriesManagePage.qml
        qml/pages/CategoryRulesPage.qml
        qml/pages/AccountsManagePage.qml
        qml/pages/AccountTypesCategoriesPage.qml
        qml/pages/AccountTransactionsPage.qml
        qml/pages/AccountHistoryPage.qml
        qml/pages/CurrentAccountDetails.qml
        qml/pages/SavingsAccountDetails.qml
        qml/pages/InvestmentAccountDetails.qml
        qml/pages/InternalTransfersPage.qml
        qml/pages/SettingsPage.qml
)

# ── Translations (Settings → Language) ───────────────────────────────────────
# English is the language of the sources: qsTr() in QML, tr() and
# QCoreApplication::translate() in C++. i18n/financedashboard_fr.ts has the
# French. lrelease builds the .qm files into the app (resource prefix /i18n,
# read by src/controllers/ui/Language.cpp). After a change of the texts:
#   cmake --build build --target update_translations
# updates the .ts files (lupdate) from the sources.
qt_add_translations(FinanceDashboard
    TS_FILES i18n/financedashboard_fr.ts
    RESOURCE_PREFIX "/i18n"
    LUPDATE_OPTIONS -no-obsolete -locations none
)

# NOTE — qml/pages/ImportSnapshotPage.qml and qml/components/AssetHistoryImportDialog.qml
# (FileDialog) and qml/components/ColorPickerRow.qml (ColorDialog) import QtQuick.Dialogs, used only from QML (no C++ API call),
# so qt_add_qml_module's import scanning
# should resolve/deploy it automatically without an explicit find_package/link
# step — same as other QML-only modules here. If the build fails to find the
# QtQuick.Dialogs plugin, add "QuickDialogs2" to the find_package(Qt6 ...) line
# above and Qt6::QuickDialogs2 to target_link_libraries() below.
#
# Same reasoning applies to qml/pages/ImportSnapshotPage.qml's `import QtCore`
# (the Settings QML type, https://doc.qt.io/qt-6/qml-qtcore-settings.html,
# used to persist the transaction table's column widths). QtCore's QML plugin ("Qt Qml Core") ships as part of
# qtdeclarative alongside QtQuick/QtQml, no separate find_package component
# needed — same auto-resolution as QtQuick.Dialogs above.

# Each active controller's subfolder must be on the include path so the
# auto-generated qml type registration .cpp can find the headers by basename.
target_include_directories(FinanceDashboard PRIVATE
    src
    src/controllers/overview
    src/controllers/cashflow
    src/controllers/savings
    src/controllers/investments
    src/controllers/market
    src/controllers/projects
    src/controllers/dataentry
    src/controllers/database
    src/controllers/sync
    src/controllers/updates
    src/controllers/ui
)

target_link_libraries(FinanceDashboard PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::Graphs
    Qt6::Sql
    Qt6::QuickControls2
    # The update check (#117): QNetworkAccessManager, HTTPS to api.github.com.
    Qt6::Network
    # The category prediction of the import runs in a worker thread (#52).
    Qt6::Concurrent
)

target_compile_definitions(FinanceDashboard PRIVATE
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>
)

# For main.cpp only:
#   - FD_VERSION_STRING, the version with its pre-release suffix (#129):
#     main.cpp passes it to QGuiApplication::setApplicationVersion(), so the
#     running app reports the same number as version.json, the installer and
#     the release tag. Never hard-code a version string in C++.
#   - the identity of the app (#130): the application name (the data folder
#     and the settings), the window title and the desktop entry, and for the
#     Test app the application name of the prod app (its database).
# On main.cpp alone, a new identity or suffix in a build directory rebuilds one
# file, not the whole app (CI builds both identities in one directory).
set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS
    "FD_VERSION_STRING=\"${FD_FULL_VERSION}\";FD_APP_NAME=\"${FD_APP_NAME}\";FD_APP_WINDOW_TITLE=\"${FD_APP_WINDOW_TITLE}\";FD_APP_FILE_ID=\"${FD_APP_FILE_ID}\";FD_APP_IS_TEST=${FD_APP_IS_TEST};FD_PROD_APP_NAME=\"${FD_PROD_APP_NAME}\"")

# The icon of the identity, for the window and the taskbar (main.cpp sets it
# from this resource) and, on Windows, for the .exe (app.rc).
set_source_files_properties("packaging/icons/${FD_APP_FILE_ID}-256.png"
    PROPERTIES QT_RESOURCE_ALIAS "app-icon.png")
qt_add_resources(FinanceDashboard "app_icon"
    PREFIX "/"
    FILES "packaging/icons/${FD_APP_FILE_ID}-256.png"
)
# The serif font of the light theme (Caladea, SIL Open Font License 1.1, see
# assets/fonts/caladea/OFL.txt, which travels with it in the resources).
# Fonts.serif (src/controllers/ui/Fonts.h) loads it.
qt_add_resources(FinanceDashboard "fonts"
    PREFIX "/fonts"
    BASE "assets/fonts"
    FILES
        "assets/fonts/caladea/Caladea-Regular.ttf"
        "assets/fonts/caladea/Caladea-Bold.ttf"
        "assets/fonts/caladea/OFL.txt"
)
if(WIN32)
    # The icon resource of the .exe: Explorer, the shortcuts of the setup and
    # the taskbar show it. Qt names it IDI_ICON1.
    # https://doc.qt.io/qt-6/appicon.html
    set(FD_APP_ICO "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/${FD_APP_FILE_ID}.ico")
    configure_file(packaging/windows/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
    target_sources(FinanceDashboard PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
endif()

# The file of the app is FinanceDashboardApp[.exe]: the name FinanceDashboard is
# the launcher's, which is the file that a user starts (#93).
set_target_properties(FinanceDashboard PROPERTIES OUTPUT_NAME "${FD_APP_EXE_NAME}")

# Windows: hide the console window in Release builds
if(WIN32)
    set_target_properties(FinanceDashboard PROPERTIES
        WIN32_EXECUTABLE $<CONFIG:Release>
    )
endif()

# ── Launcher (Windows) ─────────────────────────────────────────────────────────
# Tiny Win32 program with NO Qt dependency, linked statically, that checks the
# app's requirements (app/requirements.txt, OS version) before starting it, and
# reports loader failures (missing DLL) the app itself can't. Every package
# has it as FinanceDashboard.exe, next to app/ (the install rules below, and
# docker/scripts/deploy.py). It has the icon of the app: the shortcuts of the
# setup point to it. (On Linux the launcher is a shell script,
# launcher/linux/FinanceDashboard.sh, so nothing to build.)
if(WIN32)
    add_executable(FinanceDashboardLauncher WIN32 launcher/windows/main.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    set_target_properties(FinanceDashboardLauncher PROPERTIES
        # Not a Qt target — keep qt_standard_project_setup()'s AUTOMOC etc. off it.
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
        # MSVC: static C runtime (https://cmake.org/cmake/help/latest/prop_tgt/MSVC_RUNTIME_LIBRARY.html)
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    # MinGW / llvm-mingw: link the C++ runtime statically → no DLL besides Windows' own.
    target_link_options(FinanceDashboardLauncher PRIVATE
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-static>
    )
    target_link_libraries(FinanceDashboardLauncher PRIVATE user32)
endif()

# ── Static analysis — clang-tidy (opt-in) ──────────────────────────────────
# OFF by default so normal dev builds stay fast. Enable with:
#   cmake -B cmake-build-debug -DENABLE_CLANG_TIDY=ON
# Checks are configured in .clang-tidy at the project root — see
# README.md § Static analysis. For a one-off run without reconfiguring,
# use tools/run-clang-tidy.ps1 instead (works regardless of this option).
option(ENABLE_CLANG_TIDY "Run clang-tidy on FinanceDashboard sources during the build (uses CMAKE_<LANG>_CLANG_TIDY, see https://cmake.org/cmake/help/latest/prop_tgt/LANG_CLANG_TIDY.html)" OFF)
if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES "clang-tidy")
    if(CLANG_TIDY_EXE)
        message(STATUS "ENABLE_CLANG_TIDY is ON — using ${CLANG_TIDY_EXE}")
        set_target_properties(FinanceDashboard PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_EXE}"
        )
        # Silence clang-tidy for generated files (AUTOMOC/AUTORCC output,
        # the qml type-registration .cpp, qmltyperegistrations, etc.) by
        # dropping an all-checks-off .clang-tidy at the build directory
        # root. clang-tidy walks up from the file being linted and uses the
        # nearest .clang-tidy it finds, so anything physically inside the
        # build tree hits this before the project-root .clang-tidy. This is
        # a workaround (not an official Qt/CMake mechanism) — regenerated on
        # every configure so it survives a clean build dir.
        file(WRITE "${CMAKE_BINARY_DIR}/.clang-tidy" "Checks: '-*'\n")
    else()
        message(WARNING "ENABLE_CLANG_TIDY is ON but clang-tidy was not found on PATH — install LLVM (includes clang-tidy) and re-configure. See README.md § Static analysis.")
    endif()
endif()

# ── Tests — ctest (opt-in) ─────────────────────────────────────────────────
# OFF by default so a normal IDE build stays exactly as fast as before. CI
# turns it on (`cmake -DFD_BUILD_TESTS=ON`) and runs `ctest`. See tests/.
option(FD_BUILD_TESTS "Build the test suite and register it with CTest" OFF)
if(FD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ── Install — a self-contained, runnable directory ────────────────────────────
# `cmake --install <build> --prefix <dir>` produces a directory that runs on a
# machine with no Qt installed: the app, every Qt library it actually links,
# the Qt plugins, the QML modules and a qt.conf that points at them.
#
# Qt does the hard part. qt_generate_deploy_qml_app_script() emits a CMake
# script that runs at install time and scans the built binary for its real
# runtime dependencies:
#   Windows — drives windeployqt (DLLs + plugins + QML, flat next to the .exe)
#   Linux   — file(GET_RUNTIME_DEPENDENCIES) into lib/, plugins/ and qml/,
#             with RPATH rewritten to $ORIGIN/../lib, skipping system libraries
# https://doc.qt.io/qt-6/cmake-deployment.html
#
# Everything the CI packages (Windows setup, portable ZIP, AppImage, .deb,
# .tar.gz) is built from this one install tree — there is no second, packaging-only copy of
# the "which files ship" question. See CI-CD.md.
install(TARGETS FinanceDashboard
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Belt and braces on Linux: the deploy script rewrites RPATH itself, but saying
# it here too means the installed binary finds lib/ next to it even if the scan
# is ever skipped (e.g. a component-only install).
if(UNIX AND NOT APPLE)
    set_target_properties(FinanceDashboard PROPERTIES
        INSTALL_RPATH "$ORIGIN/lib"
    )
endif()

# The launcher, at the root of the tree, with the name that a user starts.
if(WIN32)
    install(PROGRAMS $<TARGET_FILE:FinanceDashboardLauncher>
            DESTINATION . RENAME FinanceDashboard.exe)
elseif(UNIX AND NOT APPLE)
    install(PROGRAMS launcher/linux/FinanceDashboard.sh
            DESTINATION . RENAME FinanceDashboard)
endif()

# Linux desktop-integration files. Harmless on Windows (the block is skipped),
# used by both the .deb and the AppImage. See packaging/linux/.
# Those of the identity of the build (#130): make-appimage.sh takes them from
# the install tree.
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/${FD_APP_FILE_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
    install(FILES packaging/icons/${FD_APP_FILE_ID}-256.png
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps
            RENAME ${FD_APP_FILE_ID}.png)
    install(FILES packaging/linux/${FD_APP_METAINFO_ID}.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/metainfo)
endif()

# NO_UNSUPPORTED_PLATFORM_ERROR + DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM:
# a platform Qt has no runtime-dependency support for (a static Qt, a
# cross-build) then still installs this project's own QML modules instead of
# aborting the configure, so `cmake --install` keeps working there — it just
# does not bundle Qt. MACOS_BUNDLE_POST_BUILD is deliberately not passed: newer
# Qt prints a NOTICE saying it no longer does anything.
qt_generate_deploy_qml_app_script(
    TARGET FinanceDashboard
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
)
# Qt's deploy script reads these two variables when it runs (they have no
# CMAKE_INSTALL_* variable): the plugins and the QML modules go in app/ too.
install(CODE "set(QT_DEPLOY_PLUGINS_DIR \"${FD_APP_DIR}/plugins\")\nset(QT_DEPLOY_QML_DIR \"${FD_APP_DIR}/qml\")\nset(QT_DEPLOY_TRANSLATIONS_DIR \"${FD_APP_DIR}/translations\")")
install(SCRIPT ${deploy_script})

# app/requirements.txt, after every file of app/ is there: the launcher checks
# the list before it starts the app, so that an incomplete copy gives a clear
# message. The same format as docker/scripts/deploy.py writes.
if(WIN32)
    set(FD_REQUIREMENTS_TARGET "windows")
else()
    set(FD_REQUIREMENTS_TARGET "linux")
endif()
install(CODE "set(FD_APP_DIR \"${FD_APP_DIR}\")\nset(FD_APP_EXE \"$<TARGET_FILE_NAME:FinanceDashboard>\")\nset(FD_REQUIREMENTS_TARGET \"${FD_REQUIREMENTS_TARGET}\")")
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/packaging/write-requirements.cmake")

# ── CPack — installers and portable archives ──────────────────────────────────
# Run from the build directory after `cmake --install`-able configure:
#   Windows: cpack -G INNOSETUP -> FinanceDashboard-<version>-windows-x64.exe (setup)
#            cpack -G ZIP       -> FinanceDashboard-<version>-windows-x64.zip
#   Linux:   cpack -G TGZ   -> FinanceDashboard-<version>-linux-x86_64.tar.gz
# The Linux AppImage and .deb are built from the same install tree by
# packaging/linux/make-appimage.sh and packaging/linux/make-deb.sh — CPack has
# no AppImage generator and its DEB generator can't produce the /opt layout
# this app wants, so those two live in scripts where they can be read and run
# by hand. See CI-CD.md.
set(CPACK_PACKAGE_NAME              "${FD_APP_NAME}")
set(CPACK_PACKAGE_VENDOR            "DataAnalysis")
set(CPACK_PACKAGE_CONTACT           "Nicolas Goyon <https://github.com/nicolas-goyon>")
# With the pre-release suffix (#129): Inno Setup's AppVersion, and the file
# names below.
set(CPACK_PACKAGE_VERSION           "${FD_FULL_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "Local-first personal finance dashboard — import statements, categorize, track net worth")
set(CPACK_PACKAGE_HOMEPAGE_URL      "https://github.com/nicolas-goyon/FinanceDashboard")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${FD_APP_NAME}")
# The setup's licence page needs a .txt or a .rtf; the repo's LICENSE has no
# extension, so copy it to one CPack recognises rather than keeping a second,
# hand-maintained copy of the licence text that can silently drift from it.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
               "${CMAKE_CURRENT_BINARY_DIR}/License.txt" COPYONLY)
set(CPACK_RESOURCE_FILE_LICENSE     "${CMAKE_CURRENT_BINARY_DIR}/License.txt")
set(CPACK_VERBATIM_VARIABLES        ON)
if(NOT WIN32)
    set(CPACK_STRIP_FILES ON)   # no `strip` in an MSVC toolchain — Unix only
endif()
# Start-menu shortcut and optional desktop shortcut: <exe basename> <label>. The
# Inno Setup generator makes a shortcut for each .exe with this base name,
# anywhere in the install tree, so the flat Windows layout set at the top of
# this file is fine.
# The shortcuts point to the launcher. CPack makes one for each .exe with this
# base name in any folder of the tree: the app has another name
# (FinanceDashboardApp.exe), so there is one shortcut.
set(CPACK_PACKAGE_EXECUTABLES       "FinanceDashboard" "${FD_APP_DISPLAY_NAME}")
set(CPACK_CREATE_DESKTOP_LINKS      "FinanceDashboard")

if(WIN32)
    set(CPACK_SYSTEM_NAME "windows-x64")
else()
    set(CPACK_SYSTEM_NAME "linux-${CMAKE_SYSTEM_PROCESSOR}")
endif()
set(CPACK_PACKAGE_FILE_NAME "${FD_APP_NAME}-${FD_FULL_VERSION}-${CPACK_SYSTEM_NAME}")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "FinanceDashboard-${PROJECT_VERSION}-source")

if(WIN32)
    set(CPACK_GENERATOR "INNOSETUP;ZIP")

    # Inno Setup installer. The CPack generator needs CMake >= 3.27 and finds
    # ISCC (Inno Setup 6 or later) on PATH or in its default install folder.
    # https://cmake.org/cmake/help/latest/cpack_gen/innosetup.html
    if(CMAKE_VERSION VERSION_LESS 3.27)
        message(WARNING
            "The CPack Inno Setup generator needs CMake >= 3.27; this is "
            "${CMAKE_VERSION}, so `cpack` cannot make the Windows setup. "
            "Building and running the app is not affected.")
    endif()

    # The AppId MUST stay the same for the lifetime of the product: Setup
    # updates an installed copy in place only when the AppId is the same. By
    # default CPack takes it from CPACK_PACKAGE_INSTALL_REGISTRY_KEY (the install
    # folder name), so set it explicitly. No braces: Inno Setup reads "{" as the
    # start of a constant, and UsePreviousPrivileges (default yes) needs an AppId
    # without constants.
    # The Test app has its own AppId (#130): its setup installs, updates and
    # uninstalls it without touching the prod app.
    # https://jrsoftware.org/ishelp/topic_setup_appid.htm
    set(CPACK_INNOSETUP_SETUP_AppId "${FD_INNOSETUP_APP_ID}")
    # AppVersion is CPACK_PACKAGE_VERSION, with the pre-release suffix (#129).
    # The version resource of the setup takes numbers only: up to four,
    # missing ones are zeros (https://jrsoftware.org/ishelp/topic_setup_versioninfoversion.htm).
    set(CPACK_INNOSETUP_SETUP_VersionInfoVersion "${PROJECT_VERSION}")

    # The person who installs chooses "for me only" (the default, no
    # administrator rights, %LOCALAPPDATA%\Programs) or "for all users"
    # (administrator rights, Program Files). A later setup uses the mode of the
    # installed copy and does not ask again.
    # https://jrsoftware.org/ishelp/topic_setup_privilegesrequiredoverridesallowed.htm
    set(CPACK_INNOSETUP_SETUP_PrivilegesRequired "lowest")
    set(CPACK_INNOSETUP_SETUP_PrivilegesRequiredOverridesAllowed "dialog")

    # CPack writes the architecture as "x64", which Inno Setup 6.3+ accepts with
    # a deprecation warning. "x64compatible" also allows Arm64 Windows 11, which
    # runs x64 apps through emulation.
    # https://jrsoftware.org/ishelp/topic_archidentifiers.htm
    set(CPACK_INNOSETUP_ARCHITECTURE "x64")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed "x64compatible")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode "x64compatible")

    set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/${FD_APP_FILE_ID}.ico")
    set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
    set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER "${FD_APP_DISPLAY_NAME}")
    # "Launch Finance Dashboard" check box on the last page of the setup.
    set(CPACK_INNOSETUP_RUN_EXECUTABLES "FinanceDashboard")
    # The update from the app (#117): with /RESTARTAPP=1, the silent setup
    # starts the new version when it ends (a [Run] entry and its check
    # function). See UpdateInstaller::setupArguments().
    # https://cmake.org/cmake/help/latest/cpack_gen/innosetup.html
    set(CPACK_INNOSETUP_EXTRA_SCRIPTS
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/update-restart.iss"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/old-layout.iss")
    set(CPACK_INNOSETUP_CODE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/update-restart.pas")
    # One setup at a time for each identity: a second click on "Install and
    # restart" starts a setup that stops at once while the first one runs.
    # https://jrsoftware.org/ishelp/topic_setup_setupmutex.htm
    set(CPACK_INNOSETUP_SETUP_SetupMutex "${FD_APP_NAME}Setup,Global\\${FD_APP_NAME}Setup")
else()
    set(CPACK_GENERATOR "TGZ")
endif()

include(CPack)
