# Architecture — Finance Dashboard

> **Audience:** the developers and maintainers of the app, human or Claude.
> This file is the whole architecture document. There is no `docs/` folder (decision of
> 2026-10-17, #102). The class comments in the code give the detail.
> Update this file when the structure or a rule changes. Log the change in `version.json`
> (`python tools/version.py add <Section> "<text>"`).

## Project identity

| Field | Value |
|---|---|
| Name | FinanceDashboard |
| App identities | Prod ("Finance Dashboard") and Test ("Finance Dashboard Test", `-DFD_APP_IDENTITY=test`). See `CMakeLists.txt` § App identity (#130). |
| Version | In `version.json`. The changelog is `version.md`. |
| Language | C++17 |
| UI framework | Qt Quick / QML and Qt Graphs |
| Qt version | 6.10 or later (`qt_standard_project_setup(REQUIRES 6.10)`) |
| Build system | CMake 3.21+ (`qt_add_qml_module`, `qt_generate_deploy_qml_app_script`). Optional Docker build: `README.md` § Building with Docker. |
| Database | SQLite through Qt6::Sql |
| Platforms | Windows and Linux. CI builds and packages both. |
| Chart reference | [QtGraphsExamples](https://github.com/nicolas-goyon/QtGraphsExamples) |

The Test app has its own data folder, settings, installer identity, desktop entry, icon and
window title. Its Database Management page can copy the prod database ("Copy my prod
database").

## Directory map

```
qml/Main.qml          The window (top bar, tabs, page, dock), the sections and their pages, and the
                      navigation (currentViewId). The section Cash Flow holds the current accounts,
                      the operations, the regular operations, their categories, the internal
                      transfers and the import.
                      The section Accounts holds the accounts and the
                      lists that classify them. The section Settings holds the app settings.
qml/pages/            One file for each page. Display only.
qml/components/       Shared QML components (ChartCard, ChartTheme, DonutChart, WaterfallChart, PillButton, FormDialog, HoverPoint, …).
qml/components/Theme.qml  Every colour of the QML (a singleton, `Theme.<name>`), dark and light. See
                      § Theme rule.
qml/components/Dock.qml  The navigation (Orbite, v0.3.3): a floating bar at the bottom, one entry
                      for each section and "+" (import a statement). Icons only when the labels do
                      not fit. An entry has a number (`badges`), or a dot when the dock shows icons only.
                      DockMenu.qml: the menu of a section that has `groups` in `Main.qml`
                      (Investments), in place of its tabs. It has one column for each group, or one
                      column in all in a narrow window. The group of a page also shows above its
                      title (`PageHeader.group`). CountBadge.qml: the number in a ring of the dock,
                      its menu and the tabs. SectionTabs.qml: the pages of the current section, as pills under
                      the top bar. The tabs that do not fit go to the menu of a round "⋯" button
                      at the right end (a RowActionsMenu), and the current tab always stays in the
                      row (updateOverflow()). TopBar.qml: the name of the app, the search (Ctrl+K) and
                      dark ↔ light. CommandPalette.qml: Ctrl+K, open a page by its name (or id).
                      Icon.qml: the line icons, drawn from SVG paths (QtQuick.Shapes).
qml/components/AccountFormDialog.qml  The form of an account (add, edit). The accounts page and the
                      import review ("＋ New account…" in the target account list) use it.
                      openForNew(name, kind) sets the kind first: Main.qml opens it so for the
                      "+ … account" buttons of Cash Flow, Savings and the Investments Overview.
                      A new account gets the type and the category that the accounts of its kind
                      use most (suggestFor()). The user can change them. These pages read their
                      data again on AccountController.accountsChanged, so the new account shows.
qml/components/SelectBox.qml  The drop-down list of the app: a ComboBox in the colours of Theme (see
                      § Drop-down lists). Chevron.qml is its arrow.
qml/components/ActionMenu.qml  A menu of MenuAction items: a right click (`popup()`), or RowActionsMenu
qml/components/RowActionsMenu.qml  The "⋯" button of a list of actions in a menu, at the end of a table row
                      or of the tabs (SectionTabs). MenuAction.qml is one entry of the menu.
qml/components/SectionCard.qml  A card with a title, as high as its content (ChartCard has a fixed height).
                      NoteBox.qml: a text on a green, red or grey background. MonthField.qml: a
                      month and a year. Project*.qml and PartsBar.qml: the parts of the Projects pages.
qml/components/MoneyAxisLabel.qml  The label of a ValueAxis of amounts: "12 k", "1,2 M".
qml/components/AddOptionComboBox.qml  A SelectBox with a last row "＋ New…" (see § Drop-down lists).
                      AddOptionPopup.qml is its popup; ColorComboBox uses it too.
                      NewOptionDialog.qml is the dialog of the row (a name, and a colour).
qml/components/DateField.qml  A form row for a date: a "yyyy-MM-dd" field that stays editable, and a
                      button that opens a month calendar (MonthGrid, DayOfWeekRow). The calendar
                      keeps inside the window (Popup.margins). The dialogs of the Investments page
                      use it.
qml/components/TableScrollView.qml  The ScrollView of a wide table in a page: a vertical wheel
                      scrolls the page, a sideways wheel scrolls the table.
qml/components/DataTable.qml  A read-only table of rows (a list of maps) in a TableScrollView: a
                      header (a click sorts, when the column has a sort key), its lines (TableRow),
                      a colour by sign. The Investments sub-pages and the market explorer use it.
qml/components/TableRow.qml  The background of a line of a table: odd lines on Theme.mantle
                      (`striped: false` for a table with rules), and under the cursor
                      Theme.rowHover with an accent bar on the left edge. Every table of the
                      pages uses it for its lines, and the Categories page for its categories
                      and subcategories.
qml/components/PeriodStepper.qml  "‹ period ›" in one pill, with round arrows that have no box
                      (the month of Cash Flow). An arrow that cannot move is faint and sends
                      nothing.
qml/components/ChipGroup.qml  A row of chips, one of them chosen (a period, a kind of asset, a
                      filter with a few values). KpiGrid.qml is a grid of KpiCard. InputField.qml
                      is the TextField of FormRow without its label.
qml/components/DatabaseSyncCard.qml  The export and the import of a sync file (see § Sync between two
                      computers).
qml/components/TransactionTable.qml  The saved operations of one or more accounts, with filters and
                      the form that changes a row. "All operations" and the tab of a current
                      account use it. `chartShown` puts the chart of the months above the table.
qml/components/HistoryBarChart.qml, HistoryTotals.qml  The bars of the history of a table, and the
                      totals of each month of its rows (see § Chart style).
qml/components/SavingsOperationDialog.qml, SavingsValuationDialog.qml  The forms of an operation and of
                      a valuation of a savings account (SavingsAccountPage).
qml/components/SavingsTermsDialog.qml  The rate (with its history) and the ceiling of a savings account.
qml/components/PaidInChart.qml  The value of an account over time against the money paid in, with its
                      valuations as diamonds and its periods. CategoryDonutCard.qml: a DonutChart of
                      categories, where a click on one shows its subcategories.
qml/components/InfoTip.qml, InfoLabel.qml  The "i" that explains a figure, and the name of a figure
                      with its "i" (see § Explanations of the figures).
qml/components/TextSelectionLayer.qml  Makes every text of the window selectable (see § Text selection
                      and copy).
qml/components/AssetLinkDialog.qml  Links an investment asset to an online asset (see
                      § Investment assets).
src/controllers/      One subfolder for each domain. One controller class for each page.
src/controllers/ui/   QML singletons with no page: Fonts (the fixed-pitch font), Language and Appearance
                      (the language and the theme of the Settings page). TextPicker is a plain QML
                      type: it finds the text under the pointer for TextSelectionLayer.
src/db/               Database (connection, transactions, upgrades) and tables/ (one class per table).
src/models/           Plain data structs (Account, Transaction, Category, InvestmentAsset, …).
src/import/           Statement templates (ImportTemplate, SumeriaCcpCsvExtractionTemplate).
src/predict/          Category prediction (CategoryPredictor, LabelNormalizer).
src/calc/             Calculations with no database and no Qt Quick (TransferMatcher, RoundUps, RegularCalc,
                      NetWorthCalc, CashFlowCalc, SavingsCalc, InvestmentCalc, InvestorProfile,
                      YearGains, Retrospective,
                      Allocation, Forecast, and for a project ProjectScript, ProjectSheet, ProjectSavings,
                      LoanCalc).
                      calc_test checks them.
src/update/           Release list, versions and SHA256SUMS parsing, with no network.
src/market/           The market data of "Explore the markets" (see § Market data): the types, the
                      figures of a price history (MarketStats), the addresses and answers of Yahoo
                      Finance with no network (YahooFinance), the source interface
                      (MarketDataProvider) and its network implementation (YahooFinanceProvider),
                      the conversion between currencies (CurrencyConversion),
                      the watchlist (QSettings). market_test checks the parts with no network.
                      asset_link_test checks the link of an investment asset, the conversion and the
                      euro rate and its history with a test source.
src/sync/             The encrypted file of "Sync two computers" (SyncFile), with no database and no UI.
src/third_party/      Code of other projects, not changed, each with its licence and its source
                      (monocypher: the encryption of SyncFile).
src/startup/          Start-up checks (StartupChecks) and the QML network block (LocalOnlyNetwork).
src/utils/            Money, AccountHashing and other helpers.
tests/                The CTest suites. tests/CMakeLists.txt has one comment for each test.
tests/qml/            The QML tests (Qt Quick Test, run by qml_test). A test imports the components
                      with `import FinanceDashboard`: a copy of qml/components with Theme as a
                      singleton (tests/CMakeLists.txt), with no C++ type of the app.
assets/fonts/          The fonts that the app carries in its resources (Caladea, the serif of the light
                      theme), each with its licence.
i18n/                 The translations (financedashboard_fr.ts). See § Text and language rule.
tools/                version.py, release_flow.py, Docker wrappers, requirement checks, analyzers.
tools/ui-snapshots/   Screenshots of every page at several window sizes, on Xvfb (run.sh, snap.py,
                      seed.py). snap.py opens each page with the command palette (Ctrl+K, the
                      id of the page, Enter): add a new page to PAGES there.
launcher/             The start-up launcher (Windows exe, Linux script): FinanceDashboard[.exe] at the
                      root of every package. It checks app/requirements.txt, then starts
                      app/FinanceDashboardApp[.exe].
packaging/            Icon, Linux metadata, Windows setup, AppImage and .deb scripts.
docker/               The Docker build image and its scripts.
```

## Design rule

Put the UI in QML. Put the algorithms, the analytics and the data access in C++.

- Each page has one C++ controller class (`QML_ELEMENT`) in `src/controllers/<domain>/`.
- The controller contains all the logic.
- The `.qml` file only shows the data that the controller gives to it.
- Take every colour from `Theme` (`qml/components/Theme.qml`). Do not write a hex colour in a
  page or a component. Add a new colour to `Theme.qml` first.
- Use `QML_SINGLETON` only for data that many pages share (example: `CategoryController`,
  `AccountController`).

Do long work in a worker thread, not in the GUI thread. The example is the category prediction
of an import (`SnapshotImportController`, `QtConcurrent::run`, #52):

1. The `Database` connection works only in the thread that made it (the GUI thread). So the
   controller reads the database first and gives copies to the worker.
2. The result comes back to the GUI thread through a `QFutureWatcher`.
3. A new job cancels the older job (`QPromise::isCanceled()`). The worker checks it after the
   training and between two rows. So quick clicks do not make a queue of jobs.
4. Before the rows get the result, the controller emits `predictionsAboutToBeApplied()`. The
   page then gives the text of a focused NAME field to `setRowName()`. This is necessary because
   the new rows replace the field.

### Buttons and dialogs

A button of a component (`PillButton`, `GhostButton`, a chip, a tab…) takes its click with a
`TapHandler` that has `gesturePolicy: TapHandler.ReleaseWithinBounds`. This policy takes the
press for the button alone. With the default policy, a click on a button of a dialog also went
to a `TapHandler` of the page under the dialog (Cancel over a line opened the page of the line).
`tests/qml/tst_modalclicks.qml` checks the clicks, the hover and the wheel over a dialog. A
`TapHandler` of a page (a click on a whole row) keeps the default policy: a button in the row
then takes its own click, and the row does not open.

### Text selection and copy

The user can select and copy every text of the app, in the pages and in the dialogs. A QML `Text`
has no selection, so `Main.qml` and `StartupErrorWindow.qml` have one `TextSelectionLayer` over the
window. A page has nothing to do: use a plain `Text`.

- A drag selects a part of one text. A double click selects a word or a whole amount, and a triple
  click selects the whole text. Ctrl+C copies the selection. A right click opens "Copy", which
  copies the selection, or the whole text (also the part that "…" hides).
- During a selection, a read-only `TextEdit` with transparent letters is over the `Text`. A new
  text, or a click, ends the selection. The selection stays in one text.
- `TextPicker` (`src/controllers/ui/TextPicker.h`) gives the text under the pointer. It filters the
  events of the application, because it must know the text before the pointer handlers get the press.
- The texts of a click area (a `TapHandler`, a `MouseArea`, a button or a drop-down list) are not selectable, so a
  small move during a click stays a click. A click area that shows data sets
  `property bool selectableText: true`: a click still does its action, and a drag selects.
  `TableRow` has it.
- The `HoverHandler` of the layer is on the root item of the window. Qt gives the hover to the item
  on top and to its ancestors only, so a `HoverHandler` on an item over the window takes the hover
  from every page (row highlight, tooltips of the charts), also when it is not `blocking`.
- While a popup is open, only its own texts are selectable: a press outside must close a menu.
- The copy has plain spaces and a plain "-", not the no-break spaces and the minus sign of the
  screen.
- `tests/qml/tst_textselection.qml` checks it.

### Drop-down lists

Every drop-down list is a `SelectBox` (`qml/components/SelectBox.qml`), not a plain `ComboBox`:
a plain ComboBox of the Basic style kept its grey look in the dark and in the light theme.
`SelectBox` draws its box, its arrow, its rows and its popup (`AddOptionPopup`) with the colours
of Theme. Its rows show `textAt(index)`, so every kind of model works.

A list of things that are simple to make (a name, and sometimes a colour) has a last row
"＋ New…" (#237): use `AddOptionComboBox`, or `ColorComboBox` with `addText`.

- The row is the `footer` of the ListView of the popup (`AddOptionPopup.qml`), not an item of the
  model. So the model, `count` and `currentIndex` do not change, and a click on the row does not
  emit `activated`. The list also opens when the model is empty.
- A click closes the list and emits `addRequested()`. The page opens `NewOptionDialog` (or the
  account form for an account), calls the controller to add the item, then selects it. The
  controllers refuse a name that is already in the list (case-insensitive): the page then
  selects that item.
- The asset category of the forms of an asset (Investments page) has the row too.
- These lists have the row: the account type and the account category (account form); the
  category and the subcategory (each row of the import review, and the edit dialog of a
  transaction); the target account (import review, it opens the account form).
- Keep a plain `SelectBox` for a fixed list (account kind, currency, language, update channel,
  import template, month) and for a list that selects an existing item to show or change (the account selectors
  of the Transactions, Account Details and Database Management pages).

## Add a page

1. Make `src/controllers/<domain>/XxxController.h` and `.cpp` (`QML_ELEMENT`).
2. For a new domain, make a new subfolder. Add it to `target_include_directories` in
   `CMakeLists.txt`.
3. The controller gives its data as `Q_PROPERTY` values or `Q_INVOKABLE` functions. QML does not
   calculate.
4. Make `qml/pages/XxxPage.qml`. Use the shared components of `qml/components/`. Do not make a
   new button or badge when a component exists.
5. Add the controller files to `SOURCES` and the page to `QML_FILES` of `qt_add_qml_module` in
   `CMakeLists.txt`.
6. Add the page to the navigation in `qml/Main.qml`:
   - Add `{ id, label }` to the `views` of its section in `sections` (a tab of that section,
     and an entry of Ctrl+K). In Investments, also give the `group` of its column in the
     menu of the dock. A new section also gets an `icon` (a name of `Icon.qml`) and an
     entry in the dock.
   - A page that stays loaded: add its id to `stackViewIds` and the page to the `StackLayout`
     at the same position. A page loaded when it is shown: add its id to `overlayViewIds`,
     and a `Loader` and a `Component`, as the other overlay pages do.
   - A page that another page opens, with no tab (the page of an investment line): give its
     view `hidden: true`. It stays in its section (the dock), but not in the tabs or Ctrl+K.
7. Add a changelog entry (`python tools/version.py add <Section> "<text>"`).

## Data rule

### Privacy

The privacy rule (maintainer, 2026-10-29): a person with full access to the machine, the
database, the files and the logs must see nothing more than the user sees in the UI.

- Do not store a bank identifier: IBAN, BIC, account number, card number (also partial),
  bank reference, mandate id (RUM), creditor id (ICS), client code, holder name.
- Do not store a bank identifier in an encrypted form either. Do not store a value that gives
  an identifier back (for example, a hash that a person can reverse by brute force).
- An import template returns clean rows. It passes the name and the description of each row
  through `StatementSanitizer` (`src/import/StatementSanitizer.h`) before it returns them.
- A new template must call `StatementSanitizer`. Add a test with a fictitious statement that
  holds every kind of identifier (example: `bankIdentifiersAreNeverStored` in
  `tests/import_save_test.cpp`).
- The bank reference of a row stays in memory (`bankReference`). The database stores only the
  fingerprint (a SHA-256) that is made from it.
- A row without a bank reference gets its fingerprint from the clean description, not the raw
  one. A short value (4 card digits) in a hash can be found by brute force.
- An automatic balance checkpoint has no file name in its note (the name of a statement file
  can hold an IBAN).
- Schema step 7 (#204) cleans a database of before v0.3.0, and its copy: the names and
  descriptions, the fingerprints of rows without a reference, the notes, the category rules
  with an identifier, the account hashes. The connection has `secure_delete` on, and a
  `VACUUM` follows, so the old values are not in the free pages of the file.
- Merchant and counterparty names stay (maintainer decision of 2026-11-04).
- The app must work the same with fictitious test data and with real data.
- The application log (stderr) gives counts, ids and steps. It does not give a description, a
  name, a label, a rule pattern, an account name, a bank reference, an amount or a date of a
  row (#205). `db_migration_test` and `bankIdentifiersAreNeverStored` capture the log and check
  it.

### Transactions and writes

- Put writes that belong together in one SQL transaction, in one `Database` method.
- Example: `Database::saveImport()` writes the rows of a statement, the account link and the
  balance checkpoints. If one write fails, the method writes nothing.
- Start a new transaction with `Database::inTransaction()`. It checks `BEGIN` and `COMMIT`.
- The upgrade, `saveImport()` and `resetAll()` check `BEGIN` and `COMMIT` in their own code.
- Check every result.
- A table class that cannot prepare its statement logs the SQLite error
  (`Sql::logPrepareError()`, `src/db/tables/SqlPrepare.h`). Then it returns its failure value.

### Text columns

- Qt binds a null `QString` as SQL `NULL`. The `DEFAULT` of a column does not apply to an
  explicit `NULL`.
- Bind the text of an optional column (`TEXT NOT NULL DEFAULT ''`) through `Sql::text()`
  (`src/db/tables/SqlText.h`). It writes `''`.
- Do not change a required value (a name, a currency, an account hash, a date) to make it valid.
- The `Database` method refuses an empty required value before any write. It puts a message in
  `lastError()` (`tests/db_write_test.cpp`).

### Names stored as text

- Transactions and category rules keep the category and subcategory names as text, not as ids.
- Accounts keep their type and category names as text, not as ids.
- Investment assets keep the name of their asset category as text
  (`investment_assets.category`).
- So a rename also changes those rows, in the same SQL transaction. The methods are
  `Database::renameCategory()`, `renameSubcategory()`, `renameAccountType()`,
  `renameAccountCategory()` and `renameAssetCategory()`. `removeAssetCategory()` leaves the
  assets of the category with no category, in the same SQL transaction.
- A subcategory rename changes only the rows of its own category.
- The controllers refuse a rename to a name that exists, in any case, as `add` does.

### Default data

- The controllers write their default data the first time that the app uses a database. The
  default data is the categories, account types, account categories and demo accounts.
- `Database::writeDefaults()` writes the data and a record in the `settings` table, in one SQL
  transaction.
- So an empty table does not mean a first run. If the write fails, nothing stays, and the next
  start tries again.
- "Reset Database" keeps the records. So the default data does not come back, also after a
  restart.
- `Data::defaultCategories()` (`src/models/DefaultCategories.h`) is the one list of the
  default categories: 13 broad categories (income, housing, shopping, subscriptions, savings and
  investments…) and their subcategories. The first run, the mock data and the category resets
  use it.
- The list of before v0.3.3 had 15 categories and more detail. `src/models/CategoryUpgrade.h` maps
  each old default to its new one, in English and in the language of the app. The app never
  applies it alone: the Categories page offers it while the database has an old default
  (`Database::categoryUpgradePlan()`, then `CategoryUpgradeDialog`).
- `Database::upgradeCategories()` replaces the list and moves the transactions and the category
  rules, in one SQL transaction. The names and the colours of the user stay. A transaction of a
  category that the user removed still has its name, so it moves too.
- Keep an old default name in `CategoryUpgrade.cpp` when it leaves the default list. Do not
  change the French translation of a default name: the saved names would not be known any more.
- The names are translated at the time of the write (context `DefaultCategories`). After that
  they are data: a change of language does not rename them.
- The Database Management page has two category resets: "Reset to defaults" and "Remove all"
  (`Database::replaceCategories()`, one SQL transaction). The accounts and the transactions
  stay. A transaction keeps its category when a category of that name is in the new list, and
  its subcategory when that category has it. Else it gets no category. A rule of a removed
  category is deleted.
- A subcategory gets a shade of the colour of its category: the same hue, another HSL
  lightness, from 95 to 215, and no two shades the same.
- `Data::defaultAccountTypes()` and `Data::defaultAccountCategories()`
  (`src/models/DefaultAccounts.h`) are the one list of the default account types (CCP,
  Livret A, LDDS, PEL, Assurance Vie, PEA, CTO, Other; not translated) and account categories
  (Day-to-day, Savings, Investments, Urgent savings; context `DefaultAccountCategories`). The
  first run, the mock data and the account resets use them.
- The same page has the account type and account category resets (#239): "Reset to defaults"
  and "Remove all" for each list (`Database::replaceAccountTypes()` /
  `replaceAccountCategories()`, one SQL transaction each). The accounts store the names as
  text: an account keeps its type (or category) when that name is in the new list, else it gets
  none. The status tells how many accounts changed. The demo accounts of the first run have no
  reset: "Reset to Mock Data" writes them again with everything else.

### Copy of the prod database (Test app)

The Test app replaces its database with a copy of the prod database through
`Database::replaceWithCopyOf()` ("Copy my prod database", #130). The steps:

1. The app opens the prod file read-only and copies it with `VACUUM INTO`. The copy includes the
   WAL of the prod file.
2. The app closes the Test file and keeps it as `finance_dashboard.before-copy-<date>.db`.
3. The copy gets the name of the Test file.
4. `open()` opens the copy as at a start. So it upgrades an older copy.

If the copy does not open, the app keeps it as `finance_dashboard.copy-failed-<date>.db`, and
the Test file comes back. If another connection uses the Test file (the Test app is open two
times), the app does not replace it (`tests/db_copy_test.cpp`). The read-only connection can
leave an empty `-wal` file and a `-shm` file next to the prod file. The prod app removes them
when it closes.

### Sync between two computers

"Sync two computers" (Database Management page, `DatabaseSyncCard.qml`,
`DatabaseSyncController`) exports the database to an encrypted `.fdsync` file, and imports this
file on another computer. The user carries the file. The app sends nothing.

- An import replaces the database. It does not merge: the ids and the names of the two databases
  have no common origin.
- The file (`src/sync/SyncFile.h` has its layout): the key is Argon2id (64 MiB, 3 passes) of the
  password, and XChaCha20-Poly1305 encrypts and authenticates the content. The content is a
  summary (computer, date, counts, digests) and the SQLite file. Without the password, only the
  size is visible.
- Qt has no public cipher. The code is Monocypher, two files in `src/third_party/monocypher/`,
  not changed. `sync_test` checks it against values of two other libraries.
- The password is never stored or logged. The unencrypted copy is in a temporary folder next to
  the database, only during the export or the import.
- `Database::contentDigest()` is a hash of the rows of the user. The settings and the online
  prices (downloaded by the app) are not in it. `Database::recordSync()` adds the digest to the
  history (`sync.history` in the `settings` table) at each export and import. The history travels
  with the data.
- Before the import, the digests tell what it does, without the clocks of the computers. The
  digest of this computer is in the history of the file: the file continues its data, and
  nothing is lost. In the other cases (an older file, changes that the file does not have, a
  first sync), a red text says what is lost.
- The digest leaves out the empty values. So a schema step that only adds columns or tables does
  not change it. After a step that changes rows, the first import can say that this computer has
  other changes when it has none.
- Two versions of the app: a computer with a newer schema imports an older file, and upgrades the
  data. A computer with an older schema refuses a newer file before any change, and asks for an
  update of the app.
- The import uses `Database::replaceWithCopyOf()` (see above): a failure puts the database back,
  and an older schema is upgraded. A newer schema or a newer file format is refused.
- The replaced database stays as `finance_dashboard.before-import-<date>.db`. The app keeps the
  last 5 of them.
- The settings of the computer (language, theme, followed assets) are not in the database, so
  they are not in the file.

### Schema upgrades

- The schema has a version (`PRAGMA user_version`, `Database::kSchemaVersion`).
- `createTable()` is the base schema. Do not change it.
- Write each change after it as one migration step in `Database::upgrade()`, with its own SQL.
- Add a test for each step in `tests/db_migration_test.cpp`.
- Before the app upgrades a database, it saves a copy next to it (`VACUUM INTO`).
- The base tables and every step run in one SQL transaction. So the file is upgraded or
  unchanged.
- The app stops at start-up when a database does not open, with the cause. The causes are: the
  file cannot be read, a newer version saved it, or the upgrade failed. The app closes the
  connection, and `StartupChecks` shows a fatal step.

### Amounts

- An amount is a `double` in the models and a `REAL` in SQLite, in the unit of its account
  (`src/utils/Money.h`, #33).
- The table classes round each amount to the cent before they write it.
- `Database` refuses an amount that is not a number or that is larger than
  `Money::kMaxAmount` (10^13).
- A sum or a comparison that must be exact adds whole cents (`Money::toCents()`, a `qint64`).
  Examples: the reconciliation of an import, a running balance, a total.
- Do not add doubles for these. In a double, 0.10 + 0.20 is not 0.30.

### Account kinds

- Each account has a kind (`accounts.kind`, schema step 12, maintainer decision of
  2026-12-16): `current`, `investment` or `savings` (`Data::AccountKind`,
  `src/models/Account.h`). It is a fixed list in the code: the user cannot rename it or add
  to it.
- The kind decides how the app handles the account:
  - current: imported transactions with categories, category rules, balance checkpoints.
    The user can import the statements in any order. The balances come from the dates of the rows
    and the checkpoints, not from the order of the imports. `checkReconciliation()` compares a
    statement with the record before it and with the record after it.
  - investment: assets, buys and sells, price updates, valuations (§ Investment assets). No
    statement import: `Database::saveImport()` and `SnapshotImportController::save()` refuse
    it, and the import review turns Save off.
  - savings: imports statements as a current account, and has its own page, a tab of Savings
    (§ Net worth): the user adds, changes and removes its operations and valuations by hand.
- The type (CCP, PEA…) and the category (Day-to-day, Savings…) of an account are labels only.
  No code reads their names to decide a behaviour. Use `Data::isInvestment()` and
  `Data::isSavings()`, which read the kind.
- `Database::kindChangeBlocker()` refuses a change of kind when the account has data that the
  new kind does not show: assets for a move out of investment, transactions for a
  move to investment. The account form shows the reason and turns Save off.
- Schema step 12 writes the kind of each existing account once, with the rule of the app before
  the kinds (`Data::guessKindFromNames()`: the category "Investments" or "Savings", in English
  or French, or a type of the default lists). An account with assets is an investment account.
  So no account changes its behaviour with the upgrade.
- The names of the kinds are in the QML (`qsTr`, `AccountFormDialog.qml`,
  `AccountKindBadge.qml`), so that a change of language shows them at once.

### Net worth

- The net worth is a set of accounts: the accounts with `accounts.in_net_worth = 1` (#206). A
  new account is in it. Schema step 8 adds the column, on for every account.
- A move of money between two accounts of the net worth is an internal transfer. It is not
  income and not spending (#207).
- `transactions.transfer_id` (schema step 9): 0 = not decided, -1 (`Data::kNotATransfer`) = the
  user said no, -2 (`Data::kStartingBalance`) = a starting balance, > 0 = a transfer. The two rows
  of a transfer have the id of the debit row. A row without its other side has its own id.
- The other side can be a buy or a sell of an investment account: `asset_operations.transfer_id`
  (schema step 18) then has the id of the transaction. A transfer has one transaction at least.
- `TransferMatcher` (`src/calc/`) suggests the pairs: money that leaves an account of the net worth
  and arrives on another one, 2 days apart or less. The amounts can differ by 1 % between two
  transactions, and by 5 % with a buy or a sell (whole shares leave some cash). The same amount
  wins, then the smaller gap in days. A transfer with one side only can still get its other side.
- The user confirms or refuses each pair on the Internal Transfers page (`TransfersController`), or
  marks one row on the transactions page. A refusal is for the pair only (table
  `transfer_refusals`, `TransferRefusalsTable`): each side can still go with another operation.
- `TransferLinkDialog.qml` proposes the pairs of what the user just added: an operation of a savings
  account, a buy or a sell, the history of an investment account, a statement. The page calls
  `begin()` before the write and `propose()` after it.
- A subcategory can be an internal transfer: `subcategories.is_transfer` (schema step 20,
  `Data::Subcategory::internalTransfer`). By default, Savings and Investments are. The import
  (`Database::saveImport()`) marks the new rows of such a subcategory, each one as its own
  transfer. The forms of an operation tick their box when the user picks it. The rows that are
  already saved do not change when the user changes this setting.
- A starting balance is one credit that stands for the money already in the account when its data
  starts (a savings account with no history). The matcher ignores it. It is not income. It counts
  as money paid in (`SavingsCalc::paidIn()`), but not as added in the period, and
  `NetWorthCalc::startCents()` counts it in the start value.
- A round-up is the rounding of a payment to the next euro, moved to another account
  (`transactions.round_up`, schema step 18, `Data::isRoundUp()`). `RoundUps::find()` (`src/calc/`)
  finds them by the amounts: a debit below 1 that completes a payment of the 3 days around it.
  The review of an import has an option for them (`SnapshotImportController::roundUps`). It is on when
  the account already contains round-ups. The Internal Transfers page keeps them apart, with one
  button to mark them and one to link them all.
- A page that adds income and spending must count only the rows with
  `Data::isIncomeOrSpending()`.
- Money that goes to an account outside the net worth (a joint account, the account of a
  child) is spending.
- `NetWorthCalc` (`src/calc/`) calculates in whole cents, with no database (#208):
  - The value of an account at the end of a day: the latest balance checkpoint on or before the
    day, plus the rows booked after it. With no checkpoint: the balance before the first row,
    plus the rows. `CurrentAccountController` (Account Details) uses this rule too.
  - An edit of the amount or the date of a saved row moves `balance_after` of this row and of the
    later rows, up to the next checkpoint (`balancesAfterChange()`, #256). The balance before the
    first row does not change.
  - A bank statement gives its balance at the start of its first day. When a checkpoint has the
    balance before the first row of its day, the rows of that day count after it.
  - The start value of a change (`startCents()`): the value before the period. When the data of
    the account starts in the period, it is the balance before its first row, or its first
    valuation: that money was already there. "Added this year", "This month" and "Over 12
    months" use it. The yearly summary does not: its "other changes" show that opening balance.
  - On an investment account (`Data::isInvestment()`), a checkpoint is a valuation, from the
    statement of the bank. The UI calls it "Valuation".
  - An account with investment assets is the exception: its value is the value of its assets
    (§ Investment assets). Its checkpoints and rows do not count in its value.
  - The savings of a period: the income minus the spending of the accounts of the net worth,
    without the internal transfers.
  - The change of the net worth = the savings + the gains. The gains are the rest: valuations,
    interest that is not in a row, corrections, a transfer with one side only.
- `NetWorthScope` (`src/controllers/common/`) reads the accounts of the net worth, with their
  rows and checkpoints, in one pass. It gives each account in another currency its `rate`, for all
  dates, from `SavedRates` (`src/market/`): the last euro rate that the Investments pages read,
  kept in the settings of the computer. With no saved rate, the totals leave the account out
  (`counted()`), and `RateNote.qml` names it on the page. It puts each account in a group from its kind
  (§ Account kinds): day-to-day, savings (`Data::isSavings()`), investments
  (`Data::isInvestment()`).
- `CashFlowCalc` (`src/calc/`) gives the figures of the Cash Flow page (#210): income and
  spending of the last 12 months, by category, without the internal transfers. The heat map of
  the page ("Categories month by month") shows the 5 categories with the most spending and
  "Other": each cell against the 12-month average of its category.
- A regular operation is a payment that comes back: a subscription, a bill, a salary, an automatic
  transfer (asked by the maintainer on 2026-12-26). `RegularCalc` (`src/calc/`) finds them in the
  rows of the current accounts:
  - The payments of a series have the same account, the same side, the same merchant key
    (`LabelNormalizer`) and similar amounts (20 % or 1 apart, each against the one before it).
  - The rhythm is 1, 2, 3, 6 or 12 months. A payment can be 6 days early or late each month, 10
    days for 2 to 6 months, and 20 days each year (`slackDays()`): a bank moves the payments due
    on a weekend or on a public holiday.
  - A monthly series needs 3 payments, or 2 with the same amount. A yearly one needs 2, and the
    others need 3.
  - Other payments to the same merchant in the same period refuse the series: the weekly shopping
    is not regular. With a fixed price, only the other payments of that amount count.
  - The round-ups, the starting balances and the credit side of an internal transfer do not count.
  - The app suggests only a series that still runs. It compares the expected date with the last
    row of the account, not with today: the user can import a statement late.
- The answers of the user are in the table `regular_operations` (`RegularOperationsTable`, schema
  step 19), confirmed or `refused`. The table does not link the transactions.
  `RegularCalc::follow()` finds the payments again at each reading, so a new import adds its rows
  with no write. A missing payment does not stop it.
- `RegularOperationsController` backs the page and marks the rows of `TransactionTable`. It guesses
  the kind from the category and from the internal transfers. Its totals leave out the operations
  that stopped and the accounts outside the net worth. A yearly payment counts for one
  twelfth in a month. `Main.qml` shows the number of suggestions on the tab.
- Each current account has a tab of Cash Flow, also when it is outside the net worth. `Main.qml`
  makes the tabs from `AccountController.accounts` (`accountViews()`): the view id is
  `currentAccount_<accounts.id>`. The tab is `CashFlowPage` with an `accountId`, which
  `CashFlowController` uses to count the rows of this account only. It shows the net internal
  transfers of the month apart (`CashFlowCalc::Result::transferCents`), and a `TransactionTable`
  in place of the heat map, the biggest expenses and the money flow.
- The Savings page (#211) shows the accounts of the savings group. `SavingsCalc` gives the
  ceiling of an account (the one of the user, else the legal one of its type), and finds the rows of interest (a credit with
  "interest" or "intérêts" in its category, name or description). A chart has 4 fixed series:
  the 4 accounts with the highest balance. A series with no account has an empty name and is
  hidden.
- The performance of the savings (`SavingsCalc::paidIn()`, `gainCents()`):
  - The money paid in = the balance when the data of the account starts + the deposits − the
    withdrawals. The interest is not in it.
  - The gains = the value − the money paid in: the rows of interest and the gaps of the
    valuations. So a deposit that is missing counts as a gain until the user adds it. The page of the
    account tells it (`SavingsAccountController::gainNote`).
  - The gains of a period = the gains at its end − the gains the day before its start.
  - The return per year is `InvestmentCalc::annualizedReturnPercent()` (as XIRR) on
    `PaidIn::flows()`. It needs 90 days of data.
  - `PaidIn` is in the currency of the account. `SavingsController` converts the results for the
    totals.
- The rate and the ceiling of a savings account (schema step 21, `SavingsTermsDialog.qml`,
  `SavingsAccountController`). They are for each account, so a new kind of account needs no new type:
  - The table `savings_rates` (`SavingsRatesTable`, `Data::SavingsRate`) has a rate and its first day.
    A rate counts until the next one. There is one rate a day. A day after today is a change that
    the bank announced.
  - `accounts.ceiling_cents`: NULL is the legal ceiling of the type, 0 is no ceiling. NULL also keeps
    the digest of the sync the same after the upgrade.
- The forecast of the savings (`calc/SavingsForecast`, `SavingsForecastController`,
  `SavingsForecastPage.qml`, the view `savingsForecast`):
  - It follows the rules of the regulated accounts. The interest counts by fortnight (the 1st and the
    16th), on the money that stays for all of it. The bank pays it on 31 December. No payment goes in
    when the balance is at the ceiling, but the interest can go above it.
  - `pendingInterestCents()` is the interest earned since 1 January that the bank did not pay yet.
    It uses the rate history. The interest booked in January is the one of last year.
  - The payment comes at the end of each month. The usual one is the deposits less the withdrawals of
    the last 12 months, divided by 12. The sliders change one account, and are not saved.
  - "All accounts" adds the accounts of the net worth, each with its own payment and rate.
- The projects (asked by the maintainer on 2026-12-27) are small sheets. A script defines each one
  (asked by the maintainer on 2026-12-28, schema step 24):
  - The script (`calc/ProjectScript`) is the only source of a project: the purchases, the sales, their
    named costs, the loans and the calculations. The engine knows no type of project. Do not add a
    number of purchases or a style to the code: write a script.
  - `ProjectScript::parse()` reads the script and fills `models/Project.h`. The ids of the lines, the
    loans and the events are the line numbers of the script. A `step` is the place of an event in
    `Project::events`, from 1. 0 is the project itself.
  - A page changes one line of the script (`setFormula()`, `addPurchase()`…). The other lines and the
    comments stay as the user wrote them. Then the script is read again.
  - Each keyword has an English and a French name, and both always work. `guide()` explains them. Do
    not add a keyword in one language only.
  - `fixDates()` replaces "in 9 months" by a fixed month when the project is saved.
  - A problem in the script does not refuse it (`Project::problems`, with the line). The other lines
    still give their results.
  - The script has no account and no balance. So the user can give it to another person. The accounts
    and the income are apart: the tables are `projects` (the script and the income) and
    `project_accounts`. The removal of an account also removes it from the projects.
  - `ProjectTemplates` has the scripts of the examples, in English and in French: generic, a car, a
    house, two flats, a house and a car. After the creation, an example changes nothing.
  - `ProjectUpgrade` (`src/db/`) makes the scripts of the projects of the steps 22 and 23. The figures
    stay the same. The step changes rows, so it adds the new digest to the sync history.
  - `ProjectScriptEditor.qml` is the editor. `ProjectScriptChecker` gives its problems and its
    preview, and `ProjectScriptColors` its colours. The copy button copies the text only.
  - `ProjectScriptPanel.qml` is the panel beside the editor (asked by the maintainer on 2026-12-29).
    `ProjectLibrary` has its entries, by category, in English and in French. Each one has a type, an
    explanation and the text to insert. The part between `{` and `}` is selected after a click. Add an
    entry there for each new word of the script: `db_write_test` tries all of them in a script.
  - `ProjectSheet` (`calc/`) evaluates the formulas, and keeps each result until something changes.
    `[Line]` is a line, `[Loan 1.payment]` a field of a loan, `[#Total costs]` a figure of the app and
    `[@Account]` a balance. The English and the French names of the figures, the fields and the
    functions are always accepted, so a project works after a change of language. A name has no
    difference for case and accents. A name looks in its own purchase first, and
    `[Flat 1.price]` is a line of another one. The result of a line is a number or a message (`Value::error`),
    for example for a formula that uses itself. Do not add a function in one language only.
  - `projects.income_cents` (schema step 23) is the monthly income that the user types at the top of a
    project, because it can change before the purchase. NULL is the income of the app (the average of
    the full months). `[#Monthly income]` uses it (`ProjectCase::monthlyIncome()`).
  - `[#…]` figures come from `ProjectContext` (the accounts, the income and the spending of the full
    months). `ProjectCase` puts a project and this context together.
  - The purchases follow their dates. Each one uses the savings that the ones before it left, and the
    money of the sales. A sale pays back the rest of the loans of its purchase.
  - A loan with no amount is automatic: what the savings do not pay. It can be 0 when the savings pay
    for all of it. Then the pages show how much is left (asked by the maintainer on 2026-12-28).
  - `ProjectSavings` gives the savings of each account month after month: its own return a year, and
    its own payment at the end of each month. It is an estimate with one return, not the fortnights of
    `SavingsForecast`. A payment above the ceiling of the account counts without interest. The amount
    "To keep" is not in the savings.
  - `LoanCalc` finds one of four values from the other three: the payment, the duration, the rate or
    the amount. The payment has the insurance (a rate of the amount borrowed). A problem has a code
    (`Problem`), and `ProjectSheet` gives its text.
  - `ProjectsController` has the list, the examples, and the actions of the right-click menu of a card
    (duplicate, rename, remove). `ProjectController` has one open project: it saves
    each change at once, and `undo()` takes back up to 40 changes.
  - `layoutChanged` is for the lists of ids only (a line, a loan or an account added or removed), and
    `changed` is for the values. Do not put a value in a list of ids: the Repeater would make the
    fields again, and the field that the user writes in would lose the focus.
  - `ProjectResources` has the links of the Resources tab (asked by the maintainer on 2026-12-28):
    pages of other sites, by subject and topic. Prefer a public source, and say in the text when it is
    private. The app copies no rate from them, because a rate changes. `openResource()` opens only an
    address of this list. After a check of all the links, change `kCheckedYear` and `kCheckedMonth`.
  - `ProjectField` gives its text when it loses the focus. Escape leaves it and keeps the text
    (asked by the maintainer on 2026-12-27). So a button that changes the lists calls
    `forceActiveFocus()` first.
  - The outlook (asked by the maintainer on 2026-12-28) says what the user has after some years, in
    each `situation` of the script. A situation is the project with some of its purchases, or with
    other assumptions (`ProjectScript::inSituation()`). `ProjectSheet::outlook()` runs its months.
    Each month has the same budget in all of them: the savings of the script plus the other solution.
    What the purchases do not cost is put aside. The other solution is paid while the user has no
    purchase. All situations start and end in the same months (`ProjectSheet::situation()`).
  - The timeline (asked by the maintainer on 2026-12-29) has what a month costs before, during and
    after a purchase. A `ProjectPeriod` is a header of the script, such as "every month before
    "Flat"". It has a flow (cost, income, budget or extra savings), a repeat, and two moments. It is
    under a purchase, under a situation, or under `timeline` for all of them.
  - The month N of an outlook is what the user has N months after today. A period from the month N
    pays from the month N + 1. A purchase of the month N shows in the month N. A purchase that is not
    in the situation never comes.
  - With `budget a month`, or a period that is not under a purchase, the outlook starts today
    (`fromToday()`). Its budget replaces the payments of the accounts, and `compare` is no longer paid.
  - `[outlook.savings]` and `[Rent.savings]` read an outlook in a formula, and `AT()` reads another
    month. A cost cannot use the outlook that it changes: the user sees an error.
  - The pages show one situation of the script (`ProjectController::shownSituation`). It is not saved.
    The purchases of the other situations are there, in a lighter colour.
  - A `graph` or a `bars` part of the script adds a graph to the presentation (`ProjectGraph.qml`). A
    comment above a line or after it is its explanation on the pages (`ProjectLine::note`).
  - With an outlook, `available()` uses these months too, not only the payments of the accounts. So
    the loans are the same in all the tabs. Before the first purchase, the accounts count.
  - The `extra savings` part is money that is on no account. It is there from today, or from a moment
    of the timeline. Under a situation, it is for this one only.
  - The comparison with another solution (a rent) shows when the script has a `compare` part and a
    sale. The time before the resale is the delay of the sale (`ProjectSheet::comparison()`).
- Account Details (Home) has one dashboard for each kind of account (`accounts.kind`).
  `AccountHistoryPage.qml` has the choice of the account and loads the dashboard of its kind:
  - Current account (`CurrentAccountDetails.qml`, `CurrentAccountController`): the balance, the
    income, the expenses and their categories. The internal transfers are not income or expenses:
    they have their own figure.
  - Savings account (`SavingsAccountDetails.qml`, `SavingsAccountController`): the value against
    the money paid in, the gains, the return per year, and what each year added and gained.
  - Investment account with assets (`InvestmentAccountDetails.qml`,
    `InvestmentOverviewController.accountId`): the value from the assets, not from the
    transactions, which an investment account does not have.
  - Investment account with no asset: it has only valuations, so it uses the savings dashboard.
- Each savings account has a tab of Savings, also when it is outside the net worth
  (`SavingsAccountPage.qml`, `SavingsAccountController`). `Main.qml` makes the tabs from
  `AccountController.accounts`: the view id is `savingsAccount_<accounts.id>`.
  - The outline of the tab has the colour of the type of the account (`account_types.color`, schema
    step 25). An empty colour gives the default one of the name (`Data::accountTypeColor()`, in
    `src/models/DefaultAccounts.h`). In QML it is `typeColor` of each account.
  - A right click on the tab opens `AccountTabMenu.qml`: the colour of the type, the name, the order
    (`AccountOrderDialog.qml`) and the removal of the account.
  - The order is `accounts.position`: `Database::loadAccounts()` gives it to every list. NULL (an account that
    the user did not move) goes after the others, by id. The savings accounts share the places that
    they have (`AccountController::reorderAccounts()`), so the other accounts do not move.
  - Its operations are the rows of `transactions`. Its valuations are the balance checkpoints
    (one a day, none after today). The gap of a valuation (`SavingsCalc::expectedCents()`) is
    what no row explains.
  - `Database::addTransaction()`, `changeTransaction()` and `removeTransaction()` write a row
    typed by hand. With no checkpoint, the balance of an account starts from its first row, so
    these methods keep the balance before that row (`keepOpening()`, which can write
    `balance_after`): today's balance then moves by the amount that changed.
    `updateTransaction()` (`TransactionTable`) does not do this.
  - An operation on or before the day of the last valuation does not change today's balance.
    The form tells it.
  - A row typed by hand has an empty `source_template` and a fingerprint `manual-<uuid>`: an
    import never matches it, so a later import of the same operation adds a second row.
- A click on an account card of the Overview (`AccountCard.qml`, from `accountCards`, with
  `accountId` and `group`) emits `accountRequested`. `openAccount()` in Main.qml opens the tab of the account in Cash Flow or
  Savings. An investment account has no tab of its own: My positions opens with the filter on this
  account (`InvestmentsPage.showAccount()`), and its other filters are cleared.
- The yearly summary of the Overview (#212) shows this year (to date) and the 2 years before:
  income, spending, savings, savings rate, gains and other changes, change of the net worth,
  and the spending by category, from 1 January to today, against the same days of last year
  (`NetWorthController::buildYearSummary()`).
- A page on real data reads the database again when it is shown (`onVisibleChanged` →
  `reload()`): the pages stay loaded in the StackLayout. It clears its series before it fills
  them again.

### Investment assets

- An investment account holds assets (shares, ETFs, funds): the table `investment_assets`
  (schema step 11, `InvestmentAssetsTable`). An asset has a free name, and an asset category
  (schema step 13): a name of the list `asset_categories` (`AssetCategoriesTable`), or empty.
  The user manages the list on the "Account types & categories" page. The defaults are ETF,
  Stocks, Crypto and Metals (`Data::defaultAssetCategories()`, context
  `DefaultAssetCategories`), written once with their own record
  (`Database::Defaults::AssetCategories`), so that a database of before gets them too.
- The table `asset_operations` (`AssetOperationsTable`) has the operations of each asset: `buy`,
  `sell` and `price` (the value of one unit on a date). `Data::InvestmentAsset` holds its
  operations, as `Data::Account` holds its tags.
- A quantity has 8 decimals, a unit price 6, fees are in cents. The table class rounds them
  before it writes them. `InvestmentCalc` counts the units in whole 10^-8 units (a `qint64`), so a
  sum of buys and sells is exact.
- `InvestmentCalc` (`src/calc/`) replays the operations in this order: by date, then on one date
  the buys, the sells and the prices. The value of an asset = units held × the latest price on or
  before the date. The price of a buy or a sell counts as a price. A price update of the same date
  wins. The average cost ("PRU") does not change with a sell. Money invested = the buys and their
  fees, minus what the sells gave.
- `Database` refuses a sell of more units than the asset has on its date, and the removal of a
  buy that a later sell needs (`InvestmentCalc::unitsNeverNegative()`). One price a day for an
  asset: a new price of the same date replaces the old one (`setAssetPrices()`, one SQL
  transaction).
- The first buy creates the asset (`addInvestmentAsset()`, one SQL transaction). The removal of
  an asset or an account removes its operations.
- The dividends are not operations: they arrive on another account as a transaction.
- The page of a line (`InvestmentAssetPage.qml`, `AssetDetailController`) opens from the name
  of a line on the My positions tab and from the History tab. It shows
  the value, the gains, the cost of a unit and the return a year of the line, its value against
  the money invested with its buys and sells (a `ScatterSeries` for each), its share of the
  account, of its category and of the portfolio (the investment accounts in its currency), the
  change of its price and its operations. A toggle sets the chart to the price of a unit and the
  cost of a unit held (`unitPrices()`, `averageCosts()`, axis `priceMin` to `priceMax`). The
  markers then show the price of each trade. The third choice, "Price only", takes its points from
  `AssetPriceController`: the price of a unit with nothing of what the user holds. For a linked
  line, it reads the source for the whole period, also before the first buy, in the currency of
  the account. It does not save these prices. With no link or no answer, it shows the prices that
  the app has, and a note says it. The chart has a point on each trade date and on the
  day before, so a marker is on the line. The last 30 prices open in a dialog ("Price history"). The changes (buy, sell, edit, link,
  rename, removal) go through `InvestmentsController`, set to the account of the line
  (`indexOfAccount()`, `indexOfAsset()`). The back arrow returns to the tab that opened it.
- The My positions page (`InvestmentsPage.qml`, `PositionsController`) lists the lines held in
  every investment account, in groups (by account, by category, or none), with filters. In a
  group by account, an account with lines of more than one category has a `subgroup` row for
  each category, the biggest first. The weight
  of a line is its share of the investment accounts in its currency. The 12-month line of a row is a
  `Sparkline` (QtQuick.Shapes, not Qt Graphs: one chart a row would be heavy). Buy, Sell and
  "＋ Line" go through `InvestmentsController`, set to the account of the line.
- The view "Gains of the year" of the My positions tab splits the gain of a year in two parts: the
  units held at the start of the year, and the units bought during it (`YearGains::between()`,
  `src/calc/`, with the same filters as the lines).
  - The units held at the start count at their value on the evening of 31 December. The units bought
    count at what they cost, with the fees.
  - A sell takes the units held at the start first. Its money goes to the part of its units. So the
    two gains add up to the change of `Totals::gainCents()` over the year.
  - In the percent of the total, a buy paid by an earlier sell of the year does not count twice
    (`reinvestedCents`). In the percent of the buys, it counts as a buy.
  - A line sold out during the year is in the table. There is one total for each currency.
  - A warning names the lines whose price at the start is more than 7 days old.
- The Update page (`InvestmentUpdatePage.qml`, `PriceUpdateController`) shows the linked lines and
  their last online price (`OnlineHistoryController` reads and saves them), and the other lines with
  two fields: the price of a unit and the value of the line. `preview()` gives the new value of the
  portfolio, and `save()` writes one price a line on one date (`setAssetPrices()`). The dock and its
  menu show `dueCount` (typed prices older than 7 days) as a badge: `Dock.badges` and
  `DockMenu.badges` in `Main.qml`.
- The euro in dollars is a one-line banner at the top of the Overview (`EuroHistoryController`,
  7 days, 1 month or 3 months, with a `Sparkline`).
- The History page (`InvestmentHistoryPage.qml`) lists every operation of the account
  (`InvestmentsController::accountOperations()`). Its form changes one operation
  (`updateOperation()`, `Database::updateAssetOperation()`): a trade stays a trade, a price stays
  a price, and a sell of more units than held is refused. The page then reads the online prices
  again (`OnlineHistoryController::refresh()`), because a new date can need earlier prices.
  "＋ Operation" adds a buy, a sell or a price. Its form starts with the asset and the kind of
  the filters (`addTrade()` or `setPrices()` with one price).
- The forms of a buy, a sell, a price and a new line share `TradeAmountFields.qml` (date, units,
  price, fees). A button next to the price and the fees sets their currency: the currency of the
  account or one other (the dollar, or the euro for an account in dollars).
  `TradeAmountController` then reads the rate of the date of the operation
  (`requestDayPrice()` of the rate symbol) and converts the amounts. `price()` and `fees()` give
  them in the currency of the account, so the database does not change. With no rate,
  `canSave` is false and the dialog does not save. `totalText` goes to `FormDialog.headerText`,
  at the right of the title.
- "Import the history" (Investments → History, `AssetHistoryImportDialog`) adds many operations in one
  step from a CSV file (maintainer choice: a file in a simple format, no paste field). `AssetHistoryImport`
  (`src/import/`, Qt Core only) reads the text. Each line has a date, an asset, an operation
  (buy, sell or price), a quantity, a unit price, and optional fees and category. A tab, a
  semicolon or a comma separates the columns. A first line with column names (French or English)
  can give another order. `AssetHistoryImport::plan()` compares the rows with the assets of the
  account. It finds the new assets, the rows that the account already has, and the sells of more
  units than the asset has. A second import of the same file adds nothing. The dialog shows this
  preview, and Import stays off while a line has an error. `Database::importAssetOperations()`
  checks the rows again and writes them in one SQL transaction, all or nothing. A row with an
  unknown asset name creates the asset. Its category goes into the list of asset categories when
  the list does not have it.
- The Investments page (`InvestmentsController`) shows one investment account at a time. The
  page gives the numbers as the user types them. `InvestmentsController::parseNumber()` reads
  "," and "." as the decimal separator and ignores the spaces. The numbers that it shows in a
  field have no group separator.
- The Overview page of Investments (`InvestmentOverviewPage.qml`, `InvestmentOverviewController`)
  is the first page of the section, read only. Its scope is all the investment accounts (one
  currency) or one account, and its period is for the chart and the gain of the period. The
  period is 1 week, 1 month or 3 months (`days`), or 6 months to all (`months`). The chart has
  one point a day, up to `kMaxPoints` points (about three years). A longer period takes one point
  every few days. A day with no price keeps the last price before it (`positionAt()`). A short
  period starts the value axis near its lowest value (`valueMin`). The
  chart stacks one area an account (3 at most: the last one then holds the other accounts) under
  the money invested. A layer that is not used follows the last one, in its colour: Qt Graphs 6.10
  keeps the old path of the next line when a line before it becomes empty. Its other mode, "Gain / loss" (`gainMode`), draws `gainValues()`: the value
  minus the money invested at the same points, the units already sold included, so its last point is
  the KPI "Total gain". The fills (green above 0, red below) are two areas between the line and the
  0. The page adds a point where the line crosses the 0. The composition is a treemap that the page computes from `holdings`: a
  click on a box shows the next level (account, category, line), and the path above it goes
  back. The return a year is `annualizedReturnPercent()`: the money-weighted rate (as XIRR) of
  the buys and the sells (`cashFlows()`) and the value of today, found by bisection. It needs
  90 days of history.
- The sub-menu of Investments opens two read-only pages with the same filters: "Portfolio vs
  Deposits" and "Monthly Performance" (overlays of `Main.qml`). Each page has its own
  `InvestmentAnalysisController`, with its filters in `InvestmentFilterBar.qml`: the account,
  the category of the assets and the period. "All accounts" sums the investment accounts, and
  the list shows it only when every account has the same currency. The figures come from
  `InvestmentCalc`, as on the Investments page: the value and the money invested at the end of
  each month, and the performance of each month
  (`performancePercent()`). A month with no money at work has no performance: the figures of
  the period (cumulative, average, best and worst month) leave it out.
- The gain chart of "Portfolio vs Deposits" has two modes: the total gain (a line), and the gain
  of each month (`monthlyGainCents()`, a `WaterfallChart`). The gain of a month leaves its new
  money out. The bars start at 0 before the first month, so the last bar ends at the KPI "Gain
  over the period". The first point of the line is the end of the first month.
- "Portfolio vs Deposits" also shows the money of each month and the investor style
  (`InvestorProfile`, `src/calc/`), for the same filters. A bar is the buys of the month with their
  fees. The average a month is the new money (`newMoneyCents()`: buys minus sells), so a sell that
  pays for a buy adds nothing. A second bar shows what the sells gave, only when the period has a sell. The labels under
  the bars are thinned to the width of the chart (`flowLabelStep`), and the tooltip gives the month
  (`HoverBar.titles`). The style has four words, and the thresholds are in `InvestorProfile.cpp`:
  the size of the buys (the share of the 3 largest), the rhythm (the share of the months with a
  buy, from the first buy of the period), the sells (below)
  and the spread (the share of the largest line today). With fewer than 5 buys, or fewer than 3
  months, the size or the rhythm is "Too early to say". The style describes habits. It does not
  judge them.
- The style of the sells says what becomes of their money, not how often the user sells (asked by
  the maintainer on 2026-12-23). `movedCents()` matches each sell with the buys of the 30 days after
  it, in any line of the account(s), also a line that the category filter hides. The money of a buy
  counts once. From half of the money invested again, the style is "You move your money". Else it
  compares the money taken out with the money of the buys. The app does not know where the money of
  a buy comes from: a usual buy just after a sell counts as moved money.
- "Asset Allocation" (`InvestmentAllocationPage.qml`, `AllocationController`) shows the shares
  of the value today (asked by the maintainer on 2026-12-23). The calculation is `Allocation`
  (`src/calc/`):
  - A line has a type (its asset category), a region, a sector and two currencies. The currency of
    the price comes from the online link, or from the account. The risk currency is the one of the
    companies that the asset holds: an ETF of American stocks with a price in euros has a risk in
    dollars. The region, the sector and the risk currency are keys (`models/AssetProfile.h`,
    schema step 16), and `AssetProfileText` gives their names.
  - "Real diversification" is the inverse of the Herfindahl index: 1 ÷ the sum of the squares of
    the shares. 2.5 lines means: as concentrated as 2.5 lines of the same size.
  - "If the euro moves" keeps the price of the assets in their own currency. For a value V in euros,
    a euro x % higher gives V ÷ (1 + x) − V. A euro x % lower gives V ÷ (1 − x) − V. The effect
    already passed is V × (1 − rate now ÷ rate at the start). It supposes the same units from the
    start. Each currency has its own rate. The calculation leaves out the lines with no
    currency (gold, crypto), with several currencies or not classified, and a note says so. An account in dollars
    does not show this part.
- `AssetProfileDialog.qml` (`AssetProfileController`) fills the region, the sector and the risk
  currency, for every line or for one line (from its page). For a linked asset with an empty value,
  it asks the source for its code and proposes: the region of the market of a stock (`.PA` is
  France), its sector and the currency of its price, and "none" for a metal or a cryptocurrency.
  Yahoo gives the country of a company and the content of an ETF only with a session cookie, which
  the app does not use. So the user chooses the values of an ETF. The app writes nothing before "Save".
- "Look back" (`InvestmentRetrospectivePage.qml`, `RetrospectiveController`) compares the buys and
  the sells with a regular investor and an index (asked by the maintainer on 2026-12-22). The calculation is
  `Retrospective::compare()` (`src/calc/`), with three ways to invest the same money:
  - You: the lines and the dates of the user.
  - The index at your dates: each buy, with its fees, buys the index on the same day, and each sell
    sells the index for the same amount. So the two ways have the same money at work on each day.
    When the index holds less than a sell, it sells all, and the next buys are smaller by the
    missing amount.
  - The regular investor: the same start, then the same new money in equal parts, one part a month.
    For a year, that is the new money of the year ÷ 12. The money that the user takes out for good
    goes out of it too. This is a computed reference, not a statistic.
- The regular investor is the reference of the page (asked by the maintainer on 2026-12-26): somebody
  who invests on the same days as the user is not an average investor. The index at your dates only
  explains the gap ("Where the gap comes from"). The page also shows the market alone
  (`Point::market`).
- New money: a buy takes the money of the earlier sells first. Money moved from a line to another
  counts once in the money invested, in the average age and in the regular investor.
- The user can choose the period (asked by the maintainer on 2026-12-23): the last 1, 2 or 3 years,
  this year, or from a date. The page opens on this year, or on the last 12 months when the year is
  younger than 6 months (`usualPeriod()`). `compare()` then starts on the evening before. The value held on that evening
  (`openingCents`) counts as money invested on that day, for the three ways. The regular investor
  spreads only the new money of the period. Another period sends no request.
- "You, the regular investor and the market over time" (`Point::you`, `regular`, `market`) shows the
  gain for 100 of money put in on each date. The second view is the return a year. The first year has
  no return a year. A button next to the verdict goes to this chart.
- Under the regular investor, the page writes the difference with the user in words
  ("less than you", asked by the maintainer on 2026-12-23). A click opens a dashboard
  (`ReferenceDialog.qml`, asked by the maintainer on 2026-12-25): key figures, the two values over
  time, and the lead of the user by the gain. For the index it also shows the result of each year. For the
  regular investor it shows when the money went in (`regularInvestedCents`). A button opens the list
  of the buys (`indexSteps`, `regularSteps`).
- "Year by year" (`Result::years`) compares each calendar year as a period of its own. The regular
  investor starts the year with the value of the portfolio, then gets the new money of the year in 12
  parts. The app divides the results by the same money (the value at the start and the new money), so
  the gap in points and the gap in money agree. `marketPercent` is the change of the index alone. The gaps in money do not add up to the total gap, because each year starts
  again from the value of the portfolio.
- The verdict does not say "clearly" when the place against the regular investor is fragile
  (`Result::isFragile()`): it is younger than 6 months (`kSteadyLeadDays`), or it comes from one
  line only (`decisiveLine`). The page then gives the reason, and the part of the time that the user
  was on this side (`leadPercent`).
- "You − index" is the effect of the lines, and "index − regular" is the effect of the dates. The
  verdict is the gap of the gain with the regular investor for 100 of money put in, a year
  (`gapPoints`), with limits at 1 and 5 (`verdictOf()`). So "ahead" always means more euros. There is no
  verdict for a chosen period of less than 6 months (`kMinPeriodDays`), or for the whole history when
  the money has an average age of less than 12 months (`kMinAgeDays`). Under 3 years, the page says that the verdict is fragile.
- An index is an accumulating ETF in euros: `EUNL.DE` (MSCI World), `SXR8.DE` (S&P 500) or
  `CACC.PA` (CAC 40). Its price contains its dividends. The app does not know the dividends of the
  user, and the page says so. The controller reads the prices each time the page opens, and
  converts them to the currency of the account. The app does not save them. With no connection,
  the page shows a message and "Try again".
- "Forecast" (`InvestmentForecastPage.qml`, `ForecastController`) shows the money put in and gained
  over a period, then what the portfolio can become with a payment each month (asked by the
  maintainer on 2026-12-23). The calculation is in `src/calc/Forecast.h`. The page saves the goals only.
  - The accounts, the assets and the comparison with the MSCI World come from a
    `RetrospectiveController` that the page owns, over the whole history
    (`setPeriod(kWholePeriod)`: the Look back page itself opens on this year).
  - "Worse" and "better" are no fixed rates. `Forecast::replay()` starts the same plan (the value of
    today and the payments) on each month of the MSCI World since 1985. They are the results at
    10 % and 90 %. `rateFor()` gives the return a year that ends at the same value. The periods
    overlap, and the page says so.
  - "The same" is `Forecast::sameAsNow()`, chosen by the maintainer on 2026-12-23: the median of the
    10-year periods of the index, plus a part of the lead (or the delay) of the user on the index at
    the same dates. The part is the average age of the money divided by 10 years. The past return of
    the user alone would continue a few good months for years.
  - The usual payment is the new money of the last 12 months, divided by 12, to the nearest 25.
  - The forecast ends at the end of a calendar year, so "next year" is a full year.
  - The index is `^990100-USD-STRD`: in dollars, prices only, without dividends. The controller asks
    for its daily prices (`requestDayPrices()`, about 1 MB, one time for each opening of the page) and
    keeps the last one of each month. `requestHistory(Range::Max)` is not usable here: over such a
    long time, Yahoo Finance answers with one price each quarter (seen on 2026-12-23).
  - With no connection, the page still shows the period, with a message and "Try again".
  - The goals are in the table `investment_goals` (`InvestmentGoalsTable`, schema step 17,
    `Data::InvestmentGoal`). There are three kinds: put an amount in each year, have an amount at the
    end of a year, do better than the MSCI World. There is one goal of a kind for a year.
    They are for all the accounts together, so they show with the first choice of the account list only.
    A goal for an amount is "on track" when the settings reach it, and 70 % of the past periods too
    (`kLikelyShare`). `Forecast::paymentFor()` gives the payment that reaches it.
- The range of a `DateTimeAxis` must never be a few milliseconds: Qt Graphs 6.11 divides by zero,
  and the app stops. `RetrospectiveController::maxTimeMs()` keeps at least 7 days.
- An asset can have a link to an asset of the market data source (below): the columns
  `market_symbol`, `market_name` and `market_currency` of `investment_assets` (schema step 14,
  `Data::MarketLink`). An empty code is no link. The link changes neither the name, the category
  nor the operations of the asset.
  - The value of a linked asset follows the online price of each day (asked by the maintainer on
    2026-12-22). `OnlineHistoryController` reads the daily prices of the linked assets of every
    account, from their first operation to today. It converts each price with the last exchange
    rate on or before its day. It does this when the Investments page opens, and after a change
    of the assets.
  - The table `asset_online_prices` (`AssetOnlinePricesTable`, schema step 15) keeps these prices.
    Each reading replaces all the prices of the asset, because a split changes the past prices. A
    failure keeps the saved prices. A new link or no link removes them.
  - `InvestmentCalc::positionAt()` uses the online price first. The price of an operation counts
    only before the first online price, or after the last one. The app never deletes the prices
    that the user entered: they count again when the user removes the link.
  - A buy or a sell can be far from the online price of its day (`InvestmentCalc::farFromOnline()`,
    more than 1.4 times). The link, the date or the units before a split are then wrong. The app
    uses no online price for this asset, and the page shows a warning.
  - "Link" on the row of an asset opens `AssetLinkDialog.qml` (`AssetLinkController`). The
    user searches every kind of asset or one kind, and picks a result. The controller leaves the indices out: they have no unit to
    hold. A search gives no currency, so the controller reads the price history of the picked
    asset for its currency. It saves no link without a currency.
  - "Fill in the online prices" in "Update the values" writes the prices of the linked assets
    in the fields, for the date of the form. The form has only the assets with no saved online
    price. The app saves nothing before the user clicks Save,
    so an online price becomes a normal `price` operation.
  - The price of a date is the last price on that date, or before it when the market was closed
    (at most 10 days, `YahooFinance::kDayPriceSpan`). For today, it is the price of the moment.
  - When the price is not in the currency of the account, the app converts it with the exchange
    rate of the same date (`CurrencyConversion`). All rates are the units of a currency for
    1 EUR, so a conversion between two other currencies uses two rates. Pence and other
    hundredths ("GBp", "ZAc", "ILA") are first divided by 100.
  - With no rate, the app fills in no price. Below the name of the asset, the form shows the
    online price, the rate and the date of the price.
  - The database keeps only the converted price, not the rate. The user enters the buys and the
    sells in the currency of the account.
  - The past prices of Yahoo take the later splits of the asset into account. For a date before
    a split, the user must check the price against the units.
- The line "Euro rate" below the title of the Investments page shows the dollars for 1 euro
  (`EuroRateController`). The app reads this rate when the page opens.
- The card "Euro in dollars" of the Investments overview shows the rate of each day of a period
  (`EuroHistoryController`, `requestDayPrices()` of the rate code). The period is one week, one
  month, three months or the period of the page. The source sends some days before the period:
  `pricesFrom()` removes them. There is no point on a weekend.

### Market data

"Explore the markets" (Investments sub-menu, `MarketExplorerPage.qml`) shows stocks, ETFs,
funds, indices and cryptocurrencies of an outside source, with their price history. The source
is Yahoo Finance (maintainer decision of 2026-12-16): it covers Euronext (Paris, Amsterdam),
XETRA and the US markets, with no key. Its API is not official and can change without notice.

- The controllers (`src/controllers/market/`) know only `Market::MarketDataProvider`
  (`src/market/MarketDataProvider.h`). To change the source, write another implementation and
  return it from `Market::provider()`. Each request returns an id. The answer comes later in a
  signal with the same id, also from the cache. A controller ignores the answers of the
  requests of other pages.
- `YahooFinance` (`src/market/YahooFinance.h`) has the addresses and the parsers of the five
  answers (search, lookup, predefined screener, spark, chart), with no network. An exchange rate is the
  chart of a pair, such as `EURUSD=X`. `tests/market_test.cpp`
  checks them with saved answers (`tests/data/market/`). A field that the source does not give
  is NaN (`Market::kNoValue`), and the page shows "—".
- The lists of a kind of asset: the predefined screeners of Yahoo (mostly US markets, with
  more pages on request), and three lists of the app (European ETFs, large European stocks,
  world indices) in `YahooFinance::knownSymbols()`, whose prices come from spark. The codes and
  the names of these lists come from Yahoo on 2026-12-16.
- A search of Yahoo gives seven results at most, and often puts the US markets first. Thus "AI"
  does not give Air Liquide. For a short code with no market, the app also searches the code of
  Paris (`AI.PA`) and puts it first (`YahooFinance::parisSymbol()`). The app changes the code of a
  broker into the code of Yahoo: "AM-FP" becomes `AM.PA` (`YahooFinance::searchText()`).
- For an ISIN, Yahoo often gives only one market. The app then searches the name of this asset
  and adds the rows with the same name: the other markets (`YahooFinance::addSameName()`).
- Yahoo gives the metals for one troy ounce (31.1034768 g), but brokers sell them by the gram.
  The app has its own codes for one gram, such as `PAXG-USD/g` (`YahooFinance::metals()`). The
  addresses take the code of Yahoo, and the provider divides the prices. Thus the link, the
  history and the conversion need no other change. "Gold", "Or" and "XAU" find these codes.
- Yahoo has no price of gold itself. The app uses PAX Gold, a token for one ounce of gold, and
  also gives the futures. Silver, platinum and palladium have only the futures, whose price can
  be a little above the price of the metal.
- The results of the link dialog show the price in the currency of the account, with the rate of
  today. The price of the source is beside the unit, in its own currency. With no rate, the
  dialog shows only the price of the source. The currency of each result comes from spark.
- A price for one gram or one ounce shows its unit in the link dialog and in "Update the values".
- A search of one kind (`requestSearchOf()`, the link dialog) uses the lookup of Yahoo. It gives
  25 rows of this kind with their prices, but it cuts the names. A normal search of the same text
  then gives the full names of the first rows.
- The filters and the order apply to the rows already read, with no new call. A row that has
  no value for a number filter does not pass that filter.
- The watchlist (the "Followed" list, the star on an asset) is in QSettings
  (`src/market/Watchlist.h`), not in the database: it is a preference, as the theme. It keeps
  the code, the name, the kind, the market and the currency.
- The prices on these pages stay in the currency of the asset. Only "Fill in the online prices"
  converts (§ Investment assets).
- The pages show the texts of the source as plain text (`DataTable` cells, names, errors).
- Every list, kind of asset, search and asset has a link to its page on the source. The
  controllers open only the addresses of the provider (`openSourcePage()`, `openAssetPage()`,
  `openHistoryPage()`), never an address of an answer.
- The page of an asset reads one history for each range: 1 M to 1 Y with daily points, 5 Y with
  weekly points and "Max" with monthly points (`YahooFinance::intervalOf()`), so a chart has at
  most about 260 points with a tool tip each.

### Account tags

- An account tag (`account_hashes`) links the statements of a bank account to an account of
  the app. The import then suggests that account (#203).
- `AccountHashing::compute()` calculates PBKDF2-HMAC-SHA256 of the IBAN (100 000 iterations,
  a fixed salt of the app). The tag is the first byte of the result: 2 hexadecimal characters.
- A tag has 256 values. Many bank accounts have the same tag, so the tag does not identify an
  IBAN. This obeys the privacy rule. The BIC is not in the tag.
- A tag can be on two accounts. A save adds the tag to the account and the other accounts keep
  it (`Database::linkAccountHash()`).
- The import suggests an account only when exactly one account has the tag. Else the user picks
  the account.
- "Forget link" (accounts page) removes the tags of an account.
- Schema step 7 removes the 64-character hashes of before v0.3.0, and the UNIQUE index on the
  hash. At the next import of each account, the user picks the account once.

### Category rules

- The pattern of a category rule (`category_rules`) is a merchant key of
  `Predict::LabelNormalizer::normalize()`, not a raw label.
- When the keys change (a new noise word, another rule for the tokens), add a schema step. The
  step normalizes the stored patterns again, as step 6 does (#40, #55).
- In that step, a rule with only generic words goes. Rules that get one key merge when they give
  one category. They go when they give different categories, because one rule cannot give two.
- The upgrade message gives the counts. The log gives the id of each rule.
- Such a step calls the normalizer of the build that runs it. So `normalize()` of a key must give
  the same key. `tools/predictor_selftest.cpp` checks it.
- The import review makes a rule. The page **Category rules** (`CategoryRulesController`,
  `qml/pages/CategoryRulesPage.qml`) lists the rules, changes their category and removes them
  (#249). The pattern is not editable there: a text typed by hand is not a key of `normalize()`.
- A key has no direction words ("TRANSFER TO", "RECEIVED FROM"). A rule does not look at the
  sign of a row. A rule covers the debits and the credits of a name (decision of 2026-10-22).

### Transaction identity

- The `fingerprint` of a transaction is its identity in the statement of the bank
  (`TransactionsTable::fingerprints()`).
- When the row has a bank reference (`bankReference()`), the fingerprint is the reference and the
  amount. Else it is every field.
- The app does not save again a row that the account already has.
- The rows of a statement go in the table from the oldest to the newest. A template that reads a
  file in the other order reverses its rows (`isNewestFirst()`, from the running balances). The
  balance before the first row of an account depends on this order.
- Calculate the fingerprints on all the rows of a statement, before you filter them. The second
  identical row of a statement has occurrence 2 in its fingerprint.
- The identity supposes one reference for each transaction. The import reports a skipped row
  that has the reference and the amount of a saved row, but another operation date. The report
  links to the issue in `TransactionsTable::kReusedReferenceIssueUrl`.

## Text and language rule

- English is the language of the sources. Write every text that the user can see with
  `qsTr()` (QML), `tr()` (a class with Q_OBJECT) or `QCoreApplication::translate()`.
- Do not translate: logs, SQL, settings keys, data stored in the database, strings that code
  parses or compares. Build a sentence with `%1` and `.arg()`, not with `+` of translated parts.
- `i18n/financedashboard_fr.ts` has the French. `qt_add_translations()` builds it into the app
  (prefix `/i18n`). After you add or change a text, run
  `cmake --build build --target update_translations` and translate the new messages.
  `translations_test` fails when a text has no French translation.
- The `Language` singleton (`src/controllers/ui/Language.h`) keeps the choice of the Settings
  page in QSettings (`ui/language`: `system`, `en`, `fr`). `main()` applies it before the
  database and the QML, so the default data of a new database is in that language.
- A change of language installs the new translator, sets `QLocale::setDefault()`, and calls
  `QQmlEngine::retranslate()`: every `qsTr()` changes at once. A text that a controller makes
  in C++ changes when the page reads its data again (the pages on real data do it when they
  are shown).
- A date that the user sees uses `QLocale().toString(date, format)`, so the month names follow
  the language.

## Explanations of the figures

A figure of a dashboard or of a detail page has a small "i" next to its name (v0.3.3). Its tool
tip has two parts: `info`, the meaning of the figure, and `method`, how the app computes it, in a
few words. For a plain ratio, `method` is the formula.

- `InfoTip` is the "i". `InfoLabel` is a name with its "i". `KpiCard`, `KpiGrid`, `ChartCard` and
  the columns of `DataTable` take `info` and `method`. With no text, there is no "i".
- The texts of a figure that C++ gives are next to the code that computes it:
  `KpiHelp::explained(kpi(...), tr("info"), tr("method"))` (`src/controllers/common/KpiHelp.h`). The
  texts of a figure of QML are in the page.
- A text describes the code, not a general definition. Change it when the calculation changes.
- Do not put an "i" on every line of a table: one on the header of the column is enough.
- `tst_infotip.qml` checks the tool tip.

## Theme rule

- The Settings page has the theme: `dark` (the default), `light` or `system`. The `Appearance`
  singleton (`src/controllers/ui/Appearance.h`) keeps the choice in QSettings (`ui/theme`) and
  gives `Appearance.dark`. With `system`, it follows `QStyleHints::colorScheme()` while the app
  runs, and is dark when the computer does not say.
- `Theme.qml` has two palettes, dark when `Theme.dark` is true and light when it is false
  (since v0.3.3, Catppuccin Mocha and Latte before). Dark is "Orbite" (night blue-black,
  lavender accent with dark ink on it, rounded panels). Light is "Carnet" (paper, black ink
  buttons, a blue for links and lines, a yellow highlight, no card panel but a thin ink rule
  above each section: `flatCards`, `cardRadius`, `sectionRule`). ChartCard and KpiCard follow
  it. The big numbers and the titles take `Theme.displayFamily`: Caladea in light (`Fonts.serif`,
  given by Main.qml to `Theme.serifFamily`), the app font in dark. The app carries Caladea
  (SIL Open Font License 1.1) in its resources: `assets/fonts/caladea/`, with its `OFL.txt`.
  The three groups of accounts have their own colours (`groupDayToDay`, `groupSavings`,
  `groupInvestments`). The planes: the dock (`sidebarBg`), the window (`crust`) and the cards
  (`base`). Dialogs and tooltips use
  `elevatedBg`, input fields use `inputBg`. Every text colour has 4.5:1 or more on these
  backgrounds, and `surface1` (strong border) has 3:1 on a card. `tst_theme.qml` checks it.
- Theme.qml keeps the names of the Catppuccin days (`crust`, `mantle`, `surface0`,
  `overlay0`…), so the pages did not change. The top of Theme.qml says which role each name
  has. A fill in the accent colour (primary button) is `accent` with `textOnAccent` on it.
  `blue` is the accent as a text or a line. A new property must not start with `on` + a capital letter:
  QML reads it as a signal handler (`onAccent` is the handler of `accent`). Main.qml and
  StartupErrorWindow.qml bind `Theme.dark` to `Appearance.dark` with a `Binding`. Theme.qml
  does not read `Appearance` itself: the QML tests load the components without the C++ types.
- A change of theme repaints the app at once: every `Theme.<name>` is a binding. A `Canvas`
  that paints with Theme colours must call `requestPaint()` on `Theme.darkChanged`
  (MoneyFlow.qml does).
- The colours that C++ gives (categories, accounts, KPI values) are Catppuccin Mocha colours.
  Show them through `Theme.adapt(color)`: each Mocha colour becomes its twin of the current
  palette (`darkOf`, `lightOf`). The main hues (blue, green, yellow, red, mauve, teal, pink)
  take the colours of the palette. The others keep their Catppuccin hue, darker in light mode
  so that they read on white (3.3:1 or more). Any other colour (a colour that the user chose)
  stays as it is. The database keeps the Mocha colour: no migration.
- A chart takes `theme: ChartTheme {}` (`qml/components/ChartTheme.qml`, § Charts). It follows
  `Theme.dark`. A pie slice gets its colour in a `fill()` function, so the pie takes the new
  theme when the page reads its data again (at the next show). `DonutChart` builds its slices
  again itself when the theme changes.
- A colour that must contrast with the theme (text on a swatch, ColorComboBox) picks it with
  `Theme.dark`: `Theme.crust` is the dark colour in the dark theme only.

- The controls have their own sizes in Theme.qml: `radiusControl` (buttons, fields, lists,
  menus), `radiusDialog` (dialogs, the calendar of a date) and `controlHeight` (36 px). Use them,
  not a number.
- Main.qml gives the Theme colours to the `palette` of the window. So the Qt Quick Controls of
  the Basic style that the app does not draw itself (text fields, check boxes, scroll bars,
  tooltips) follow the theme, in the window and in its popups.
- A modal dialog puts a veil on the window behind it: `Overlay.modal: Rectangle { color:
  Theme.scrim }`. `FormDialog` and `ConfirmDialog` have it, with a short fade-in.
- The actions of a table row are in a `RowActionsMenu` ("⋯"), with a `MenuAction` (`danger:
  true` for a removal) for each action. A row of buttons did not fit in a card at 1280 px.

## Overflow rule

Nothing goes past the edge of its box, in any window size (v0.3.3).

- A dialog (`FormDialog`, `ConfirmDialog` and the dialogs built on them) is on the window
  (`parent: Overlay.overlay`), not on its page: a page can be wider than the window. It takes
  `preferredWidth`, not `width`. Its width is `preferredWidth` but at most the window minus
  48 px, and its height is at most the window minus 48 px. The title wraps. The body (the form,
  the message) scrolls in a `Flickable` when the dialog is at its maximum height. The title
  and the buttons stay in view. A custom `Popup` also takes `parent: Overlay.overlay`, and
  `Math.min(<size>, parent.width - 48)` and the same for the height.
- A row of buttons that can be wider than its box is a `Flow`, not a `RowLayout`, so that
  the buttons go to a second line. In a layout, give the `Flow` `Layout.fillWidth: true` and
  `Layout.minimumWidth: 0` (or a small minimum): without it the layout keeps the Flow as wide
  as all its buttons on one line. `layoutDirection: Qt.RightToLeft` keeps the buttons at the
  right edge (list them from right to left).
- `PageHeader` puts its trailing items (buttons, lists) in a `Flow`. When the title and the
  items do not fit on one line, the items go under the title. Give a trailing item `width`,
  not `Layout.preferredWidth`: a `Flow` does not read the `Layout` properties.
  The `Flow` stays visible, also when no item is visible: a hidden parent hides its
  children, so a button that becomes visible later does not show.
- A row of KPI cards is a `GridLayout` whose `columns` follow the width (200 px or more for
  each card). `KpiCard` wraps its label and its sub-line, and the value gets a smaller font,
  down to 14 px.
- A table with columns of fixed width (transactions, investment assets) is in a
  `TableScrollView`. Its width is the larger of the card width and the sum of the columns,
  so a narrow window scrolls the table sideways.
- A text that can hold a path or a file name (the message of a dialog, the database notice)
  uses `wrapMode: Text.Wrap`. `Text.WordWrap` cannot break a word with no space.
- The dock shows its icons only (the label as a tool tip) when its labels do not fit in the
  window. The tabs of a section scroll sideways when they do not fit. Keep the labels of the
  dock and of the tabs short: the page title can be longer (`i18n`, context `Main`). No page
  goes under the dock: the pages end above its strip.
- A strip for a scroll bar that changes the width of wrapped text makes a binding loop
  (width → height → scroll bar → width): keep the strip always (`scrollBar.implicitWidth`).
- `tst_dialogs.qml` and `tst_dock.qml` check it.

## Network rule

The app makes two kinds of network calls: the update check and download, in
`src/controllers/updates/` (#117), and the market data of "Explore the markets" and of the
linked investment assets with the exchange rates, in `src/market/YahooFinanceProvider.cpp` (decision of the maintainer of
2026-12-16, see the end of this part).

1. The update check of `UpdateController`. It reads the list of releases of the project
   (`GET api.github.com/repos/.../releases`). It runs at each start, unless the user stopped it,
   and on "Check now".
2. The download of `UpdateInstaller`. It runs only when the user clicks "Install" (setup and
   AppImage). It downloads `SHA256SUMS.txt` and the package of the newest release, from
   `github.com/nicolas-goyon/FinanceDashboard/releases/download/...`.

About the download:

- It follows redirects to GitHub only (`github.com`, `*.githubusercontent.com`).
- It checks the SHA-256 before it uses the file. It checks the setup again just before it runs
  it.

About both calls:

- They send no token, no cookie and no data of the user.
- GitHub sees the internet address of the computer and the version of the app (the
  `User-Agent` header).
- They send `Accept-Language: en`, not the language of the computer.
- `src/update/` reads the release list, the versions (SemVer, the channels of #129), the kind of
  installation and `SHA256SUMS.txt`, with no network.
- `tests/update_test.cpp` tests the check and the download with a local test server
  (127.0.0.1). It never calls GitHub.
- They share one `QNetworkAccessManager` (`UpdateController::m_network`, no cookie). It is not the
  manager of the QML engine.

The QML engine has no network access:

- `main.cpp` gives it `Startup::LocalOnlyNetworkFactory` (`src/startup/LocalOnlyNetwork.h`).
- Its network access (an `Image`, a `Loader`, an image in rich text) reads only local files and
  `qrc:` resources.
- An `http` or `https` address fails at once, with no connection.
- QML opens a `file:` address itself. On Windows, `file://server/...` is a network share.
- So the release notes, which are text from GitHub, go through `UpdateController::safeNotes()`
  before QML shows them. It removes their images, background images and style sheets.
- `openPage()` opens only the pages of the project on GitHub.

The market data (`YahooFinanceProvider`):

- `GET` requests to `query1.finance.yahoo.com` only (search, lookup, screener, spark, chart). A redirect
  must stay on the same host (`SameOriginRedirectPolicy`).
- The app sends nothing before the user opens the Investments page or "Explore the markets".
  The Investments page reads the euro rate each time it opens (asked by the maintainer on
  2026-12-22). The Investments overview reads the euro rate of each day of the chosen period
  when it opens and when the period changes (asked by the maintainer on 2026-12-22). It also reads the price history of the linked assets, with their codes and the date
  of the first operation of each code. The page of an asset reads its history when the user opens it.
  "Asset Allocation" reads the euro rates of the last year for the risk currencies of the lines.
  Its dialog "Classify the lines" searches the codes of the linked assets that are not classified.
  "Look back" reads the prices of the chosen index, with its code and the date of the first buy.
  "Forecast" does the same for the MSCI World, and reads the prices of this index since 1985.
- The Overview, Cash Flow and Savings pages send nothing. They convert an account in another
  currency with the last rate that the Investments pages read (`SavedRates`).
- The calls send no token, no cookie, no account, no unit and no amount. Yahoo sees the internet
  address of the computer, the texts that the user searches, the codes of the assets of the
  lists and of the assets that the user opens or links, the currencies to convert and the date
  of the prices. The search field of the link dialog
  starts with the name of the asset: the user sends it, or another text, with "Search".
- They send `Accept-Language: en` and a `User-Agent` that starts with `Mozilla/5.0` (Yahoo
  refuses some calls without it) and names the app and its version.
- A call fails after 20 seconds with no data, or when the answer is larger than 8 MB.
- A cache in memory keeps each answer for 10 minutes. It is lost when the app closes.
- `market_test` tests the addresses and the answers with saved files. It never calls Yahoo.

The links of the app (the Resources tab of a project, the pages of an asset) open in the browser of
the user, after a click. The app itself sends nothing. The address has no data of a project.

Do not add another network call without a decision of the maintainer. The app promises that the
data of the user stays on the computer.

## Charts

### Before you use a Qt Graphs property

1. Find the property in [QtGraphsExamples](https://github.com/nicolas-goyon/QtGraphsExamples).
2. Read its page in the Qt Graphs documentation (https://doc.qt.io/qt-6/qtgraphs-index.html).
3. Do not guess a property name or a value.
4. If you are not sure how a feature works, stop and ask the maintainer.

### Chart style (v0.3.3)

The charts are light: the data is what you see first.

- Every `GraphsView` takes `theme: ChartTheme {}`. It hides the background and the plot-area
  background (the chart is on its card), and gives the grid and the axes the border colour
  (`Theme.surface0`) and the axis labels the secondary text colour (`Theme.overlay0`).
- Each axis turns its own grid on or off. A `DateTimeAxis` or a `BarCategoryAxis` sets
  `gridVisible: false` and `subGridVisible: false` (no vertical lines). A `ValueAxis` sets
  `subGridVisible: false` and `lineVisible: false` (its horizontal grid lines stay, its axis
  line goes).
- A line is 2 px wide, a second line (a reference: money invested, target) 1.5 px. The main
  line of an investment chart (the value) is 2.5 px, with a soft fill under it: an `AreaSeries`
  with `upperSeries` on the line, `color: Theme.blueArea` and `borderWidth: 0`, declared before
  the lines.
- A `ValueAxis` of amounts gives its labels as short amounts: `labelFormat: "%.0f"` and
  `labelDelegate: Component { MoneyAxisLabel {} }` ("12 k", "1,2 M", in the locale of the app).
- `HoverBar` draws rounded bars (radius 4 px, at most half the width of the bar).
  `HoverPoint` shows its dot only under the cursor. Set `markerVisible: true` where a series can
  have one point (Qt Graphs draws no line for one point).
- Changes in a row (the performance or the change of the net worth of each month) are a
  `WaterfallChart` (`qml/components/WaterfallChart.qml`): give it `labels` and `values`. Each
  bar floats: it starts at the level that the bar before it reached. It is green up and red
  down. With `compounded: true` the values are percentages that apply one after the other, so
  the last level is the performance of the period (the KPI of the page). It computes its axis,
  shows only the month labels that have room, and writes the value next to each bar when the
  bars are wide enough.
- A table that shows a history has a chart next to it. When the history is an amount for each
  period, the chart is a `HistoryBarChart` (`qml/components/HistoryBarChart.qml`): give it
  `labels`, and the values of one or two series. The table stays: the chart shows the trend, the
  table gives the exact amounts. These tables have one: Investments → History (buys and sells),
  "All operations" (income and expenses), "Year by year" of the Overview and of Look back.
- `HistoryTotals.compute()` (`qml/components/HistoryTotals.qml`) gives the totals of each month
  from the rows that the table shows, so the chart follows the filters of the table. Over 36
  months it gives the totals of each year. It adds the amounts, so all the rows must have the same
  currency: `TransactionTable` shows a message in place of the chart when the accounts have
  different currencies.
- A pie is a `DonutChart` (`qml/components/DonutChart.qml`): give it the slices with
  `setSlices([{ label, value, color }])` (without `color`, a colour of its palette). It shows a
  thin ring with a gap of the card colour between the slices, the total in the centre, and a
  legend (the largest slices with their share, the others summed on one row). A click on a
  slice or a legend row selects it: the slice moves out and the centre shows its name, value and
  share. The slices have no label: the labels with arms overlapped on thin slices. The 2-level
  pies of Account details stay two `PieSeries` with labels (one view, see below).

### Hover or click feedback

Each chart must let the user read the exact values. A new chart without feedback needs a
reason.

| Series | Feedback |
|---|---|
| `LineSeries` | Hover tooltip through `pointDelegate` (`qml/components/HoverPoint.qml`). |
| `BarSeries` | Hover tooltip through `barDelegate` (`qml/components/HoverBar.qml`, or the bar of `WaterfallChart.qml` and `HistoryBarChart.qml`). |
| `AreaSeries` | It has no `pointDelegate`. Put a `LineSeries` on each layer border, with a `pointDelegate`. `HoverPoint.overrideValues` shows the value of the layer. |
| `PieSeries` | Click (`clicked(slice)`). Qt Graphs has no hover signal for pies. `DonutChart` shows the clicked slice in the centre of the ring. |

### Known Qt Graphs behaviour

- A `BarCategoryAxis` drops a category that it already has. The bars then go out of line with
  their labels. Give it unique categories, and hide or change a label in its `labelDelegate`
  (`WaterfallChart` gives the index of each bar).
- The start of a bar of a `BarSeries` depends on the version of Qt. In Qt Graphs 6.10, each
  bar starts at the bottom of the plot area: with values below 0 on the axis, a loss is a bar
  that goes up. In 6.11, a bar starts at 0. `WaterfallChart` works with both: its delegate
  places the floating part from the levels, `GraphsView.plotArea` and the axis, not from its
  own height. `HistoryBarChart` does the same.
  `tst_waterfallchart.qml` and `tst_historybarchart.qml` check it. `BarSeries.BarsType.Stacked` does not help:
  it stacks the negative values on top of the positive ones. `CustomSeries`, made for such
  charts, needs Qt 6.11.
- In Qt Graphs 6.10, an `AreaSeries` whose upper series has points at exactly 0 fills the wrong
  shape: large triangles (seen after a line is sold out). A lower series or a negative axis
  minimum does not help. Append each value of an area through `ChartFill.areaValue()`
  (`qml/components/ChartFill.qml`): it puts 0.001 in place of 0. `tests/qml/tst_chartfill.qml`
  checks a pixel under the line.
- A `PieSeries` must set `selectable: true`. The default is `false`, and then Qt Graphs emits no
  `clicked` signal.
- In Qt Graphs 6.10, the hit test of a click ignores `holeSize`. A click in the hole of a donut
  gives a slice. When two `PieSeries` share one `GraphsView`, a click on one ring can come from
  the other series.
- The hole of a `PieSeries` is relative to its own radius: the inner edge is at
  `pieSize × holeSize`.
- Do not give a series the colour `"transparent"`. Qt Graphs replaces a colour with alpha 0 by
  the theme colour. This applies to `color` and to `borderColor`.
- A change of `GraphsTheme.colorScheme` puts back the grid and axis colours of the scheme
  (`grid`, `axisX`, `axisY`, `labelTextColor`): a colour set on them did not stay after a change
  between dark and light. `ChartTheme.apply()` sets them again on `colorSchemeChanged`. Do not
  set these colours on a chart. Change them in `ChartTheme`.
- A delegate gets the colour of its series as `pointColor`. A value that you give to
  `pointColor` does not stay.
- In a `barDelegate` or a `pointDelegate`, show the tooltip with a `ToolTip`
  (QtQuick.Controls), not with a child `Rectangle`. The delegates are siblings, the renderer
  sets their `z` on each update, and the plot area clips them. A `ToolTip` shows in the overlay
  of the window (`HoverBar.qml`, `HoverPoint.qml`).
- Do not use `font.family: "monospace"`. Windows has no font with that name. Use
  `Fonts.monospace`.
- An axis keeps its spare labels, with an empty `text`. A `labelDelegate` must show nothing for
  them (`MoneyAxisLabel.qml`).
- A `DateTimeAxis` or `ValueAxis` with min equal to max stopped the app with a native crash.
  Add padding when the range is empty (example: `maxTimeMs` in `CurrentAccountController`).
- The `onCompleted` handler of a child runs before the handler of its parent. Fill a series from
  the handler of the page, not from the series.
- Axis labels showed `?` for `€`. Put the unit in the `ChartCard` title. Tooltips are QML `Text`
  and show `€`.
- A line on bars (the rolling average of the Cash Flow page) shares the `BarCategoryAxis` of the
  bars: bar `i` is at `x = i + 0.5` (QtGraphsExamples, barchart/mixedline).
- A heat map is QML rectangles, not a series (QtGraphsExamples, heatmap/basic).
- Qt Graphs has no Sankey series. `qml/components/MoneyFlow.qml` draws it with a QML `Canvas`.

## Where to look

| Topic | Where |
|---|---|
| Navigation (`currentViewId`, dock, tabs, Ctrl+K, overlay pages) | `qml/Main.qml` (comments at the top), `qml/components/Dock.qml`, `DockMenu.qml`, `SectionTabs.qml`, `CommandPalette.qml` |
| Statement import, review and report | `src/controllers/dataentry/SnapshotImportController.h`, `qml/pages/ImportSnapshotPage.qml`, `src/import/` |
| Category prediction, category rules | `src/predict/CategoryPredictor.h`, `src/predict/LabelNormalizer.h`, `src/controllers/dataentry/CategoryRulesController.h`, `qml/pages/CategoryRulesPage.qml` |
| Categories, accounts, account types | `src/controllers/dataentry/CategoryController.h`, `AccountController.h` |
| Net worth, internal transfers, Overview | `src/controllers/common/NetWorthScope.h`, `src/calc/NetWorthCalc.h`, `src/controllers/overview/NetWorthController.h`, `AccountController.h` (`setInNetWorth()`), `src/controllers/dataentry/TransfersController.h`, `src/calc/TransferMatcher.h`, `qml/pages/InternalTransfersPage.qml` |
| Regular operations | `src/calc/RegularCalc.h`, `src/models/RegularOperation.h`, `src/controllers/cashflow/RegularOperationsController.h`, `qml/pages/RegularOperationsPage.qml` |
| Database, schema, upgrades | `src/db/Database.h`, `src/db/tables/` |
| Investment assets (buys, sells, prices, the Investments page) | `src/models/Investment.h`, `src/calc/InvestmentCalc.h`, `src/db/tables/InvestmentAssetsTable.h`, `AssetOperationsTable.h`, `AssetOnlinePricesTable.h`, `src/controllers/investments/InvestmentsController.h`, `OnlineHistoryController.h`, `qml/pages/InvestmentsPage.qml`, bulk import: `src/import/AssetHistoryImport.h`, `qml/components/AssetHistoryImportDialog.qml` |
| My positions, Update pages | `src/calc/YearGains.h`, `src/controllers/investments/PositionsController.h`, `PriceUpdateController.h`, `qml/pages/InvestmentsPage.qml`, `InvestmentUpdatePage.qml`, `qml/components/Sparkline.qml` |
| Page of an investment line | `src/controllers/investments/AssetDetailController.h`, `AssetPriceController.h`, `qml/pages/InvestmentAssetPage.qml`, `Main.qml` (`openInvestmentAsset()`), `qml/components/OperationEditDialog.qml` |
| Account Details (one dashboard for each kind of account) | `qml/pages/AccountHistoryPage.qml`, `CurrentAccountDetails.qml`, `SavingsAccountDetails.qml`, `InvestmentAccountDetails.qml`, `src/controllers/cashflow/CurrentAccountController.h` |
| Investments overview | `src/controllers/investments/InvestmentOverviewController.h`, `qml/pages/InvestmentOverviewPage.qml`, `InvestmentCalc::annualizedReturnPercent()` |
| Asset Allocation (groups, concentration, risk of the euro, classification of the lines) | `src/calc/Allocation.h`, `src/models/AssetProfile.h`, `src/controllers/investments/AllocationController.h`, `AssetProfileController.h`, `qml/pages/InvestmentAllocationPage.qml`, `qml/components/AllocationCard.qml`, `AssetProfileDialog.qml` |
| Investments sub-pages (Portfolio vs Deposits, Monthly Performance) | `src/controllers/investments/InvestmentAnalysisController.h`, `qml/pages/InvestmentPerformancePage.qml`, `InvestmentMonthlyPage.qml`, `qml/components/InvestmentFilterBar.qml` |
| Look back (the investments against an index) | `src/calc/Retrospective.h`, `src/controllers/investments/RetrospectiveController.h`, `qml/pages/InvestmentRetrospectivePage.qml` |
| Forecast (scenarios for the next years) | `src/calc/Forecast.h`, `src/controllers/investments/ForecastController.h`, `qml/pages/InvestmentForecastPage.qml`, `qml/components/SliderField.qml`, goals: `src/models/InvestmentGoal.h`, `src/db/tables/InvestmentGoalsTable.h`, `qml/components/GoalDialog.qml` |
| Projects (sheet, savings, loans) | `src/models/Project.h`, `src/calc/ProjectScript.h`, `ProjectSheet.h`, `ProjectSavings.h`, `LoanCalc.h`, `src/db/tables/ProjectsTable.h`, `src/controllers/projects/`, `qml/pages/ProjectsPage.qml`, `ProjectHomePage.qml`, `ProjectCalculationsPage.qml`, `ProjectPresentationPage.qml`, `ProjectScriptPage.qml`, `ProjectResourcesPage.qml` (links: `ProjectResources.h`), `qml/components/Project*.qml` |
| Market explorer (Yahoo Finance, watchlist) | `src/market/`, `src/controllers/market/`, `qml/pages/MarketExplorerPage.qml`, `MarketAssetView.qml`, § Market data, § Network rule |
| Database management (reset, demo data, category resets, clean-up) | `src/controllers/database/DatabaseManagementController.h` |
| Sync between two computers | `src/controllers/sync/DatabaseSyncController.h`, `src/sync/SyncFile.h`, `qml/components/DatabaseSyncCard.qml`, § Sync between two computers |
| Update check and installation | `src/controllers/updates/UpdateController.h`, `UpdateInstaller.h`, `src/update/`, `packaging/windows/update-restart.iss`, `README.md` § Updates |
| Start-up checks and the launcher | `src/startup/StartupChecks.h`, `launcher/` |
| Docker build and requirement check | `README.md` § Building with Docker, `.env.example` |
| Tests | `tests/CMakeLists.txt`. The app and the tests share `FD_CORE_SOURCES` in `CMakeLists.txt`. |
| Build, test, package and release pipeline | [`CI-CD.md`](CI-CD.md) |
| Version number and changelog | [`CI-CD.md`](CI-CD.md) § Working with the changelog |

## Other documents

- `README.md`: what the app is, how to install it, how to build and run it.
- `CI-CD.md`: how CI builds, tests, packages and releases the app. Read it before you change
  `.github/`, `packaging/`, `version.json` or the install part of `CMakeLists.txt`.
- `CONTRIBUTING.md`: branches, commit messages, labels and the definition of done. Read it
  before you make a branch or a pull request.
- `PROJECT.md`: the product specification (pages, charts, features). Read it before you add a
  feature.
- `TODO.md`: a pointer to the issue tracker, which has the backlog.
- `version.md`: the changelog. `tools/version.py` generates it from `version.json`. Do not edit
  it by hand.
- `LICENSE`: MIT. The Windows setup also shows it.
