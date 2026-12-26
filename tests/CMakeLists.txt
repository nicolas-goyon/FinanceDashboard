# ── Tests ─────────────────────────────────────────────────────────────────────
# Built only when FD_BUILD_TESTS=ON (see the top-level CMakeLists.txt), so a
# normal IDE build is untouched. CI configures with -DFD_BUILD_TESTS=ON and runs
# `ctest --output-on-failure`.
#
# predictor_selftest
#   tools/predictor_selftest.cpp is the existing hand-run sanity harness for
#   src/predict/ — its own main(), prints one PASS/FAIL line per check and exits
#   non-zero if any failed, which is exactly the contract CTest wants. It stays
#   where it is (README and version.md point at that path); this file just
#   gives it a build target and a test registration.
#
#   The two src/predict/*.cpp files are compiled a second time here rather than
#   shared with the app target through a library. That is deliberate: two small,
#   Qt-Core-only translation units cost nothing to recompile, and keeping the app
#   target's structure untouched means enabling tests can't change how the
#   shipped binary is built.
#
#   To replace it with a Qt Test case, as the tests below: make it a
#   qt_add_executable() with Qt6::Test.

add_executable(predictor_selftest
    ${CMAKE_SOURCE_DIR}/tools/predictor_selftest.cpp
    ${CMAKE_SOURCE_DIR}/src/predict/LabelNormalizer.cpp
    ${CMAKE_SOURCE_DIR}/src/predict/CategoryPredictor.cpp
)

