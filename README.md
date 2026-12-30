# Finance Dashboard

A desktop finance analytics application built with **C++17**, **Qt Quick / QML**, and **Qt
Graphs**. It's a personal finance dashboard: import bank statements, categorize transactions,
track accounts and see net worth, cash flow, savings, and investment trends over time. For an
investment account, enter the buys, the sells and the prices of its assets, each in a category
(ETF, stocks, crypto, metals, or your own), one at a time or all your history at once ("Import the
history": open a CSV file, see the preview, then import). Then follow the value against the money
invested, the gain in total or month by month, the allocation and the performance of each month on their own pages, with filters
(account, category, period). **Portfolio vs Deposits** also shows the money that you invest each
month and your investor style: large or small buys, steady or occasional, and what
becomes of the money of your sells.
**Asset Allocation** shows the shares of your portfolio by type, location, sector and currency, how
much it depends on a few lines, and what you gain or lose if the euro moves. **Classify the lines**
sets the location, the sector and the risk currency of each line: the app proposes them for the
stocks with an online link, and you choose them for the ETFs.
**Look back** compares your investments with a regular investor. This investor has the same start as
you on the 1st of January, then invests your new money of the year in equal parts each month, in one
ETF of the market (MSCI World, S&P 500 or CAC 40). You choose the period. Charts show you, the
regular investor and the market over time.
**Forecast** shows what you put in and gained over the last
months, then what your portfolio can become in 1 to 15 years: the same, worse or better, with sliders
for the monthly payment, the return and the time. You can save goals there: an amount to put in each
year, an amount to have at the end of a year, or a better return than the MSCI World.
**Explore the markets** browses stocks, ETFs, funds, indices and
crypto from Yahoo Finance: lists, search on every market, filters, the price history of each
asset, a list of the assets that you follow, and a link to the page of each asset on Yahoo
Finance. **Link** links one of your assets to its page on Yahoo Finance. The value of this
asset then follows its price of each day, in the currency of your account. The page also
shows the euro rate in dollars. Each account has a
kind (current account, investment or savings) that decides how the app handles it. Its type
(CCP, PEA…) and its category are free labels. All data stays local in a SQLite file, with no
bank connectivity.
The tables that show a history have a chart next to them: the buys and sells of each month
(Investments → History), the income and expenses of each month (Cash Flow → All operations), and the
years (Overview and Look back). The first two follow the filters of their table.
The app connects to GitHub: at each start it asks for the list of releases (you can turn this
check off on the Updates page), and with the setup and the AppImage it downloads a new version
when you click **Install** (see "Updates" below). It connects to Yahoo Finance only when you open
the **Investments** pages (euro rates, prices and sectors of your linked assets,
prices of the index of **Look back** and **Forecast**) or **Explore the markets**, link an asset or ask for the online
prices (see "Market data" below).

The app is in English and in French: choose the language on the **Settings** page ("System
language" follows the language of your computer). The same page has the theme: dark (the
default), light, or "System theme", which follows the setting of your computer.
The button at the top right switches between dark and light at once.

A small "i" next to a figure explains it: put the cursor on it, or click it, to read what the
figure means and how the app computes it.

The pages are in sections: the dock at the bottom of the window opens a section (Home, Cash
Flow, Savings, Investments, Projects, Accounts, Settings), its "+" button imports a statement,
and the tabs under the top bar open the other pages of the section. In a narrow window, the tabs
that do not fit are in the menu of the round "⋯" button at the right. **Investments** has no tabs:
its entry in the dock opens a menu of its pages. Portfolio has My positions, Update, History,
Portfolio vs Deposits and Asset Allocation. Performance has Monthly Performance, Look back and
Forecast. The Overview and Explore the markets are apart. The number on the entry counts the typed
prices older than a week. **Ctrl+K** (or the search
field at the top) opens any page by its name. **Accounts** holds the accounts, the account types
and the asset categories. **Settings** holds the language,
the updates and the database. Cash Flow, Savings and the Investments Overview have a button that
adds an account of their kind. On the Home page, a click on the card of an account opens the account:
its tab in Cash Flow or Savings, or its lines in Investments → My positions. **Account Details**
(Home) shows the dashboard of the kind of the account that you choose. A current account shows its
balance, its income, its expenses and their categories. A savings account shows its value against
the money paid in, its gains and its return per year. An investment account shows its value, its
gains, its lines and its performance. Cash Flow has an overview and one tab for each current account: its
balance, its income, expenses and internal transfers of a month, and its operations, to filter and
change. Its other tabs are the operations of every account (savings too), the regular operations,
the categories, the internal transfers and the import of a statement. The Regular Operations tab
finds the payments that come back (subscriptions, rent, bills, salary, automatic transfers), each
month or up to once a year, and shows what they cost a month. You accept or refuse each one. For a
yearly payment that is in the app only once, set its rhythm with "✎ Edit" in a table of
operations. When you add an operation or import some, the app
proposes to link it to the same money on another account. The import can mark the round-ups of your
payments as internal transfers. The Categories tab also moves a database with the older, more
detailed default categories to the shorter list, after a preview. The Category rules tab lists the
rules that you made in an import: change their category, or remove them. Savings has an
overview and one tab for each savings account: its value against the money paid in, its gains, its
return per year, its operations and its
valuations (the balances that you read at your bank), to add, change or remove. The outline of the tab
has the color of the type of the account. A right click on it changes this color, renames the account,
rearranges the savings accounts or removes the account. Its "Rate and ceiling"
button keeps the rate of the account, with its history, and its ceiling (the legal one of its type, or
yours). The Forecast tab of Savings shows what each account becomes with a payment each month, until
its ceiling. **Projects** answers "what will it cost, how much will I have, and how much must I
borrow?". A script defines each project: what to buy and to sell, when, the named costs, the loans and the
calculations. A new project starts from an example (a car, a house, two flats, a house and a car, or an
almost empty one) or from a script that you paste or open. The Script tab changes this text, shows the
lines to correct, explains the words and copies the script. A panel beside it lists the words, the functions and the names
of the project with their type. A click inserts one, and Ctrl+/ puts lines in comments. The script has none of your accounts. The
pages follow it: one part for each purchase, at its own date. When your savings pay for a purchase, the
app says that no loan is needed and how much is left. A script can also compare several situations, such
as buy now, buy later or stay a tenant. A timeline gives what you pay, receive and put aside before and
after each purchase. The app gives what you pay in all in each situation, the value of the purchases, and
your net worth at a date. The script can also add its own graphs, and its comments explain the lines. The monthly income at the top is your average, and you can change it for the project. Its Home tab chooses the accounts that pay for it, and what to keep on each one. Its
Calculations tab is a small sheet: each line is an amount or a formula (`8 % * [Price]`), with the
savings of each account (its return, its payment a month), the loans (the app finds the payment, the
duration, the rate or the amount, and checks your maximum) and the same purchase at other prices and
other dates. Its Presentation tab shows the result on one page. Its Resources tab lists pages of trusted sources, most of them public. They explain the notary fees, the taxes, the prices, the loans and the costs of a car. A click opens the page in your browser. A right click on a project duplicates, renames or removes it. The Overview of Investments shows the value of
each account against the money invested, or the gain and loss alone over time, where the gain comes from, the composition (click a box
to see what is in it), the performance of each month and the accounts. Its My positions page lists the lines of every account, grouped by account, and by category in each account. Each line shows its last price, its price over 12 months, its weight and its gain. Its view "Gains of the year" splits the gain of a year in two, in total and for each line. One part comes from what you held on 1 January, the other from the buys of the year. Its Update page reads the online prices and takes the prices that you type for the other lines. A banner at the top of the Overview shows the euro in dollars and its change. Its History page lists every buy, sell and price of an account, and changes or removes each one. Its "＋ Operation" button adds one, with the asset and the kind of the filters already chosen. In the form of a buy or a sell, a button next to the price sets the amounts in dollars. The app converts them to the currency of the account with the rate of the date, and shows the total next to the title.
A click on a line (My positions or History) opens the page of the line: its value, its
gains, its chart with the buys and sells (the value of the line, or the price of a unit), its
share of the portfolio, the change of its price, its operations, a button for its price history,
and the buttons to buy, sell, link, rename or remove it. "Price only" on this chart shows
the price of a unit alone, over the whole period, also before your first buy. The light theme shows the big numbers and the titles in Caladea, a
font that the app carries (SIL Open Font License 1.1, `assets/fonts/caladea/OFL.txt`).

Every text and amount can be copied. Drag over a text to select it, or double-click an amount to
select all of it, then press **Ctrl+C**. A right click on a text opens "Copy". In a table, a click on
a line still opens its page.

For what the app is trying to do product-wise, see `PROJECT.md`. For how it's built, see
`ARCHITECTURE.MD`. For how it's tested, packaged and released, see `CI-CD.md`. For the current
backlog, see the [issues](https://github.com/nicolas-goyon/FinanceDashboard/issues). For the
version history, see `version.md`.

---

## Install (no build required)

Grab the latest [release](https://github.com/nicolas-goyon/FinanceDashboard/releases) and pick
one file. Qt travels inside every package — nothing else to install.

| Platform | File | What you do |
|---|---|---|
| Windows | `FinanceDashboard-<version>-windows-x64.exe` | Setup. Double-click, then choose "for me only" or "for all users". Start-menu shortcut and uninstaller included. |
| Windows (portable) | `…-windows-x64.zip` | Unzip, run `FinanceDashboard.exe`. |
| Linux | `FinanceDashboard-<version>-linux-x86_64.AppImage` | `chmod +x`, run. |
| Linux (Debian/Ubuntu) | `finance-dashboard_<version>_amd64.deb` | `sudo apt install ./…deb` |
| Linux (portable) | `…-linux-x86_64.tar.gz` | Extract, run `FinanceDashboard`. |

The Windows setup installs "for me only" in `%LOCALAPPDATA%\Programs\FinanceDashboard` (no
administrator rights) or "for all users" in `C:\Program Files\FinanceDashboard` (administrator
rights). To update, run the setup of the new version. It keeps the install mode, the shortcuts
and your data.

A release is published when a `release/<x.y.z>` branch is merged into `main` — see `CI-CD.md`.
The [pre-releases](https://github.com/nicolas-goyon/FinanceDashboard/releases) (`-exp`, `-rc`)
are builds of the Test app (`FinanceDashboardTest-*`, see "The Test app" below): it installs next
to Finance Dashboard, with its own data.
Linux builds need glibc 2.39+ (Ubuntu 24.04+, Debian 13+, Fedora 40+); on anything older, build
from source below.

The app stores no bank identifier: the import removes the IBAN, the BIC, the account and card
numbers, the bank references and the mandate ids from each row before it saves it. Merchant
and counterparty names stay. To suggest the account of a statement, the app keeps a tag of one
byte made from the IBAN, which many bank accounts share: it cannot give the IBAN back. Your data lives in one local SQLite file and never leaves the machine:
`%APPDATA%\DataAnalysis\FinanceDashboard\` on Windows,
`~/.local/share/DataAnalysis/FinanceDashboard/` on Linux. When a new version changes the
database format, the app first saves a copy next to it (`finance_dashboard.backup-<date>.db`) and
tells you. If the upgrade fails, the app does not start, tells you why, and leaves the file as it
was.

### Market data

**Investments → Explore the markets** reads Yahoo Finance (`query1.finance.yahoo.com`), with no
account and no key, only while you use the page: the lists, your searches, and the history of
the assets that you open. Yahoo sees the internet address of your computer, the texts that you
search and the codes of the assets. The app sends no cookie, and nothing of your accounts, your
units or your amounts. The data comes with a delay and is for information only, in the currency of each asset. The
answers stay in memory for 10 minutes, and the explorer writes nothing to your database. The settings of
the computer keep the assets that you follow (★). Yahoo's API is not official: if
it changes, the page shows an error and the rest of the app works as usual. Each list and each
asset has a button that opens its page on Yahoo Finance in your browser.

For an ISIN, the search also gives the other markets of the asset. It also accepts a name, a code of Yahoo (`ORA.PA`), a code with no market (`ORA`: the
asset of Paris comes first) and the code of some brokers (`AM-FP` finds `AM.PA`).

For gold, search "Gold", "Or" or "XAU", or choose the kind **Metal**: the app gives the price of one
gram. Yahoo Finance gives one ounce (31.1 g), so the app divides it. Silver, platinum and palladium
work in the same way.

**Link**, on the row of an asset of the Investments page, links it to an asset of Yahoo
Finance. Search its name, its code or its ISIN, choose the kind (ETF, stock,
fund, crypto, metal) for more results, click a result, then click **Link** again. The results show
each price in the currency of your account, and the original price below the name.

The value of a linked asset then follows its online price since your first buy, in the charts and in
the net worth. The app reads these prices each time you open the **Investments** page. A price in
another currency is converted with the exchange rate of its day. If a market did not open on a day,
the last price before it counts. Yahoo gets the codes of the linked assets, the currencies and the
date of the first operation. The app keeps the prices in your database, so you also see them offline.

The prices that you entered stay in the app, but they do not count while the asset is linked. Remove the
link to use them again. Enter your buys and your sells in the currency of the account, as before. The past
prices of Yahoo take later splits into account, but your units do not. If a buy or a sell is far
from the online price of its day, the page shows a warning. The app then keeps your own prices. In this
case, **Update the values** → **Fill in the online prices** can write the prices of one date for you.

The **Investments** page shows the euro rate in dollars, and reads it from Yahoo Finance each time you
open the page. The **Overview** of Investments shows a small chart of the euro in dollars, one point
a day, for one week, one month, three months or the period of the page, with its change and its
lowest and highest rate.

The totals of the **Overview**, **Cash Flow** and **Savings** pages are in euros. They convert an account
in dollars with the last euro rate that the Investments page read, and the page shows this rate. If
the app has no rate yet, the totals leave the account out, and a message gives its name.

### Updates

At each start, the app asks GitHub for the list of releases (one call to `api.github.com`, without
a token). When a newer version exists, a banner tells it. The **Updates** page (in **Settings**,
the last entry of the dock) shows the version of the app, the versions of its channel with their notes and release
pages, and a "Check now" button. GitHub sees the internet address of your computer and the version
of the app; the app sends nothing else (no cookie, no token, and English as the language, not the
language of your computer). The app loads nothing else from the network or from another computer,
except the download that **Install** starts (from github.com and its file server) and the market
data of **Explore the markets** and of your linked assets (see "Market data" above). It removes the
images from the notes of a version before it shows them. To turn the check off, clear "Check for a
new version when the app starts" on that page. Without a network, when GitHub does not answer
within 20 seconds, or when GitHub refuses the call (60 calls an hour for each internet address),
the page tells why and the app works as usual. On Linux, the check uses the OpenSSL 3 of the
system (`libssl.so.3`, in the distributions above).

The prod app follows the releases. The Test app follows the Experimental channel (the `-exp` and
`-rc` pre-releases) or the Preprod channel (`-rc` only), chosen on the Updates page.

**Install** (in the banner or on the Updates page) updates the setup and the AppImage to the
newest version of the channel. The app downloads it from the release on GitHub, with its
`SHA256SUMS.txt`, and checks its SHA-256 first. With the setup, a banner then says that the
version is ready: **Install and restart** runs the setup, with a progress window only. The setup
closes the app, installs the new version and opens it. A copy installed "for all users" asks for
administrator rights first. With the AppImage, the app replaces its file at once, and **Restart
now** opens the new version. Nothing is downloaded or restarted without a click. The other copies
update by hand, and the Updates page gives the steps: with the portable ZIP, extract the new ZIP
over the old folder (your data is not in it); with the `.deb`,
`sudo apt install ./finance-dashboard_<version>_amd64.deb`; with the `.tar.gz`, extract it over
the old folder.

### Sync two computers

**Settings → Database Management → Sync two computers** moves your data from one computer to
another in an encrypted file:

1. On the first computer, click **Export…**. Choose a password (8 characters or more), then where
   to save the `.fdsync` file.
2. Copy the file to the other computer (USB key, cloud folder…).
3. On the other computer, click **Import…**. Choose the file and enter the password.
4. The app compares the file with the data of this computer. Click **Replace the data**.

The import replaces all the data. It does not merge the changes of the two computers. So export
after your changes, and import before you continue on the other computer. If this computer has
changes that the file does not have, the app tells you before it replaces them. It also keeps the
data from before the import in a file next to the database (the last 5 imports).

The app does not keep the password. Without it, nobody can read the file. The two computers need
the same version of the app, or a newer one on the computer that imports. The language, the theme
and the assets that you follow in **Explore the markets** stay on each computer.

### Import the statements of a current account

1. **Accounts → Manage Accounts**: add the account, with the kind **Current account**.
2. In the app or on the website of your bank, export a statement as CSV. The app reads the CSV of
   Sumeria. The statement must have a period shorter than 11 months, because its rows have no year.
3. **Cash Flow → Import a statement**: choose the file, then the account. The next imports suggest
   the account.
4. Give a category to the rows. **Show only the rows to check** hides the rows with a sure
   category. The ＋ of the RULE column keeps the category for the next imports of this merchant.
5. Click **Save**. The app compares the balances of the statement with the rows that you keep. It
   does not add a row that the account already has, so two statements can overlap.

You can import the statements in any order, for example the newest first. The report of each import
compares the end balance with the next statement that the account has. A difference tells you that
a statement between the two is missing. The app learns from each import, so the next ones need less
work.

### Import the history of an investment account

On the **History** page of **Investments**, **Import the history** adds many buys, sells and prices at once.
Open a CSV file (save it as CSV from your spreadsheet). Put one operation on each line:

```
date;asset;operation;quantity;unit price;fees;category
2024-03-15;ETF World;buy;2,5;101,20;1,99;ETF
2024-06-02;ETF World;sell;1;110;1,99
2024-06-30;ETF World;price;;112,40
```

- The operation is `buy` (`achat`), `sell` (`vente`) or `price` (`cours`, a price update).
- The fees and the category are optional. The app reads the category for a new asset only.
- A tab, a semicolon or a comma separates the columns.
- A date is `2024-03-15` or `15/03/2024`. A number can be `1 234,56`, `1.234,56` or `1,234.56`.
- A first line with column names (French or English, for example `Date`, `Actif`, `Opération`,
  `Quantité`, `Prix`, `Frais`) can give another order. The app does not read the other columns.

The preview shows each line: new, already in the account, or an error. A second import of the
same file adds nothing. Import stays off while a line has an error. A name that the account does
not have creates a new asset. The app writes all the lines, or none.

---

## Prerequisites

| Tool | Version |
|---|---|
| Qt | 6.10+ (developed against **6.11**) — include the **Qt Graphs** and **Qt Quick** modules |
| CMake | 3.21+ (3.27+ and [Inno Setup](https://jrsoftware.org/isinfo.php) 6+ only if you want to build the Windows setup yourself) |
| C++ compiler | MSVC 2022 (recommended on Windows) or MinGW 13+ |

Qt Charts and Qt Widgets are not required.

---

## Building & Running

### 1. Configure

```powershell
# From the FinanceDashboard directory
cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
```

### 2. Build

```powershell
cmake --build build --config Release
```

### 3. Run

The build folder has no Qt DLLs, so put the `bin` folder of your Qt on `PATH` first (in the
same PowerShell window):

```powershell
$env:PATH = "C:\Qt\6.11.1\msvc2022_64\bin;$env:PATH"
.\build\Release\FinanceDashboardApp.exe
```

Or open the project in **Qt Creator** (`File → Open File or Project → CMakeLists.txt`) and
press **Run**: Qt Creator sets `PATH` for you. Or run the copy in `stage/` (see below), which
has its own Qt.

There is no manual `windeployqt` step any more. To produce a copy that runs on a machine with
no Qt installed, install the project instead — `qt_generate_deploy_qml_app_script()` pulls in
every Qt library, plugin and QML module the binary actually uses:

```powershell
cmake --install build --config Release --prefix stage
```

That `stage/` directory is exactly what the installers and the AppImage are built from: the
launcher `FinanceDashboard` (`FinanceDashboard.exe` on Windows) at its root, which checks the
files and starts the app, and the app with its Qt in `app/`. The
version number comes from `version.json`, not from `CMakeLists.txt`. The release flow sets it
(see `CI-CD.md`); to make the in-progress version a minor or major one, use
`python tools/version.py bump minor` (or `major`).

**The Test app.** `-DFD_APP_IDENTITY=test` at configure time builds "Finance Dashboard Test". It
installs and runs next to the prod app, with its own data folder
(`%APPDATA%\DataAnalysis\FinanceDashboardTest\`, `~/.local/share/DataAnalysis/FinanceDashboardTest/`)
and settings, an icon with an orange "TEST" band and "(Test)" in the window title. It is for the
experimental and preprod builds. Its packages are the Windows setup and ZIP, and the AppImage
(`FinanceDashboardTest-*`); the `.deb` and the `.tar.gz` are for the prod app only. On its Database
Management page, **Copy my prod database** replaces the Test data with a copy of the prod database,
to try a new version (and its database upgrade) on the real data. The prod database is only read,
and the Test data from before is kept in a file next to the Test database. Use one build directory
for each identity:

```powershell
cmake -B build-test -DFD_APP_IDENTITY=test -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
```

### Tests

On Linux (one build type for each build folder):

```bash
cmake -B build -DFD_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH=~/Qt/6.11.1/gcc_64
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, with the Visual Studio generator of the steps above, give the build type to
`ctest` with `-C` (without it, `ctest` reports each test as "Not Run"), and put the `bin` folder
of your Qt on `PATH` (the tests need the Qt DLLs too):

```powershell
cmake -B build -G "Visual Studio 17 2022" -DFD_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
cmake --build build --config Release
$env:PATH = "C:\Qt\6.11.1\msvc2022_64\bin;$env:PATH"
ctest --test-dir build -C Release --output-on-failure
```

`ctest` runs `predictor_selftest` (category prediction), `import_save_test` (the statement
import, saved to a temporary database), `db_migration_test` (the schema upgrades),
`db_write_test` (the writes of the table classes, the renames, the default data and its resets, the mock data,
the balance history, the currency of an account, the figures of the net worth, the checked database results, the amounts
rounded to the cent, the account tags, the investment assets and the import of their history), `db_copy_test`
(the copy of the prod database in the Test app), `sync_test` (the encrypted file and the sync of
two computers), `update_test` (the versions, the update check and
the installation, with a local test server instead of GitHub, and the QML engine that reads no
file from the network), `calc_test` (the calculations behind the texts and charts of the pages,
the units, costs and values of the investment assets, the money format and the whole cents of
`Money`), `market_test` (the addresses and the saved answers of Yahoo Finance, and the figures of a
price history, with no network) and `asset_link_test` (the online link of an investment asset, the
conversion of its price, the euro rate and its history, with a test source instead of Yahoo Finance).
`qml_test` tests the QML components with Qt Quick Test: the wheel over a wide table, the
"＋ New…" row of a drop-down list and its dialog, and the calendar of a date field. It also tests
the dock and its menu, the tabs of a section, the dialogs in a small window, the contrast of the two
palettes, and the selection of the texts.
`translations_test` checks that every text has a French translation.
`cmake --build build --target fd_tests` builds only the tests. The release tools have their own
tests: `python -m unittest discover -s tools -p "test_*.py"`.

### Window sizes (UI snapshots)

`tools/ui-snapshots/run.sh <AppImage or binary> <out-dir>` opens every page on a virtual screen
and takes a screenshot of it at 8 window sizes, landscape and portrait, with sample data (Linux
or WSL, with Xvfb, xdotool and ImageMagick). Use it to find the text and the controls that a
small window cuts. See `tools/ui-snapshots/README.md`.

---

## Building with Docker (no local Qt / compiler needed)

Only [Docker](https://docs.docker.com/get-docker/) is required — Qt 6.11.1, CMake and the
compiler live in the image. Options (target `windows`/`linux`, link mode `shared`/`static`,
build type, Qt version) are set in `.env`; the build script creates it from `.env.example` on
first run.

```powershell
./tools/check-requirements.ps1    # optional: can this computer build + run it? (Linux/macOS: .sh)
./tools/docker-build.ps1          # Windows  (Linux/macOS: ./tools/docker-build.sh)
```

The build script runs that requirement check first (`CHECK_REQUIREMENTS` / `FORCE_BUILD` in
`.env`) and keeps every run's logs in `logs/docker-build/<date_time>_<variant>/`. Its options:

| PowerShell | bash | What it does |
|---|---|---|
| `-NoImage` | `--no-image` | Skips the image step (faster when only the code changed). |
| `-SkipChecks` | `--skip-checks` | Does not run the requirement check (overrides `CHECK_REQUIREMENTS`). |
| `-Force` | `--force` | Builds even if the check fails (overrides `FORCE_BUILD`). |

The build script takes the options from `.env` only. A variable of the shell with the name of an
option (for example an exported `TARGET`) has no effect on the build.

Result: `dist/<target>-<link mode>-<build type>/`, for example `dist/windows-shared-release/`.
It has the layout of every package: a small launcher, `FinanceDashboard.exe` (`FinanceDashboard`
on Linux), which checks the requirements and then starts the app, and `app/`, with the real app
(`FinanceDashboardApp`) and the `requirements.txt` that the launcher reads. Copy the whole
folder anywhere and start the launcher.

- `LINK_MODE=shared`: `app/` also holds the Qt DLLs (`.so` files on Linux), `plugins/` and
  `qml/`.
- `LINK_MODE=static`: `app/` holds one executable with Qt inside. The output is still the
  launcher, `app/` and `app/requirements.txt`. The first image build compiles Qt from source
  (~1–3 h). A change of `QT_BUILD_JOBS` compiles Qt again.

With `TARGET=windows`, nothing needs installing on the computer that runs it. With
`TARGET=linux`, that computer needs glibc 2.35+ (Ubuntu 22.04+, Debian 12+) and system
libraries that are not shipped with the app: X11/xcb (`libxcb-cursor0`, `libxkbcommon-x11-0`, …),
OpenGL (`libgl1`, `libegl1`) and `libfontconfig1`. The launcher and the requirement check tell
which packages are missing. The Windows exe is cross-compiled with **llvm-mingw (clang)**, not
with the MSVC of the local build above. Every option is documented in `.env.example`.

---

## Project layout, at a glance

```
FinanceDashboard/
├── qml/        — UI only (QML). No business logic.
├── src/        — Controllers, database layer, models, statement-import templates, update check (all C++).
├── tests/      — The CTest suites: predictor, import, database, update check, calculations.
├── tools/      — Static-analysis runners, ste-lint (writing check), version.py (version/changelog),
│                 release_flow.py (the branches that CI makes for a release) and their tests,
│                 Docker build wrappers + requirement check (docker-build.*, check-requirements.*),
│                 ui-snapshots (screenshots of every page at several window sizes).
├── docker/     — Docker build toolchain image + in-container build scripts.
├── launcher/   — Start-up launcher (Windows Win32 exe / Linux script).
├── packaging/  — App icon, Linux .desktop/AppStream metadata, AppImage and .deb build scripts.
└── .github/    — The CI/CD pipeline. See CI-CD.md.
```

---

## Documentation

- **`ARCHITECTURE.MD`** — start here for anything design-related.
- **`CI-CD.md`** — the build/test/package/release pipeline, and how to change it.
- **`CONTRIBUTING.md`** — gitflow branches, commit messages, labels, and what a pull request
  needs before it is merged.
- **`PROJECT.md`** — product spec: target pages, charts, features.
- **`TODO.md`** — a pointer to the issue tracker, which has the known limitations, the bugs and
  the planned work.
- **`version.md`** — changelog. Generated from `version.json`; edit that, or use
  `python tools/version.py add <Section> "<text>"`.

## Changelog and version

The version number and the changelog live in one place, `version.json`:

```bash
python tools/version.py current                       # what's in progress
python tools/version.py add Fixed "…what you fixed."  # log it as you go
python tools/version.py check                         # what CI enforces
```

`CMakeLists.txt` reads that version, so it is also the app's version, the installer's version
and the release tag's version. Never type a version number anywhere else.

## Static analysis

clang-tidy and qmllint run on every push (as non-blocking jobs — see `CI-CD.md`). Locally:

```powershell
./tools/run-static-analysis.ps1
```

CI also reports the writing of the documents (`tools/ste-lint`, not blocking):

```sh
python tools/ste-lint/ste-lint.py README.md
```

Chart patterns come from [QtGraphsExamples](https://github.com/nicolas-goyon/QtGraphsExamples)
— always check that project and https://doc.qt.io/qt-6/qtgraphs-index.html before adding a new
chart property.
A new chart takes `theme: ChartTheme {}`, and a pie is a `DonutChart`, and
changes in a row (monthly performance) are a `WaterfallChart`: see ARCHITECTURE.MD
§ Charts → Chart style.