target_include_directories(predictor_selftest PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(predictor_selftest PRIVATE Qt6::Core)

# The harness is console-only and must never pick up the WIN32_EXECUTABLE
# treatment the app gets — its output is the test result.
set_target_properties(predictor_selftest PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME predictor_selftest COMMAND predictor_selftest)
set_tests_properties(predictor_selftest PROPERTIES
    TIMEOUT 120
    # Nothing in the harness touches the DB or the GUI, but say so anyway so a
    # headless CI runner can never trip over a platform-plugin lookup.
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# import_save_test
#   The statement-import save path, end to end: the real SnapshotImportController
#   and the real Database on a temporary SQLite file (#16, #17, #29). Qt Test,
#   no GUI (QTEST_GUILESS_MAIN). It compiles the same core sources as the app
#   (FD_CORE_SOURCES in the top-level CMakeLists.txt) plus the controller.

find_package(Qt6 REQUIRED COMPONENTS Test)

if(NOT MSVC)
    set_source_files_properties("${FD_MONOCYPHER_SOURCE}" PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()

qt_add_executable(import_save_test
    import_save_test.cpp
    ${FD_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/SnapshotImportController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/SnapshotImportController.cpp
)
target_include_directories(import_save_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry
)
# Qt6::Qml for the QML_ELEMENT macros in the controller header only.
# Qt6::Concurrent: the controller predicts in a worker thread (#52).
target_link_libraries(import_save_test PRIVATE Qt6::Core Qt6::Sql Qt6::Qml Qt6::Concurrent Qt6::Test)
set_target_properties(import_save_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME import_save_test COMMAND import_save_test)
set_tests_properties(import_save_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# db_migration_test
#   Schema versioning (PRAGMA user_version) and each migration step, on
#   databases built the way older versions of the app left them (#20, #18).

qt_add_executable(db_migration_test
    db_migration_test.cpp
    ${FD_CORE_SOURCES}
)
target_include_directories(db_migration_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(db_migration_test PRIVATE Qt6::Core Qt6::Sql Qt6::Test)
set_target_properties(db_migration_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME db_migration_test COMMAND db_migration_test)
set_tests_properties(db_migration_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# db_write_test
#   The writes of the table classes: a null optional text, and the empty required
#   values that the Database refuses (#125); renames that reach every row that
#   uses the name, with the duplicate checks of the controllers (#34); the
#   default data written once per database (#37), the mock data (#38), the
#   order of the balance history (#36), the currency of an account (#48), and
#   the checked results of prepare(), BEGIN and COMMIT (#49), the net worth
#   flag (#206), the internal transfers (#207) and the investment assets (their
#   writes, the checks of a sell, the value of the account in the net worth, the
#   bulk import of their history: AssetHistoryImport and the controller), and
#   the operations and valuations of a savings account (its page), and the
#   cash flow of one current account, the regular operations, and the figures of the net worth: the
#   opening balances, the same period of last year, the accounts in another
#   currency (SavedRates). It compiles the core sources plus the controllers
#   below and NetWorthScope.

qt_add_executable(db_write_test
    db_write_test.cpp
    ${FD_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/AccountController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/AccountController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/CategoryController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/CategoryController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/database/DatabaseManagementController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/database/DatabaseManagementController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/TransfersController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry/TransfersController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentsController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetDetailController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetDetailController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/CashFlowController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/CashFlowController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/RegularOperationsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/RegularOperationsController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/CurrentAccountController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/cashflow/CurrentAccountController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/PositionsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/PositionsController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentOverviewController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentOverviewController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/PriceUpdateController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/PriceUpdateController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/savings/SavingsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/savings/SavingsController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/savings/SavingsAccountController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/savings/SavingsAccountController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/common/NetWorthScope.h
    ${CMAKE_SOURCE_DIR}/src/controllers/common/NetWorthScope.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/overview/NetWorthController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/overview/NetWorthController.cpp
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.h
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketFormat.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketFormat.cpp
    ${CMAKE_SOURCE_DIR}/src/market/SavedRates.h
    ${CMAKE_SOURCE_DIR}/src/market/SavedRates.cpp
)
target_include_directories(db_write_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/dataentry
    ${CMAKE_SOURCE_DIR}/src/controllers/database
)
# Qt6::Qml for the QML_ELEMENT macros in the controller headers; Qt6::Gui for
# QColor in CategoryController.
target_link_libraries(db_write_test PRIVATE Qt6::Core Qt6::Gui Qt6::Sql Qt6::Qml Qt6::Test)
set_target_properties(db_write_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME db_write_test COMMAND db_write_test)
set_tests_properties(db_write_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# db_copy_test
#   "Copy my prod database" of the Test app (#130): Database::replaceWithCopyOf()
#   and DatabaseManagementController::copyProdDatabase(), with a prod and a Test
#   database in a temporary folder. The prod file does not change; an older one
#   is upgraded in the copy; a newer one, a file that is not a database and a
#   missing file are refused; a copy that does not open is kept and the Test
#   data comes back; a Test database that another connection uses is not
#   replaced. It compiles the core sources plus the controller.
qt_add_executable(db_copy_test
    db_copy_test.cpp
    ${FD_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/controllers/database/DatabaseManagementController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/database/DatabaseManagementController.cpp
)
target_include_directories(db_copy_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/database
)
# Qt6::Qml for the QML_ELEMENT macro in the controller header.
target_link_libraries(db_copy_test PRIVATE Qt6::Core Qt6::Sql Qt6::Qml Qt6::Test)
set_target_properties(db_copy_test PROPERTIES WIN32_EXECUTABLE OFF)
add_test(NAME db_copy_test COMMAND db_copy_test)
set_tests_properties(db_copy_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# sync_test
#   "Sync two computers": SyncFile (the encryption against the values of two
#   other libraries, a wrong password, a changed byte) and
#   DatabaseSyncController with the databases of two computers in a temporary
#   folder: an export and its import, the comparison before the import (newer,
#   older, diverged, first sync, the same data), the kept databases, the
#   refused files. It compiles the core sources plus the controller.
qt_add_executable(sync_test
    sync_test.cpp
    ${FD_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/controllers/sync/DatabaseSyncController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/sync/DatabaseSyncController.cpp
)
target_include_directories(sync_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/sync
)
# Qt6::Qml for the QML_ELEMENT macro in the controller header.
target_link_libraries(sync_test PRIVATE Qt6::Core Qt6::Sql Qt6::Qml Qt6::Test)
set_target_properties(sync_test PROPERTIES WIN32_EXECUTABLE OFF)
add_test(NAME sync_test COMMAND sync_test)
set_tests_properties(sync_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# update_test
#   The update check (#117): SemVer (the order of semver.org and of the tags of
#   the release channels), the list of releases of GitHub and its channels,
#   UpdateController with a file:// list and with a local test server on
#   127.0.0.1 in place of GitHub (the request and its headers, no cookie, the
#   refused checks, a check with no answer, the check at start), the pages
#   that openPage() opens, the release notes without images (safeNotes()),
#   the installation (UpdateInstaller: the AppImage replaced, the setup and
#   its command line, the refused downloads), and the network access of the
#   QML engine (local files only). No internet. It compiles the update
#   sources, the controller, the installer and
#   src/startup/LocalOnlyNetwork.cpp.
qt_add_executable(update_test
    update_test.cpp
    ${CMAKE_SOURCE_DIR}/src/update/SemVer.h
    ${CMAKE_SOURCE_DIR}/src/update/SemVer.cpp
    ${CMAKE_SOURCE_DIR}/src/update/ReleaseFeed.h
    ${CMAKE_SOURCE_DIR}/src/update/ReleaseFeed.cpp
    ${CMAKE_SOURCE_DIR}/src/update/UpdatePackage.h
    ${CMAKE_SOURCE_DIR}/src/update/UpdatePackage.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/updates/UpdateController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/updates/UpdateController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/updates/UpdateInstaller.h
    ${CMAKE_SOURCE_DIR}/src/controllers/updates/UpdateInstaller.cpp
    ${CMAKE_SOURCE_DIR}/src/startup/LocalOnlyNetwork.h
    ${CMAKE_SOURCE_DIR}/src/startup/LocalOnlyNetwork.cpp
)
target_include_directories(update_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/updates
)
# Qt6::Network for the download and the test server, Qt6::Gui for
# QDesktopServices and the QGuiApplication of a QML Text, Qt6::Qml for the
# QML_ELEMENT macro in the controller header and the QML engine.
target_link_libraries(update_test PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Test)
set_target_properties(update_test PROPERTIES WIN32_EXECUTABLE OFF)
add_test(NAME update_test COMMAND update_test)
set_tests_properties(update_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# calc_test
#   The calculations behind the texts and charts of the pages: the Projects page
#   (#41), the money flow, the rolling average and the figures of the Cash Flow page
#   (#42, #56, #210), the units, costs, values and performance of the investment
#   assets (InvestmentCalc), the allocation and the effect of the euro
#   (Allocation), the money format
#   (#48), the whole cents of Money (#33) and the internal transfers that
#   TransferMatcher finds (#207), and the regular operations (RegularCalc). No database. It compiles the page
#   controllers that it tests.

qt_add_executable(calc_test
    calc_test.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/Formatter.h
    ${CMAKE_SOURCE_DIR}/src/utils/Money.h
    ${CMAKE_SOURCE_DIR}/src/controllers/projects/ProjectsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/projects/ProjectsController.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/CashFlowCalc.h
    ${CMAKE_SOURCE_DIR}/src/calc/CashFlowCalc.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/SavingsCalc.h
    ${CMAKE_SOURCE_DIR}/src/calc/SavingsCalc.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/InvestmentCalc.h
    ${CMAKE_SOURCE_DIR}/src/calc/InvestmentCalc.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/InvestorProfile.h
    ${CMAKE_SOURCE_DIR}/src/calc/InvestorProfile.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/YearGains.h
    ${CMAKE_SOURCE_DIR}/src/calc/YearGains.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/Retrospective.h
    ${CMAKE_SOURCE_DIR}/src/calc/Retrospective.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/Forecast.h
    ${CMAKE_SOURCE_DIR}/src/calc/Forecast.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/Allocation.h
    ${CMAKE_SOURCE_DIR}/src/calc/Allocation.cpp
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.h
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.cpp
    ${CMAKE_SOURCE_DIR}/src/models/AssetProfile.h
    ${CMAKE_SOURCE_DIR}/src/models/Investment.h
    ${CMAKE_SOURCE_DIR}/src/models/Transaction.h
    ${CMAKE_SOURCE_DIR}/src/models/RegularOperation.h
    ${CMAKE_SOURCE_DIR}/src/predict/LabelNormalizer.h
    ${CMAKE_SOURCE_DIR}/src/predict/LabelNormalizer.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/RegularCalc.h
    ${CMAKE_SOURCE_DIR}/src/calc/RegularCalc.cpp
    ${CMAKE_SOURCE_DIR}/src/models/Transfer.h
    ${CMAKE_SOURCE_DIR}/src/calc/TransferMatcher.h
    ${CMAKE_SOURCE_DIR}/src/calc/TransferMatcher.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/RoundUps.h
    ${CMAKE_SOURCE_DIR}/src/calc/RoundUps.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/NetWorthCalc.h
    ${CMAKE_SOURCE_DIR}/src/calc/NetWorthCalc.cpp
    ${CMAKE_SOURCE_DIR}/src/models/Account.h
)
target_include_directories(calc_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/projects
)
# Qt6::Qml for the QML_ELEMENT macros in the controller headers.
target_link_libraries(calc_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
set_target_properties(calc_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME calc_test COMMAND calc_test)
set_tests_properties(calc_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# market_test
#   The market explorer with no network: the addresses of Yahoo Finance and
#   the pages that the app opens, the answers saved in tests/data/market/
#   (search, screener, spark, chart), and the figures of a price history
#   (MarketStats).

qt_add_executable(market_test
    market_test.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketStats.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketStats.cpp
    ${CMAKE_SOURCE_DIR}/src/market/YahooFinance.h
    ${CMAKE_SOURCE_DIR}/src/market/YahooFinance.cpp
)
target_include_directories(market_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(market_test PRIVATE Qt6::Core Qt6::Test)
set_target_properties(market_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME market_test COMMAND market_test)
set_tests_properties(market_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# asset_link_test
#   The online link of an investment asset: AssetLinkController (search,
#   choice, link, removal, online prices of a date), CurrencyConversion,
#   EuroRateController, EuroHistoryController, OnlineHistoryController,
#   AssetProfileController, AllocationController, RetrospectiveController and
#   ForecastController, with a source of the test in place of Yahoo
#   Finance (the test defines Market::provider()), the database, and the rows
#   of InvestmentsController. No network.

qt_add_executable(asset_link_test
    asset_link_test.cpp
    ${FD_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentsController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/InvestmentsController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetLinkController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetLinkController.cpp
    ${CMAKE_SOURCE_DIR}/src/calc/Allocation.h
    ${CMAKE_SOURCE_DIR}/src/calc/Allocation.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AllocationController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AllocationController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetProfileController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetProfileController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetProfileText.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/AssetProfileText.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/OnlineHistoryController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/OnlineHistoryController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/RetrospectiveController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/RetrospectiveController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/ForecastController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/ForecastController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/market/EuroRateController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/market/EuroRateController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/TradeAmountController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/investments/TradeAmountController.cpp
    ${CMAKE_SOURCE_DIR}/src/controllers/market/EuroHistoryController.h
    ${CMAKE_SOURCE_DIR}/src/controllers/market/EuroHistoryController.cpp
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.h
    ${CMAKE_SOURCE_DIR}/src/market/CurrencyConversion.cpp
    ${CMAKE_SOURCE_DIR}/src/market/SavedRates.h
    ${CMAKE_SOURCE_DIR}/src/market/SavedRates.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketDataProvider.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketTypes.cpp
    ${CMAKE_SOURCE_DIR}/src/market/MarketFormat.h
    ${CMAKE_SOURCE_DIR}/src/market/MarketFormat.cpp
)
target_include_directories(asset_link_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/controllers/investments
    ${CMAKE_SOURCE_DIR}/src/controllers/market
)
# Qt6::Qml for the QML_ELEMENT macros in the controller headers; Qt6::Gui for
# QDesktopServices.
target_link_libraries(asset_link_test PRIVATE Qt6::Core Qt6::Gui Qt6::Sql Qt6::Qml Qt6::Test)
set_target_properties(asset_link_test PROPERTIES WIN32_EXECUTABLE OFF)

add_test(NAME asset_link_test COMMAND asset_link_test)
set_tests_properties(asset_link_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

# qml_test
#   The QML tests of tests/qml (Qt Quick Test): TableScrollView lets a vertical
#   wheel over a wide table scroll the page; AddOptionComboBox and
#   ColorComboBox have a last row "＋ New…" (#237); the Dock shows its icons
#   only when its labels do not fit, and SectionTabs opens the clicked page
#   and puts the tabs that do not fit in its "⋯" menu (Orbite, v0.3.3); DateField opens its calendar on the month
#   of the field, writes the clicked day and keeps the calendar inside the
#   window; FormDialog and ConfirmDialog stay inside a small window; the two
#   palettes of Theme have enough contrast; PageHeader puts its buttons under
#   the title and KpiCard keeps its value inside a narrow page; the "i" of
#   InfoTip opens its tool tip inside the window (v0.3.3).
#
#   A test imports the components with `import FinanceDashboard`: a copy of
#   qml/components/*.qml in the build folder (qml_modules/FinanceDashboard),
#   with a qmldir that declares Theme as a singleton. An import by path (as
#   tst_tablescrollview.qml does) does not read `pragma Singleton`, so in such
#   an import `Theme.<colour>` is undefined. The copy has no C++ type of the
#   app: test only the components that do not use a controller.
#   configure_file() copies again a component that changed; CONFIGURE_DEPENDS
#   runs CMake again when a component is added or removed.
#   QT_QUICK_CONTROLS_STYLE=Basic: the style of the app (main.cpp).

find_package(Qt6 REQUIRED COMPONENTS QuickTest)

qt_add_executable(qml_test qml_test_main.cpp
    # The C++ half of TextSelectionLayer.qml, registered by qml_test_main.cpp.
    ${CMAKE_SOURCE_DIR}/src/controllers/ui/TextPicker.h
    ${CMAKE_SOURCE_DIR}/src/controllers/ui/TextPicker.cpp
)
target_include_directories(qml_test PRIVATE ${CMAKE_SOURCE_DIR}/src/controllers/ui)
target_link_libraries(qml_test PRIVATE Qt6::QuickTest Qt6::Quick)
set_target_properties(qml_test PROPERTIES WIN32_EXECUTABLE OFF)

set(FD_TEST_QML_MODULES "${CMAKE_CURRENT_BINARY_DIR}/qml_modules")
set(fd_test_module_dir "${FD_TEST_QML_MODULES}/FinanceDashboard")
file(GLOB fd_test_components CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/qml/components/*.qml")
set(fd_test_qmldir "module FinanceDashboard\n")
foreach(component IN LISTS fd_test_components)
    get_filename_component(type_name "${component}" NAME_WE)
    configure_file("${component}" "${fd_test_module_dir}/${type_name}.qml" COPYONLY)
    if(type_name STREQUAL "Theme" OR type_name STREQUAL "ChartFill" OR type_name STREQUAL "HistoryTotals")
        string(APPEND fd_test_qmldir "singleton ${type_name} 1.0 ${type_name}.qml\n")
    else()
        string(APPEND fd_test_qmldir "${type_name} 1.0 ${type_name}.qml\n")
    endif()
endforeach()
file(WRITE "${fd_test_module_dir}/qmldir" "${fd_test_qmldir}")

add_test(NAME qml_test
    COMMAND qml_test -input ${CMAKE_CURRENT_SOURCE_DIR}/qml -import ${FD_TEST_QML_MODULES})
set_tests_properties(qml_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic"
)

# Every test target, so that CI and a local build need one target name:
#   cmake --build build --target fd_tests
add_custom_target(fd_tests DEPENDS predictor_selftest import_save_test db_migration_test db_write_test db_copy_test sync_test update_test calc_test market_test asset_link_test qml_test)

# translations_test
#   Every text of the app has a French translation: lupdate reads the sources
#   into a copy of i18n/financedashboard_fr.ts, and the test fails when a
#   message has no translation (a new qsTr()/tr() text that nobody translated).
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
add_test(NAME translations_test
    COMMAND ${CMAKE_COMMAND}
        -DLUPDATE=$<TARGET_FILE:Qt6::lupdate>
        -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
        -DTS=${CMAKE_SOURCE_DIR}/i18n/financedashboard_fr.ts
        -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/translations_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_translations.cmake
)
set_tests_properties(translations_test PROPERTIES TIMEOUT 120)
