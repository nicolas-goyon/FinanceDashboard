# Version History — Finance Dashboard

<!-- GENERATED FILE — do not edit by hand.
     Source of truth: version.json. Regenerate with `python tools/version.py render`.
     Add an entry with `python tools/version.py add <Section> "<text>"`.
     CI (`version.py check`) fails if this file is out of sync with version.json. -->

This file is the single top-level changelog for the app. It tracks the current version and
every previous one, in the same style as a standard `CHANGELOG.md` (newest first). It is meant
to answer "what changed and when," at a glance — for *why* something is built the way it is,
see `ARCHITECTURE.MD`; for how it is built, tested and released, see `CI-CD.md`.

**Format:** each version gets a heading, a one-line summary, and `Added` / `Changed` / `Fixed`
/ `Docs` subsections (omit any that don't apply). The version number lives in `version.json`
and is read from there by `CMakeLists.txt` — it is never typed twice.

**Maintenance rule** (see the project instructions): every reasonable change gets logged here
under the current in-progress version, at the time it's made — not reconstructed after the
fact. Small fixes to a feature that's still unreleased/in-progress in the *same* version don't
need their own extra line; fold them into the feature's own entry instead of listing "fixed a
bug in the thing I just added two lines above."

**Releases** follow gitflow. When a `release/<x.y.z>` branch is cut, CI opens a pull request
that opens the next patch version on `develop`. There, vX.Y.Z stays undated ("release in
progress") until it is released. The release branch stamps the date here (`version.py release`)
just before its merge into `main`, and that merge publishes the GitHub release (setup, portable
builds, source archives). Then CI opens a pull request that merges the release back into
`develop`. See `CI-CD.md`.

---

## v0.3.3 (current)

### Added
- A fixed kind for each account (Manage accounts → account form): current account (imported
  transactions with categories), investment (assets and valuations, no statement import) or
  savings (for now like a current account, shown on the Savings page). The kind decides how the
  app handles the account; the type (CCP, PEA…) and the category are now labels only. A change
  of kind is refused while the account has data that the new kind does not show (assets, or
  transactions for an investment account). The upgrade gives each account the kind that the app
  guessed from its names before, so nothing changes (schema step 12, column accounts.kind).
- Categories for the investment assets (Investments page): each asset has a category, chosen
  when you add it or with "Edit" (the name and the category). The list starts with ETF, Stocks,
  Crypto and Metals; add, rename or remove categories on the "Account types & categories" page,
  or with "＋ New category…" in the forms of an asset. A rename changes the assets of the
  category; a removal leaves them with no category. The assets of before have no category
  (schema step 13: table asset_categories, column investment_assets.category).
- A calendar to choose a date in the dialogs of the Investments page (new asset, buy or sell,
  update the values). The button next to the date opens the month of the date in the field; a
  click on a day writes it, "Today" writes the date of today. The date can still be typed
  (yyyy-MM-dd). The calendar stays inside the window, also in a small window (new component
  DateField).
- A subcategory can be linked to the internal transfers (Categories page → Edit). An operation
  that gets it, in an import or in a form, is an internal transfer: not income, not spending.
  Savings and Investments are linked by default (schema step 20, column
  subcategories.is_transfer).
- tools/ui-snapshots: screenshots of every page at 8 window sizes, landscape and portrait, in
  English or French, dark or light, on a virtual screen (Linux), to find the text and the
  controls that a small window cuts
- Import the history of an investment account (Investments → History → **Import the history**):
  many buys, sells and price updates at once, from a CSV file
  (`date;asset;operation;quantity;unit price;fees;category`, or a first line with the column
  names in French or English). A preview shows each line as new, already in the account (a
  second import of the same file adds nothing) or an error (a date or number that is not valid,
  a sell of more units than held). Import stays off while a line has an error. Unknown names
  create the assets, and everything is saved in one SQL transaction
  (`src/import/AssetHistoryImport`, `Database::importAssetOperations()`,
  `AssetHistoryImportDialog.qml`).
- Investments sub-menu: "Portfolio vs Deposits" and "Monthly Performance" open their own
  read-only page, with filters (account, category of the assets, period of 6 months to all;
  "All accounts" when the investment accounts have the same currency). Portfolio vs Deposits:
  the value and the money invested month by month, the gain over time, and a table by month.
  Monthly Performance: one bar a month, the performance of the period, the average, best and
  worst month, and a table (start value, new money, end value, gain, performance). New
  controller InvestmentAnalysisController, new components DataTable, ChipGroup, KpiGrid,
  InputField, InvestmentFilterBar.
- Investments → Explore the markets: stocks, ETFs, funds, indices and cryptocurrencies of Yahoo
  Finance. Lists by kind (European ETFs, large European stocks, world indices, and the Yahoo
  lists: most active, day gainers and losers, top funds, all cryptocurrencies…), a search on
  every market (a short code such as ORA gives the asset of Paris first, a broker code such as
  AM-FP finds AM.PA, and an ISIN gives the other markets of the asset too), the assets that you
  follow (★, kept in the settings of the computer), filters on the rows read (name or code,
  market, currency, change of the day, price range, market capitalization and P/E for stocks,
  fees and assets for ETFs and funds) and an order by column. The page of an asset: its price
  history for 1 month to the maximum, as a price or as a change in %, the change over the
  range, the highest and lowest close, the largest fall, the volatility, the 52-week range and
  the table of the prices. Each list, kind, search and asset has a button that opens its page
  on Yahoo Finance. The app calls query1.finance.yahoo.com only while the page is used, with no
  cookie and no data of the user (ARCHITECTURE.MD § Network rule, § Market data); the answers
  stay 10 minutes in memory. New src/market/ (YahooFinance, MarketDataProvider,
  YahooFinanceProvider, MarketStats, Watchlist) and market_test.
- Link an asset of an investment account to an online asset (Investments page → **Link**):
  search it by name, code or ISIN on Yahoo Finance, choose the kind of asset (ETF, stock, fund,
  crypto or metal, up to 25 results), pick a result, check its last price (in the currency of
  the account, with the original price under the name), then link. Gold, silver, platinum and
  palladium have a price for one gram, converted from the ounce of Yahoo Finance. The code of
  the linked asset shows under the name of yours. The same window changes or removes the link
  and opens the page of the asset on Yahoo Finance. The value of a linked asset then follows
  its online price of each day since the first buy, in the charts, the table, the analysis
  pages and the net worth: a price in another currency is converted with the exchange rate of
  its day. The prices that you entered stay stored, and count again when you remove the link.
  The app reads the prices each time the Investments page opens and keeps them, so they also
  show offline. When a buy or a sell is far from the online price of its day (a wrong link, a
  wrong date, a split), the page shows a warning and your own prices count; "Update the values"
  then has the button "Fill in the online prices" for one date. The chart of the value has one
  point a week instead of one a month. Yahoo gets only the text of the search, the codes, the
  currencies and the dates (schema step 14, columns market_symbol, market_name and
  market_currency of investment_assets; schema step 15, table asset_online_prices;
  AssetLinkController, AssetLinkDialog, OnlineHistoryController, CurrencyConversion,
  asset_link_test).
- The Investments page shows the euro rate in dollars, with its date and a link to its page on
  Yahoo Finance. The app reads it each time the page opens (EuroRateController).
- The Overview tab of Investments, the first page of the section (Orbite redesign): the KPIs of
  the portfolio (value, money invested, total gain, performance of the period without the new
  money, return a year from the dates of the buys and sells); the value of each account stacked
  against the money invested; where the gain comes from, line by line; the composition as boxes
  that open on a click (account › category › line, or category › line); the performance of each
  month for the portfolio and each account; and one row an account. "Update the values" opens
  the Update tab. The chart has one point a day (one every few days past three years: a day
  with no price keeps the last price), and the period goes from 1 week, 1 month and 3 months
  (the value axis then starts near the lowest value) to all. The area of each account is right
  after a line is sold out (ChartFill: Qt Graphs 6.10 fills a wrong shape over a value of 0).
  The page reads the online prices of the linked assets when it opens
  (OnlineHistoryController).
- Investments → History: every buy, sell and price update of an investment account, newest
  first, with filters (kind of operation, asset). Each row has Edit (date, buy or sell, units,
  unit price, fees, with the same checks as a new operation) and Remove. A price typed by hand
  on a linked asset shows that the online prices count. The online prices are read again after
  a change. "Import the history" moves here from the Portfolio tab (InvestmentHistoryPage,
  InvestmentsController::accountOperations() and updateOperation(),
  Database::updateAssetOperation()). A button "＋ Operation" adds a buy, a sell or a price on a
  date: the form starts with the asset and the kind of the filters ("＋ Buy", "＋ Sell" or "＋
  Price" when a kind is chosen).
- The Investments overview shows the euro in dollars in a banner of one line at the top of the
  page: the last rate, a small line of each day, the change over 7 days (the default), 1 month
  or 3 months, the lowest and highest rate, and a link to Yahoo Finance (EuroHistoryController,
  Sparkline, asset_link_test).
- The page of a line of an investment account: click it on the My positions tab or its name on
  the History tab. It shows the value of the line, its unrealized and realized gains, the cost
  of a unit, its return a year, its value against the money invested, or the price of a unit
  against the cost of a unit held, or the price of a unit alone ("Price only", a toggle), over
  6 months to the first buy, with each buy and sell on the line (a point on each trade date),
  its share of the account, of its category and of the portfolio, the change of its price over
  1 month to the first buy, its operations (to change or remove), a "Price history" button that
  opens its last 30 prices (online or typed by hand), and a summary. Buttons buy, sell, link,
  rename and remove the line. "Price only" shows nothing of what you hold: no cost, no buy, no
  sell. For a linked line, it reads the online prices of the whole period, also before the
  first buy, and gives the change over the period (AssetDetailController, AssetPriceController,
  asset_link_test, InvestmentAssetPage, OperationEditDialog shared with the History tab).
- Investments → My positions (replaces the Portfolio tab): the lines held in every investment
  account, in groups by account with a sub-group for each category of the account (or by
  category, or in one list), with a search and filters by account and category. Each line shows
  its units, the cost of a unit, its last price (online or typed, in orange after 7 days), its
  price over 12 months, its value, its share of the portfolio and its unrealized gain. Under
  the cursor, a line shows Buy and Sell; a click opens its page. "＋ Line", Buy and Sell ask for
  the account (PositionsController, Sparkline, db_write_test).
- Investments → Update (replaces the form "Update the values"): the linked lines with their
  last online price, its change and whether it is the price of the last market day ("Read the
  prices" reads them again), and the other lines with two fields, the price of a unit or the
  value of the line. The new value of the portfolio and its change show before the save, and
  Save writes the prices on one date. "Link online" links a line. The last updates typed by
  hand are listed, and the tab shows the number of typed prices older than a week
  (PriceUpdateController, db_write_test).
- Savings has sub-tabs: an overview, and one tab for each savings account. The overview gets
  the list of the accounts (balance, money paid in, gains, return per year, share of the
  ceiling); a click opens the account. The page of an account shows its value, the room under
  its ceiling, its value and the money paid in over 3 months to its whole history with each
  valuation on the chart, its operations (deposits, withdrawals, interest, with a filter) and
  its valuations (the balances read at the bank, each with the gap that the operations do not
  explain). Both can be added, changed and removed. An operation moves today's balance by its
  amount, also when it is the first of the account; the form tells when a later valuation
  already counts it (SavingsAccountPage, SavingsAccountController, SavingsOperationDialog,
  SavingsValuationDialog, Database::addTransaction(), changeTransaction(), removeTransaction()
  and updateBalanceCheckpoint(), calc_test, db_write_test).
- Cash Flow has sub-tabs: an overview, one tab for each current account, then all operations,
  the categories, the internal transfers and the import of a statement. The overview gets the
  list of the current accounts (income and expenses of the month, balance). The tab of an
  account shows its balance, its income, expenses and internal transfers of the month, its
  spending by category and its operations. The operations have filters (month, income,
  expenses, no category) and a search by name or amount, and "All operations" shows every
  account at once, savings too.
- The forms of a buy, a sell, a price and a new line (Investments): a button next to the unit
  price and the fees sets them in dollars (in euros for an account in dollars). The app reads
  the exchange rate of the date of the operation, shows it under the fields, and saves the
  amounts in the currency of the account. With no rate (no connection), the form does not save.
  The total of the operation (units × price + fees, or − fees for a sell) shows next to the
  title as you type (TradeAmountFields, TradeAmountController, FormDialog.headerText).
- A small "i" next to the figures of the Overview, Cash Flow, Savings, Projects, Account
  details, the Investments pages (overview, my positions, page of a line, analysis) and the
  page of a market asset: under the cursor or after a click, it says what the figure means and
  how the app computes it (the formula for a ratio). New components InfoTip and InfoLabel.
- Investments → Portfolio vs Deposits: a bar chart of the money invested each month (and of the
  sells, when there are any), with the average of new money a month (buys minus sells, so money
  that you invest again does not count twice), the number of buys, the typical buy and the
  largest buy. Below, "Your investor style": the size of the buys (a few large ones or many
  small ones), their rhythm, what becomes of the money of your sells (invested again within 30
  days, or taken out), and the weight of the largest line. With too few buys or months, it says
  that it is too early. The figures follow the filters of the page (InvestorProfile,
  calc_test).
- Investments → "Look back": your investments against a regular investor. This investor has the
  same start as you on the 1st of January, then invests your new money of the year in 12 equal
  parts, one a month, in an index (MSCI World, S&P 500 or CAC 40). Money that you move from a
  line to another is not new money. The page also shows the average of the market. It gives the
  gap for 100 € invested, the value and the gain over time, each calendar year, what comes from
  your lines and from your dates, and each buy against the index. The page opens on this year;
  you can choose everything, 1, 2 or 3 years, or a date. A click on the regular investor opens
  a dashboard that compares it with you: key figures, the two values over time, your lead or
  your delay, the dates of the payments, and the list of its buys. There is no verdict for a
  period of less than 6 months, and a careful one when the lead is recent or comes from one
  line only. The prices of the index come from Yahoo Finance when the page opens.
- Investments → Asset Allocation: a full dashboard. Every line is in one bar, by weight and by
  type. Four cards show the shares by type, location, sector and currency (the currency of the
  risk or of the price, by value or by number of lines), with the gain of each group: a click
  on a group shows its lines. The page gives the real diversification (the number of equal
  lines with the same concentration) and what a fall of 20 % of the largest line would take.
  "If the euro moves" shows, for each currency, what you lose or gain for a move of the euro of
  1 to 25 %, and the effect that already passed over 1 month, 3 months or 1 year, with a chart
  of the euro. "Classify the lines" sets the location, the sector and the risk currency of each
  line: the app proposes them for the stocks, metals and cryptocurrencies linked online, and
  you choose them for the ETFs and the funds (schema step 16, columns region, sector and
  risk_currency of investment_assets; AllocationController, AssetProfileController,
  calc/Allocation).
- Investments → Portfolio vs Deposits: the gain chart has a second view, "Month by month". It
  shows the gain or the loss of each month, without the money added in the month, as floating
  bars: each bar starts at the level of the month before, green up and red down, and the last
  bar ends at the gain over the period (InvestmentCalc::monthlyGainCents, calc_test).
- Select and copy any text or amount, in the pages and in the dialogs: drag over a text,
  double-click a word or an amount, triple-click the whole text, then Ctrl+C. A right click
  opens "Copy", which also copies the end of a text cut by "…". A click on the line of a table
  still opens its page, and the hover of the pages stays (new component TextSelectionLayer).
- Investments → "Forecast": what you put in and gained over the last 3, 6 or 12 months, this
  year or since the start, then what your portfolio can become in 1 to 15 years. Three
  scenarios (worse, the same, better) and three sliders (payment a month, with its amount a
  year, return a year, time) change the chart, the amount at the end and the line of each year,
  with next year in bold. The amounts can be in the money of today. "Worse" and "better" come
  from your plan played again on each month of the MSCI World since 1985. "The same" is the
  long-term return of this index plus a part of your lead on it, and the page shows the
  calculation. You can save goals: an amount to put in each year, an amount to have at the end
  of a year, or a better return than the MSCI World. Each goal says where you are, how many
  past periods reached it, and which payment reaches it. The prices of the index come from
  Yahoo Finance when the page opens.
- Sync two computers (Settings → Database Management): **Export…** writes all the data to a
  `.fdsync` file encrypted with a password, and **Import…** on the other computer replaces its
  data with those of the file. Before the import, the app compares the file with the data of
  the computer (accounts, transactions, investment operations, last operation), and says in red
  when changes that are not in the file are lost: it replaces, it does not merge. The data from
  before the last 5 imports stay in files next to the database. The encryption is Argon2id and
  XChaCha20-Poly1305 (Monocypher 4.0.3, in src/third_party/monocypher); the password is never
  stored. New src/sync/SyncFile, DatabaseSyncController, DatabaseSyncCard.qml, test sync_test.
- Charts for the tables that show a history. Investments → History shows the buys and the sells
  of each month, and Cash Flow → All operations the income and the expenses of each month: both
  follow the filters of the table, and show years over 36 months. "Year by year" has bars on
  the Overview (savings, and gains and losses) and on Look back (you against the regular
  investor). The tables stay. On the Overview, "Year by year" now takes the width of the page,
  with the bars next to the table (HistoryBarChart, HistoryTotals, qml_test).
- Regular operations (Cash Flow → **Regular Operations**): the app finds the payments that come
  back on the current accounts (subscriptions, bills and rent, income, automatic transfers):
  every month, every 2, 3 or 6 months, or every year, with a similar amount and the same name.
  A payment moved by a weekend or a public holiday, and a price that goes up a little, stay in
  the series. The user confirms or refuses each suggestion, and the tab shows how many wait for
  an answer. The page shows what the subscriptions and all the regular expenses cost a month (a
  yearly payment is spread over 12 months), their share of the usual income, the next payment
  of each operation, and the operations that have probably stopped. In the tables of
  operations, "↻" marks a regular operation, a chip shows only these, and "✎ Edit" sets the
  rhythm by hand, for a yearly payment seen only once (`RegularCalc`,
  `RegularOperationsController`, schema step 19: table regular_operations).
- The performance of the savings, as for the investments: the money paid in (deposits −
  withdrawals) is apart from the value, and the difference is the gains, in the currency and in
  %, with the return per year to compare with the rate of the bank. The gains hold the interest
  and the part of the valuations that no operation explains; before, a valuation above the
  operations counted as money added. The page of an account and the overview show them, the
  chart of an account has a line for the money paid in, and "Gains per year" replaces "Interest
  earned per year" (SavingsCalc::paidIn(), gainCents(), calc_test, db_write_test).
- A click on the card of an account on the Overview opens the account: its tab in Cash Flow or
  Savings, or My positions filtered on this account for an investment account. Under the
  cursor, the border of the card takes the accent colour (AccountCard,
  OverviewPage.accountRequested, Main.qml openAccount, tst_accountcard, db_write_test).
- Internal transfers: when you add an operation to a savings or investment account, or import a
  statement or a history, the app proposes to link it to the same money on another account, in
  both directions. A buy or a sell can be the other side of a transaction. The amounts can
  differ a little (1 %, or 5 % with a buy or a sell), 2 days apart or less (3 before). "Not a
  transfer" now refuses the pair only: each operation can still go with another one (schema
  step 18).
- Starting balance of a savings account: a kind of operation for the money that was already
  there when you started to use the app. It has no other side to find, it is not income, and it
  counts as money paid in but not as added this year. On the Internal Transfers page, a credit
  alone on a savings account can become one.
- Round-ups of payments: at the import of a statement, an option finds the debits that round
  each payment up to the next euro and saves them as internal transfers, with their own badge
  and filter. The app remembers it for the account. The Internal Transfers page keeps them
  apart, marks the ones that are already saved, and links them all at once.
- Rate and ceiling of each savings account (Savings → the account → Rate and ceiling): the rate
  from a day on, with the history of the rates, and the ceiling (the legal one of the type,
  another amount, or none), so an account such as a Livret Jeune needs no type of its own. The
  page of the account shows its rate and the interest earned this year that the bank has not
  paid yet. A new Forecast tab in Savings shows what each account, or all of them, becomes with
  a payment each month: the balance, the interest by fortnight paid on 31 December, and the
  month when the ceiling is reached (SavingsForecast, SavingsForecastController,
  SavingsTermsDialog, schema step 21: table savings_rates, column accounts.ceiling_cents,
  calc_test, db_write_test, db_migration_test).
- Investments → My positions: a view "Gains of the year" splits the gain of a year in two, in
  total and for each line: what the investments held on 1 January gained, and what the buys of
  the year gained, each in money and in %. It also shows the sells, the total gain and the
  value. You can choose a past year, and the search and the filters of the page apply. A sell
  takes the oldest units first, and money that you invest again counts once in the total. A
  line sold during the year is in the table. A warning names the lines with no recent price at
  the start of the year (YearGains, PositionsController, calc_test, db_write_test).
- Projects are now small sheets that are saved. A script defines each project: the purchases
  and the sales with their dates, their named costs, the loans and the calculations. A new
  project starts from an example (a car, a house, two flats, a house and a car, or generic) or
  from a script that you paste or open. The pages follow the number of purchases, their dates
  and the sales. A loan can be 0 when the savings pay for all of it, and the app then shows how
  much is left. The script can compare several situations (buy, sell and buy again, buy later,
  stay a tenant) with the same budget each month: what is paid in all, what is lost, the value
  of the purchases, and the net worth at a date. A timeline has what a month costs, brings or
  puts aside before, during and after each purchase, and the costs that come once or every few
  years. The script can add its own graphs, and its comments explain the lines on the pages.
  The monthly income at the top is the average of the last months, and it can be changed for
  each project. Each one has five tabs. Home chooses the accounts that pay for it, and what to
  keep on each one. Calculations has the costs, as amounts or formulas that use the other lines
  (8 % * [Price]), the savings of each account with its own return and payment, the loans (the
  app finds the payment, the duration, the rate or the amount, shows a duration in years too,
  and checks a maximum payment and a latest end), and the same project at other prices and
  dates. Presentation shows the result: where the money goes and comes from, the price of the
  loan, what costs the most, and when buying becomes cheaper than renting. Script has the text
  of the project, in English or in French, with the lines to correct, a guide and a copy
  button. A panel beside the text lists the parts, the functions and the figures by category,
  with their type and an explanation, and the names of the project with their results. A click
  inserts one, and Ctrl+/ puts lines in comments. It holds none of your accounts. Resources
  lists pages of trusted sources (Service Public, ANIL, DGFiP, Banque de France…) about real
  estate, cars and other projects: notary fees and their rate by department, taxes, prices,
  loans, running costs. A click opens the page in the browser. Escape leaves a field and keeps
  its text. Undo takes back the last changes. A right click on a project duplicates, renames or
  removes it. The example projects are gone (ProjectScript, ProjectSheet, ProjectSavings,
  LoanCalc, ProjectController, ProjectScriptEditor, ProjectLibrary, ProjectScriptPanel,
  ProjectTimeChart, ProjectGraph, ProjectUpgrade, ProjectResources, schema step 22: tables
  projects, project_lines, project_loans, project_accounts, schema step 23: column
  projects.income_cents, schema step 24: the lines and the loans become a script, component
  ActionMenu, calc_test, db_write_test, db_migration_test, tst_projectfield).
- Investments → Overview: the chart of the value has a second view, "Gain / loss". It shows the
  value minus the money invested, day by day, for the accounts and the period chosen: green
  above 0, red below. Money that you add or take out does not move the line
  (`InvestmentOverviewController::gainValues()`).
- Category rules (Cash Flow → Category rules): the list of the rules "always put this merchant
  in this category" made in an import, to change their category or remove them. A rule whose
  category is gone is marked (#249).
- The review of an import can show only the rows to check: the rows with no category, and the
  suggestions that are not sure (#250).

### Changed
- A new look for the dark and the light theme: the sidebar, the window and the cards are
  clearly apart (three planes), the borders and the secondary text have enough contrast (4.5:1
  for every text, 3:1 for the borders of inputs and buttons, checked by tst_theme.qml), and the
  primary buttons are filled with the accent colour. The palette was designed without the old
  one in view; it replaces Catppuccin Mocha and Latte. The colours of the categories stay in
  the database as they are: Theme.adapt() shows each one as its twin of the new palette, in the
  dark theme too.
- The sidebar is 264 px wide and a long label wraps to a second line instead of being cut
  ("Types et catégories de compte", "Gestion de la base de données"). Shorter French labels in
  the sidebar: Comptes, Types et catégories, Base de données, Catégories, Liste des opérations,
  Portefeuille et versements, Plafonds et objectifs. The current entry has a coloured
  background, and the actions of an open category hang from a thin line.
- A lighter style for the charts: one chart theme for every chart (new component ChartTheme),
  with no plot-area background, thin grid lines in the border colour and only the horizontal
  lines of the value axis. The lines are thinner and their dots show only under the cursor. The
  monthly gains and losses (Overview, Investments) are one bar a month, green or red by its
  sign, instead of two bars side by side. The pies are donuts with a legend (new component
  DonutChart): a thin ring with a gap between the slices, the total in the centre, and beside
  the ring the largest slices with their share (the others on one 'Others (N)' row). A click on
  a slice or a legend row shows its name, value and share in the centre. The 2-level pies of
  Account details get the gaps too. A long chart title is cut with an ellipsis instead of going
  past its card.
- Fewer default categories: 13 broad categories and 41 subcategories, in place of 15 and 65
  (doctor, pharmacy and dentist are now Care; Groceries is a subcategory of Shopping). An
  existing database keeps its categories until you choose "Use the new categories…" on the
  Categories page. A preview shows each change and the number of operations. The operations and
  the learned rules follow, your own categories stay, and the past operations of Savings and
  Investments can become internal transfers.
- A new look and a new navigation ("Orbite", first part of the redesign): a dock at the bottom
  of the window opens the sections (Home, Cash Flow, Savings, Investments, Projects,
  Transactions, Admin), and its "+" button imports a statement; the tabs under the top bar open
  the other pages of the section, and those that do not fit in the window are in the menu of a
  round "⋯" button at the right; **Ctrl+K** (or the search field of the top bar) opens any page
  by its name; a button of the top bar switches between dark and light. The sidebar, its
  actions that opened no page and the two landing pages (Transactions, Account Management) are
  gone. New palettes: dark "Orbite" (night blue-black, lavender accent, rounded panels) and
  light "Carnet" (paper, black ink buttons, serif numbers and titles in Caladea, a font that
  the app now carries (SIL Open Font License 1.1, assets/fonts/caladea), a thin ink rule above
  each section instead of a card). New components Dock, SectionTabs, TopBar, CommandPalette,
  Icon; Fonts.serif.
- The Overview in the Orbite layout: the net worth in big with its change this month and over
  12 months, the savings rate, the net worth chart by group of accounts (each group in its own
  colour), a card for each account of the net worth (balance, change this month and a small
  line of its last 12 months right after the balance: NetWorthController.accountCards), then
  the allocation, the change of each month and the years side by side.
- The Cash Flow page in the Orbite layout: a month chooser (‹ month ›); the KPIs of the month
  (balance, income, spending, 3-month average, savings rate); income and spending bars with the
  rolling 3-month average on the same chart; the spending of the month by category as bars with
  their share; each category month by month as a heat map (red above its 12-month average, blue
  below) instead of stacked bars; the biggest expenses with their date; the money flow of the
  month stays at the end.
- The drop-down lists (new component SelectBox), the text fields, the check boxes, the scroll
  bars and the menus take the colours of the theme: before, the lists stayed dark grey in the
  light theme too (Investments account list, asset dialogs…). The dialogs put a veil on the
  window behind them and fade in. The actions of an investment asset are in a ⋯ menu at the end
  of its row. The charts show short amounts on their value axis (12 k, 1,2 M), rounded bars,
  and a soft fill under the value line of the investment charts.
- Every table lights the line under the cursor, with a bar on its left edge, so that the eye
  can follow the line across the columns (`TableRow`, `Theme.rowHover`). The list of the
  Categories page does the same, so that you see which category or subcategory a button
  changes.
- The dock splits Admin in two: Accounts (the accounts, the account types and asset categories)
  and Settings (the language, the updates, the database). Cash Flow, Savings and the
  Investments Overview get a button that adds an account of their kind, and the Investments
  Overview gets a button to its categories. The form of a new account starts with the kind of
  the page, and with the type and the category that the accounts of this kind use most (else
  PEA, Livret A, CCP and the default categories); you can change them, and a change of the kind
  picks them again. After a save, the page shows the new account at once.
- The month picker of Cash Flow is one pill with round arrows, without the square boxes around
  them. A faint arrow cannot move (new PeriodStepper component, tst_periodstepper).
- The "Transactions" section leaves the dock: its pages are tabs of Cash Flow, with the
  categories (before in Accounts). With no operation yet, Cash Flow shows an "Import a
  statement" button in place of a text that sends to another section.
- The performance of each month (Investments → Monthly Performance) and the change of the net
  worth of each month (Overview) are waterfall charts: each bar starts at the level of the
  month before, green up and red down, and the last bar ends at the performance or the change
  of the period. Before, every bar started at the bottom of the chart, so a loss looked like a
  gain. On a long period only some month labels show, so they do not overlap. New component
  WaterfallChart.
- Home → Account Details: one dashboard for each kind of account. Current account: the balance,
  the income, the expenses, what is left, the internal transfers (not counted as income or
  expenses), the balance over time, the income and expenses of each month, and the categories
  (a click on one shows its subcategories). Savings account: the value against the money paid
  in, the gains, the return per year, what each year added and gained, the valuations and the
  operations. Investment account: the value, the money invested, the gains, the return, the
  lines held, the performance of each month and the last buys and sells. The preset of 7 days
  is now a choice of two dates (CurrentAccountController, PaidInChart, CategoryDonutCard,
  db_write_test).
- The edit of an operation: a calendar for the two dates, and a message when a date or an
  amount can't be read. Before, such a date was erased and such an amount became 0 ("1 234,56"
  became 1).
- The table of the import review: the name of an operation uses the free width and shows its
  beginning, and a category to choose is a plain field "Choose…" and not a dark block.
- Import of statements from the newest to the oldest: the report compares the end balance of a
  statement with the next one that the account has, and tells when a statement between the two
  is missing. A payment of each month is also recognized when the known ones are later.
- The overview of Savings is a grid of tiles of different sizes, in place of wide charts: the
  total with its line over 12 months, a donut with the share of each account, the money paid
  in, the gains and the return, then one tile for each account (balance, rate, line, gains of
  the year, and what is left before its ceiling), and the balances next to the gains per year.
  An account has the same colour on its tile, on the donut and on its line. The charts of the
  balances show six accounts, not four (SavingsPage, SavingsAccountTile, SavingsController,
  qml_test, db_write_test).
- The pages of Investments are in a menu of the dock, in place of ten tabs under the top bar:
  its entry opens them in three columns (Direct access: Overview, Explore the markets;
  Portfolio: My positions, Update, History, Portfolio vs Deposits, Asset Allocation;
  Performance: Monthly Performance, Look back, Forecast), or in one column in a narrow window.
  The pages do not change. The group shows above the title of each page, and the number of
  typed prices older than a week shows on the dock, from every page (a dot when the dock shows
  icons only). New components DockMenu and CountBadge; tst_dock.

### Fixed
- Nothing goes past the edge of a dialog or a card any more: the dialogs are centred on the
  window (before, on their page, which can be wider than the window, so in a narrow window
  their right side and their buttons were cut) and are never wider or higher than the window
  (their title wraps, their form or message scrolls, a long path breaks to the next line, as in
  the notice of a database upgrade, their buttons go to a second line), and the buttons of an
  investment asset (Buy / Sell, Operations, Rename, Remove) go to a second line in a narrow
  window instead of leaving the card.
- Settings: the Language and Theme lists show their value again (they showed an empty field):
  the box takes its index once its list is there.
- The pages follow a narrow window instead of being cut at the right edge: the buttons of a
  page header go under the title (Investments, Account types and categories, Transactions), and
  a button that is hidden when the page opens shows when it becomes visible, the KPI cards go
  to a second line and their values get a smaller font (Overview, Investments, Savings,
  Projects), the table of investment assets scrolls sideways, and on Manage Accounts the badges
  of an account and the "Add checkpoint" button stay in the card.
- A click on a button of a dialog (Cancel, Save, a chip, a date) no longer reaches the page
  under the dialog. Before, Cancel over a line of the investments closed the dialog and opened
  the page of the line. The buttons of the app now take the click for themselves
  (TapHandler.ReleaseWithinBounds), and a QML test checks the clicks, the hover and the wheel
  over a dialog.
- Overview and Savings: the money that was already on an account when its data begins is no
  longer shown as added. "Added this year", "Change this year", "This month" and "Over 12
  months" now start from the first balance of an account that begins in the period (a savings
  account opened years ago and imported this year showed its whole balance as a deposit)
  (NetWorthCalc::startCents(), calc_test, db_write_test).
- Investments: the gain in % of the money invested shows "—" when the sells gave back more than
  the buys cost. It showed a loss in % for a gain in euros (InvestmentCalc::gainPercent(),
  calc_test).
- Account details: the current balance and the balance chart follow each balance read at the
  bank (statement or valuation), with the same rules as the net worth. They used only the first
  one, so a later valuation did not count. The value of an account also counts the operations
  of the first day of a statement (AccountController, NetWorthCalc, calc_test, db_write_test).
- Overview: the spending by category compares 1 January to today with the same days of last
  year. It compared this year to date with the whole of last year (NetWorthController,
  db_write_test).
- Overview, Cash Flow and Savings: an account in dollars is converted to euros in the totals,
  with the last euro rate that the Investments page read, and the page shows this rate. Its
  amount was added as if it was in euros. With no rate yet, the totals leave the account out
  and a message names it. The card of an account shows its own currency. No new network call
  (NetWorthScope, SavedRates, RateNote, db_write_test, asset_link_test).
- Home → Account Details: an investment account showed 0 everywhere, because the page read only
  the transactions and an investment account has none. The value now comes from its assets, or
  from its valuations when it has no asset.
- A change of the amount or the date of a saved operation now moves its balance and the
  balances of the next operations, up to the next balance checkpoint. The balance before the
  first operation of the account does not change any more (#256).
- A statement that lists the newest operation first is put in the order of the dates. Before,
  the starting balance of the account could be wrong.
- The import refuses a file larger than 20 MB before it reads it (part of #175), and the import
  pages and the table of operations show the texts of a statement as plain text (part of #173).

### Docs
- ARCHITECTURE.MD § Account kinds; README.md says what the kind of an account is.
- ARCHITECTURE.MD: the new palette and the roles of the Theme names (§ Theme rule), and a new §
  Overflow rule for dialogs, rows of buttons and sidebar labels.
- ARCHITECTURE.MD: § Market data, the Yahoo Finance calls in § Network rule, the Investments
  sub-pages in § Investment assets, src/market/ and the new components in the directory map.
  README.md: the new pages, § Market data, market_test.
- ARCHITECTURE.MD (navigation, Theme rule, Overflow rule), README (the dock, Ctrl+K) and
  tools/ui-snapshots (snap.py opens each page with Ctrl+K, seed.py gives each account its kind)
  follow the new navigation.
- ARCHITECTURE.MD: SelectBox for every drop-down list (§ Drop-down lists), the sizes of the
  controls, the window palette, the veil of the dialogs and RowActionsMenu (§ Theme rule),
  MoneyAxisLabel and the fill under a value line (§ Chart style).
- README: how to import the statements of a current account, step by step.

---

## v0.3.2 — 2026-12-14

### Added
- A light theme (Settings → Theme): dark (the default, Catppuccin Mocha), light (Catppuccin
  Latte) or "System theme", which follows the setting of the computer. The choice is kept on
  this computer (QSettings `ui/theme`, the `Appearance` singleton) and the app changes its
  colours at once, charts included. In the light theme, the colours that come from the data
  (categories, accounts, KPI values) are shown as their Latte twin (`Theme.adapt()`), so they
  stay readable; the colour in the database does not change.
- Follow the assets of an investment account (Investments page, #246): add an asset (a free
  name) with its first buy, then buys and sells (date, units with up to 8 decimals, unit price,
  fees) and price updates. "Update the values" takes one date and one price for each asset
  held: type the unit price or the value of the line, and the other field follows. Each price
  is kept with its date. The table shows the units, the average cost (PRU), the latest price,
  the value and the unrealized gain of each asset; each operation can be removed (a sell of
  more units than held is refused). The page now shows real data: value against money invested,
  allocation by asset and monthly performance. The value of an account with assets is the value
  of its assets, also on the Overview. New tables investment_assets and asset_operations
  (schema step 11).

### Changed
- Every package starts with the launcher (#93). The launcher FinanceDashboard.exe
  (FinanceDashboard on Linux) is at the root of the setup, the ZIP, the AppImage, the .deb and
  the .tar.gz. It checks that each file of the app is there (app/requirements.txt), and on
  Linux the system libraries, then starts the app: an incomplete copy gives a list of what is
  missing, not a loader error. The app and its Qt are in the app folder, and the file of the
  app is FinanceDashboardApp. The Docker build has the same layout. The setup removes the files
  of the old layout when it updates an installed copy. For the portable ZIP and the .tar.gz,
  delete the old folder before you extract this version (your data is not in that folder). The
  .tar.gz starts with FinanceDashboard, not bin/FinanceDashboard.

### Docs
- ARCHITECTURE.MD: § Theme rule (the two palettes, `Appearance`, `Theme.adapt()` for the
  colours of the data, the theme of the charts). README: the theme on the Settings page.

---

## v0.3.1 — 2026-12-04

### Added
- Add an option from a drop-down list (#237): the account type and the account category of the
  account form, and the category and the subcategory of the import review rows and of the edit
  dialog of a transaction, have a last row "＋ New…". It opens a small dialog (a name, and a
  colour for a category), and the list then selects the new option; a name that is already in
  the list selects that option. In the import review, "＋ New account…" is now the last row of
  the target account list, in place of the button next to it. A category with no subcategory
  can now get its first one from the list. New components AddOptionComboBox, AddOptionPopup and
  NewOptionDialog, and new Qt Quick tests; the QML tests can import the components with their
  Theme.
- Reset the account types and the account categories (#239): the Database Management page has a
  card "Account types & categories" with "Reset to defaults" and "Remove all" for each list,
  with a confirmation. An account keeps its type (or category) when a default has that name,
  else it gets none; the status tells how many accounts changed. The default account types and
  categories are now one list (models/DefaultAccounts.h) for the first start, "Reset to Mock
  Data" and the resets.
- CI has a job "STE lint (documents)" that reports the writing of the documents (semicolons,
  long sentences, phrasal verbs) with tools/ste-lint, and does not block. CONTRIBUTING.md has
  the rules for comments, documents and messages (#115).

### Changed
- CI: the actions run on Node 24 (#88): checkout v7, setup-python v7, upload-artifact v7 and
  download-artifact v8. Dependabot also reads the composite actions of .github/actions, and it
  puts upload-artifact and download-artifact in one pull request.
- CI: the Windows packaging job no longer has the "Read version" step, whose output nothing
  used (#87).
- AppImage: make-appimage.sh downloads appimagetool 1.9.1, not the moving "continuous" build,
  and stops when the file does not have the expected SHA-256 (#100).
- The .idea/ folder (CLion settings) is no longer in the repository, so it is no longer in the
  source archives; .gitignore has no byte order mark (#96).
- Line endings (#85): every text file has LF in the repository and in each working copy, also
  on Windows (.gitattributes: `* text=auto eol=lf`). To refresh a working copy that has CRLF,
  with no local change: `git rm --cached -r -q . && git reset --hard`.
- Removed unused files and code: tools/generate_docs.py and the 512 px icons (#110), unused QML
  members (MoneyFlow.repaint(), FormRow.echoMode, FormDialog.saveEnabled, HoverPoint.xIsTime,
  #113), and unused C++ members (the table accessors of Database,
  AccountController::transactionCountForAccount(), map keys that no page reads, #112).
- Status and start-up messages have one form (#114): a failure starts with "Could not …", the
  log is "the application log", and each sentence has one instruction ("Select a category for
  this row. Then make the rule."). The French texts follow.
- Database schema version 10 (#112): the snapshots and asset_entries tables, from the first
  data model, are removed, with the code that read them. The app did not use them. If they had
  rows, the message of the upgrade gives their number, and the copy from before the upgrade
  keeps them. After the upgrade, an older version of the app cannot open the database; it can
  open the copy.

### Fixed
- Sidebar (#241): one category is open at a time. The category of the current view opens, and
  the others close; the arrow of a category opens or closes it with no change of view. Before,
  each visited category stayed open: after three pages the list was higher than the default
  window, and "Updates" and "Settings" were below its bottom edge, so the "Check now" button of
  the Updates page looked removed. In a small window, the sidebar now shows a scroll bar. New
  component Sidebar, and new Qt Quick tests.
- CI: the qmllint step fails when the qmllint build fails (#86). Before, the step had the exit
  code of tee. The job stays non-blocking.
- tools/run-static-analysis.ps1 writes its logs in UTF-8 (UTF-16LE before, with Windows
  PowerShell 5.1). It and tools/run-clang-tidy.ps1 exit with code 1 when an analyzer reports a
  warning or an error (#99).
- Docker build: the build scripts make build-docker/ and dist/ before the build, so that Docker
  does not make them as root; with HOST_UID set, the first Linux build failed (#82).
- Docker build: the build scripts take the options from .env only, and they read it as Docker
  Compose does (a comment after a value, quotes). Before, an exported TARGET built another
  variant than the one that the script checked and logged (#90).
- Docker build: the copy of the sources leaves out stage/, build-*/ and squashfs-root/ (the
  packaging output of a local build), which the QML import scan read (#92).
- The PowerShell and bash tools give the same result (#89): CHECK_REQUIREMENTS and FORCE_BUILD
  in any case ("False"), TARGET, LINK_MODE and BUILD_TYPE with their exact case, the same
  reading of the LLVM version. The .sh files have the executable bit. The Linux launcher starts
  the app when there is no requirements.txt (a local build), as the Windows launcher does.
- The launchers, the requirements.txt of a Docker build and the import page no longer name
  documents that do not exist (docs/startup.md, a section of ARCHITECTURE.MD). The error
  message of a launcher gives the address of the README (#98).

### Docs
- .env.example, README.md and the Dockerfile tell that a change of QT_BUILD_JOBS compiles the
  static Qt again (#91).
- The comments and the configuration no longer refer to the deleted docs/ folder or to sections
  of ARCHITECTURE.MD that do not exist (about 150 references, #103). Comments that did not
  match the code are corrected (#84).
- CI-CD.md matches the pipeline (#108): which jobs install Qt and read the version, where each
  package gets its name, what the AppImage and the Docker build add to the install tree, the 20
  s of the Linux start test, what a blocking linter needs, and what macOS or an older Linux
  image needs.
- The release notes tell that the portable ZIP writes its settings to the registry (#95).
  Before, they told that the app wrote only the database outside its folder.
- PROJECT.md describes the data model of the app (one row for each transaction, from imported
  statements) and its pages: Transactions and Admin replace the "Data Entry / Reports" page
  that never existed (#109).
- The backlog of TODO.md is in the issue tracker (#246 to #259); TODO.md points to it (#107).

---

## v0.3.0 — 2026-11-07 — Net worth and privacy

Net worth and privacy release. The import removes every bank identifier before it saves or
shows a row, the old identifiers are cleaned from existing databases, and the log shows no
statement data. Each account can be part of the net worth, and the moves of money between these
accounts are internal transfers, not income or spending. The investment accounts get
valuations. Overview, Cash Flow and Savings show real data, with a yearly summary on the
Overview. The app is available in French, a new database has more default categories, the
categories can be reset, and an account can be created from the import review.

### Added
- Privacy: the import removes every bank identifier from each row before it saves it or shows
  it: IBAN, BIC, account and card numbers (also partial or masked), bank references, mandate
  and creditor ids, client code and holder name. A removed value shows as "•••" ("Card payment
  •••: SAMPLE STORE"). Merchant and counterparty names stay. The bank reference stays in memory
  for the fingerprint, and only its SHA-256 is stored. The import log shows no identifier
  either. A shared `StatementSanitizer` does it for every import template (#202).
- Account tags and clean-up of the existing data (#203, #204): the import recognizes the
  account of a statement with a tag of one byte (a slow hash of the IBAN that many bank
  accounts share), in place of a hash that could give the IBAN back. A tag can be on two
  accounts; the import then lets you pick. The accounts page shows whether an account is
  linked, with "Forget link". Schema step 7 removes the old account hashes, the card numbers,
  IBANs and bank references from the stored names and descriptions, the file names from the
  automatic balance notes and the category rules that hold an identifier, in the database and
  in its copy, with secure_delete and a VACUUM. The review shows only the end of the client
  code, account number and IBAN.
- Net worth scope (#206): each account has a "Part of my net worth" check box (on by default)
  in its dialog, and the accounts outside the net worth show a badge. A move between two
  accounts of the net worth will not count as income or spending. Schema step 8 adds the flag,
  on for every existing account.
- Internal transfers (#207): a new page, Transactions → Internal Transfers, suggests the moves
  of money between two accounts of the net worth (a debit and a credit of the same amount, 3
  days apart or less, found without any bank identifier). Confirm or refuse each one, or all at
  once; cancel a confirmed transfer. On the transactions page, "✎ Edit" can mark one row as an
  internal transfer, and these rows show "⇄ Internal transfer" in place of a category. Schema
  step 9 stores the answer.
- Value of the investment accounts (#208): on an account of the "Investments" category (or of
  type PEA, CTO or Assurance Vie), a balance checkpoint is a valuation ("＋ Add valuation"). The
  value at a date is the last valuation plus the deposits and withdrawals after it; the rest of
  the change is the gain or loss of the period. The same calculation gives the value of every
  account for the net worth pages.
- Yearly summary on the Overview (#212): this year (to date) against the 2 years before —
  income, spending, savings, savings rate, gains and other changes, change of the net worth and
  the net worth at the end — and the spending by category, this year against last year. Savings
  + gains = change of the net worth.
- Category resets in Database Management (#228): "Reset to defaults" replaces every category
  with the default ones, and "Remove all" deletes them all, to build your own list. The
  accounts and the transactions stay: a transaction keeps its category when a category of the
  same name still exists, else it becomes uncategorized; the learned rules of a removed
  category are deleted.
- French (#230): a new Settings page has the language of the app — System language (French when
  your computer is in French), English or Français. The change is immediate. Every page, dialog
  and message is translated, dates and numbers follow the language (month names, decimal
  comma), and a new database gets its default categories and account categories in that
  language. A new test (translations_test) fails when a text has no French translation.
- Create an account from the import review (#232): when no account fits the statement, "＋ New
  account" next to the target account opens the account form (name, type, category, currency,
  notes, part of the net worth). The new account becomes the target of the import, and saving
  the import links the statement to it.

### Changed
- The Overview shows real data (#209): the net worth today, its change this month and over 12
  months, the savings rate of the month (without the internal transfers), the net worth of the
  last 12 months by group of accounts (day-to-day, savings, investments), the allocation today
  and the change of each month. It reads the data again each time the page is shown. The [MOCK]
  badge is gone from this page.
- Cash Flow shows real data (#210): income and spending of the last 12 months, the 3-month
  average, the money flow, the spending by category and the biggest expenses of a month, from
  the accounts of the net worth. The internal transfers are left out: a transfer to the Livret
  A is not spending. The categories are your own (the stacked bars show the 5 with the most
  spending, then "Other"). The [MOCK] badge is gone from this page.
- Savings shows real data (#211): the savings accounts of the net worth (category "Savings", or
  a type such as Livret A, LDDS, LEP, PEL), their total, what was added and the interest of
  this year, the balance of each account over 12 months, the progress toward the ceiling of
  each regulated account (Livret A 22 950 €, LDDS 12 000 €, …) and the interest of the last 3
  years (the credits that say "interest" or "intérêts"). The [MOCK] badge is gone from this
  page.
- More default categories (#226): a new database starts with 15 categories and their
  subcategories — Income (salary, bonus, freelance, social benefits, refunds, interest,
  dividends, gifts received), Housing, Groceries, Utilities, Subscriptions (streaming, music,
  software and cloud, press, sport and gym), Transport, Health, Leisure, Shopping, Children and
  education, Investments (stocks and ETFs, life insurance, retirement savings, real estate,
  crypto), Transfers, Taxes and fees, Gifts and donations, Other. Each subcategory has a shade
  of the colour of its category. An existing database keeps its categories.

### Fixed
- The application log no longer shows statement data (#205): the upgrade steps and the import
  log ids and counts, not the descriptions, labels, rule patterns or account names. The tests
  capture the log and check it.
- The mouse wheel over a wide table scrolls the page again (#224): the import review, the
  transactions page and the account history. A sideways wheel (Shift + wheel, touchpad) still
  scrolls the table. New Qt Quick test (qml_test).

---

## v0.2.3 — 2026-10-29 — User interface

User interface release. The charts give their values: pie slices are clickable, the bar and
point tooltips are shown in full, the day appears on the daily balance chart, and the theme
outlines are gone. The tables of the import review and of the transactions scroll at the
default window size. A review survives a visit to another page, and the account dialogs keep
their values and delete the right account. Projects reads French numbers. ARCHITECTURE.MD and
README.md are rewritten, every QML colour comes from one Theme, and qmllint reports no warning.

### Changed
- QML colours: every colour of the QML comes from a `Theme` singleton
  (`qml/components/Theme.qml`, `Theme.<name>`): the 14 colours of the Catppuccin Mocha palette
  under their palette names, 10 colours outside the palette named by their use, and 3 area
  fills. The 448 hex literals of the pages and components are gone. The app looks the same: the
  colour values do not change (#79).

### Fixed
- Pie and donut charts: a click on a slice now shows its details. Each `PieSeries` sets
  `selectable: true`; without it Qt Graphs emits no `clicked` signal. The 2-level pies of
  Account Details are one `GraphsView` with two `PieSeries` again, and the ring and the slice
  of a click come from the position of the press, because the Qt Graphs 6.10 hit test ignores
  `holeSize`. The subcategory ring starts 0.03 outside the category ring, as intended, instead
  of under it (#57).
- Overview, net worth chart: the hover lines on the layer borders are no longer drawn in the
  green of the theme. They have the colour of their layer, and so have the markers and the
  tooltip titles (#58).
- Bar charts: the hover tooltip of every bar is shown in full. Before, the tooltip of a stacked
  segment was drawn under the segments above it, and the tooltip of the tallest bars was cut at
  the top of the chart. `HoverBar` shows a `ToolTip`, drawn in the overlay of the window (#59).
- Account Details, balance chart: the Y-axis "Auto" / "From 0" toggle now changes the axis.
  "Auto" fits the axis to the balances (10 % of the range on each side); before, it started at
  0 for an account that is never negative, as "From 0" does. "From 0" includes 0: it starts the
  axis at 0 for a positive account and ends it at 0 for a negative account. An account that is
  always negative now shows its line with both settings (#65).
- Import Transactions: a visit to another page during a review no longer loses it. The page is
  loaded the first time it is shown and is then kept; "Done" on the import report starts the
  next import at step 1. The target account is kept by its id, so an account added or removed
  on another page meanwhile does not change the account that Save writes to (#64).
- Manage Accounts, account dialog: an edit keeps a currency that is not in the list, instead of
  saving EUR. A type, category or currency that is not in its list (removed, or unknown) is
  shown in its box as "<value> (kept)", and Save keeps it; an empty category shows "(none)"
  (#63).
- Import review and account Transactions tables: every column can be reached at the default
  window size (1280 px). Before, the RULE and KEEP columns of the import review and the Edit
  button of the Transactions table were cut off. The header and the rows scroll horizontally
  when the columns are wider than the card, with a visible scroll bar, and fill the card when
  it is wider. The column-width handles of the import review still drag in the scroll area
  (#60, #61).
- Requirement check (`tools/check-requirements.sh` / `.ps1`): a `QT_VERSION` below 6.10 now
  fails, as `CMakeLists.txt` requires (`qt_standard_project_setup(REQUIRES 6.10)`). Before, 6.8
  and 6.9 passed the check, and the Docker build then stopped at configure. `README.md`,
  `CI-CD.md` and `ci.yml` now say Qt 6.10+ (#81).
- qmllint: the project target (`FinanceDashboard_qmllint`) reports no warning (21 before).
  `ImportSnapshotPage.qml` and `InvestmentsPage.qml` declare `pragma ComponentBehavior: Bound`,
  the sidebar delegate of `Main.qml` reads its `modelData` through its id and sizes its line
  with `Layout.preferredHeight`, and the checkpoint list of Manage Accounts no longer uses a
  comma expression (#70).
- Projects: the number fields read French input ("3,5", "40 000") and refuse anything else with
  a message. Before, "3,5" was read as 3, "40 000" as 40 and "40k" as 40, without a message.
  The New project dialog stays open and tells which value is wrong, also for a target of 0 or a
  month count outside 1 to 1200, which closed it with no project before (`addProject()` now
  returns whether it added the project). After an edit, the loan-rate field shows the rate that
  applies, and it follows the rate when it changes (#75, #66).
- Database Management: "Delete account" deletes the account that its dialog names. Before, it
  deleted the account at the same position in the list, so another account when the list
  changed while the dialog was open. The two clean-up dialogs keep the account id, and they
  open only for a valid account (with no account, they threw a TypeError). Import: "Choose file
  & Import" is disabled when no statement template exists (#67, #68).
- Account Details, balance chart: the axis shows the day ("02 Oct") when the range shown is
  about three months or less, and the month ("Oct 26") above. Before, every tick of a 7-day or
  1-month range read the same month. The tooltips of this chart show the day too ("02 Oct
  2026"): `HoverPoint` has a `dateFormat` property, and the monthly charts keep "MMM yyyy"
  (#73).
- Line and area charts: the hover tooltip of a point is drawn over the markers of the other
  points and series. Before, a marker created after the point (on Overview, the Savings and
  Trading markers above a Checking point) was drawn over its tooltip. `HoverPoint` shows a
  `ToolTip`, drawn in the overlay of the window, as `HoverBar` does (#74).
- Cash Flow, "Category spending across months": each bar set takes its label and colour from
  the category of `CashFlowController` that gives its values, instead of names and colours
  written in the QML. A change of the order of the categories in C++ can no longer mislabel the
  bars and their tooltips (#72).
- Manage Accounts: the "×" of a hash and of a balance checkpoint is a `GhostButton` with the
  red hover of the other remove buttons, instead of a bare text. Removing a hash asks first,
  because the import then no longer picks the account by itself; the dialog keeps the account
  id and the hash, so it removes that hash even if the list changes (#78).
- Account Details no longer logs "Unable to assign [undefined] to bool" (8 times on an empty
  database) when an account has no category breakdown: the visibility of the pies is always a
  boolean (#76). The Cash Flow chart titles read the label of the selected month through a
  guarded `selectedMonthLabel` (#69).
- Bar and pie charts: no mint outline around each bar and slice. The bars of `HoverBar` and the
  pie slices get an outline of their own colour, instead of the outline colour of the default
  theme (#71).
- Hashes and import logs use the fixed-pitch font of the system (`Fonts.monospace`, from
  `QFontDatabase::FixedFont`), instead of `font.family: "monospace"`, a family that Windows
  does not have, so it could show them in a proportional font (#77).

### Docs
- README.md: the Run and Tests steps work on Windows (the Qt `bin` folder on `PATH`, and `ctest
  -C Release` with the Visual Studio generator), with a Linux test example. The Docker section
  gives the bash options next to the PowerShell ones, says that a static build is still the
  launcher, `app/` and `app/requirements.txt`, and lists the system libraries that a Linux
  build needs. The project layout describes the tests folder as it is (#104, #94).
- ARCHITECTURE.MD is a standalone document: no `docs/` folder and no dead link (#102). It adds
  a directory map, the steps to add a page, and the known Qt Graphs behaviour of this project
  (from the deleted `docs/charting-gotchas.md`, updated with #57, #58 and #59). Its rules are
  in ASD-STE100 (short sentences, one instruction each, no semicolons): `ste-lint.py` finds no
  hard violation (19 before) (#105).

---

## v0.2.2 — 2026-10-27 — Import and calculations

Import and calculations release. Amounts are rounded to the cent, and the reconciliation adds
whole cents. An account hash belongs to one account, and an 8- or 11-character BIC gives one
hash. The category suggestions are the same in every run, short merchant names keep their own
key, the stored rules follow the new keys, and the app computes the suggestions in a worker
thread. Also includes fixes of the statement import, renames that reach every row, a Reset
Database that stays empty, status colors, and the Test app with its pre-release channels and
the update from inside the app.

### Added
- A Test app, "Finance Dashboard Test" (`cmake -DFD_APP_IDENTITY=test`), for the experimental
  and preprod builds. It installs and runs next to the prod app, with its own data folder and
  settings, its own Windows setup identity (AppId, install folder, Start menu folder, uninstall
  entry) and Linux desktop entry, an icon with an orange "TEST" band, and "(Test)" in the
  window title. The title of the start-up error window ends with the name of the app: "Can't
  start — Finance Dashboard" (before, "Finance Dashboard — can't start"). Its packages are the
  Windows setup and ZIP, and the AppImage. CI builds them, tests that the two Windows setups
  install side by side and uninstall one at a time, and checks that the Test AppImage keeps its
  data in its own folder (#130).
- The Test app: "Copy my prod database" on the Database Management page replaces the Test data
  with a copy of the prod database, after a confirmation, so that a new version and its
  database upgrade can be tried on the real data. The prod database is only read (SQLite can
  leave its -wal and -shm files next to it). The Test data from before is kept in a file next
  to the Test database. An older copy is upgraded, with its backup copy and the upgrade report.
  A copy with a newer schema is refused, and a copy that does not open is kept while the Test
  data comes back. The Test database is not replaced while another window of the Test app uses
  it. The page scrolls when it is higher than the window (#130).
- Release channels: CI publishes the Test app as GitHub pre-releases. Each push to develop, and
  each run of a pull request with the label "experimental", publishes an experimental build
  (v0.2.2-exp.<run>, v0.2.2-exp.<run>.pr<number>); each push to a release branch publishes a
  release candidate (v0.2.2-rc.<run>). <run> is the run number of the CI workflow, so the
  versions of a channel sort in build order. The version suffix goes into the version of the
  app, the setup and the file names. CI keeps the 10 newest experimental pre-releases, and the
  release of a version deletes its release candidates (#129).
- Updates: at each start, the app asks GitHub for the list of releases and tells in a banner
  when a newer version of its channel exists. The new Updates page (ADMIN) shows the version of
  the app, the versions of the channel with their notes and release pages, a "Check now" button
  and the setting that turns the check off. The prod app follows the releases; the Test app
  follows Experimental (-exp and -rc) or Preprod (-rc). "Install" (in the banner or on the
  page) installs the newest version: the app downloads it from GitHub, with SHA256SUMS.txt, and
  checks its SHA-256. With the setup, "Install and restart" then runs the setup with a progress
  window: the setup closes the app, installs the new version and opens it (a copy "for all
  users" asks for administrator rights first). With the AppImage, the app replaces its file,
  and "Restart now" opens the new version. Nothing is downloaded or restarted without a click.
  The portable ZIP, the .deb and the .tar.gz update by hand: the page gives the steps. GitHub
  sees the internet address of the computer and the version of the app: the app sends no token,
  no cookie and no data, and English as the language. Without a network, when GitHub does not
  answer in time, or when GitHub refuses the call, the page tells why. The QML engine loads
  nothing from the network, the notes of a version are shown without their images, and the page
  opens the pages of the project on GitHub only. The check and the download use HTTPS: CI
  checks that the packages have the TLS backend of Qt, and on Linux they use the OpenSSL 3 of
  the system (the .deb depends on libssl3t64 | libssl3 and ca-certificates). CI also checks
  that the setup closes the running app, updates it and starts it again, in both install modes.
  The Docker build ships the TLS plugins and builds its static Linux Qt with OpenSSL (#117).

### Changed
- The Git history on GitHub was rewritten on 2026-10-20 at 06:39 UTC to remove personal data. A
  clone made before that time still has the old history: delete it and clone the repository
  again.
- Release flow: when a `release/x.y.z` branch is pushed, CI opens a pull request that opens the
  next version on `develop` (`version.py cut`), so `develop` takes changes again while the
  release branch is tested; `version.py uncut` undoes it when a release branch is dropped. On
  `develop`, the version of the release branch stays undated ("release in progress"); the
  release branch dates it just before its merge into `main`. The back-merge is now a merge of
  `main` into a branch from `develop`, made by `tools/release_flow.py`, which renders
  `version.md` again when it conflicts. The Changelog job runs the new tests of the tools
  (`tools/test_version.py`). It refuses a pull request into `main` with an undated version, and
  a pull request into `develop` that changes the version of a release branch, or that comes
  before the pull request that opens the next version or before the back-merge.
  `CONTRIBUTING.md` tells when a whole stack can be merged at once (#131).

### Fixed
- Statement import: the "Prénom Nom" line gives the account holder name again. The accent in
  the code was read as two Latin-1 characters, so the name was always "—" (#43).
- Statement import: when the amount of the start balance line cannot be read, the end balance
  line no longer becomes the start balance, and the reconciliation no longer counts the unread
  balance as 0: no false gap and no adjustment row (#44).
- Statement import: a CSV file saved as Windows-1252 (for example by a spreadsheet) is read.
  Before, "€" and the accented letters broke the balances and the holder name. A UTF-8 file
  with a few bad bytes stays UTF-8 (the bad bytes show as "�"), and a UTF-16 file with a byte
  order mark is read. The import log warns in each case. If you imported a Windows-1252 file
  before, a new import of the same file can add its rows that have no bank reference again:
  their description changed (#45).
- Statement import: the reference block of a description is the run of reference lines at its
  end ("Internal ref.: …", "End-to-end ref.: …"). So a "ref" in the free text ("Rent for March,
  ref: APT12") stays in the transaction name, and a description with only reference lines gets
  its first line as the name instead of an empty name. Rows saved before keep their name (#46).
- Status messages: a failure shows in red and a warning in amber, no longer in green, and a
  failure stays until the next message. A new message stays for the whole delay: one timer for
  each page controller, instead of one timer for each message (#54).
- Import: when the save fails, the page stays on the review step with a red message. "Import
  another file" no longer shows the report of the earlier import (#39).
- Import: "Auto-filled N of M" counts only the rows whose category the predictor filled, not
  the categories picked by hand. A subcategory picked by hand keeps the row in the count (#53).
- A rename of a category, a subcategory, an account type or an account category now reaches the
  transactions, the category rules and the accounts that use the name, in one SQL transaction.
  Before, they kept the old name and lost their colour, and the predictor kept the old name. A
  rename to a name that exists (in any case) is refused with a message, and the Account Types &
  Categories page now shows the status messages (#34).
- A null text from C++ in an optional column (the type, the category and the notes of an
  account, the note of a balance checkpoint) is now written as an empty string. Before, it
  failed the write with "NOT NULL constraint failed". The database now refuses an empty name,
  currency, account hash or hash source, and an invalid checkpoint date, before any write, with
  a message (#125).
- "Reset Database" now stays empty: the default categories, account types, account categories
  and demo accounts no longer come back at the next start, or when a page opens after the
  reset. A new settings table of the database records that its defaults were written. The
  defaults and this record are written in one SQL transaction: if a write fails, nothing is
  written, and the next start tries again. The upgrade to schema version 3 records the defaults
  of a database that has data: the category defaults when it has categories, the account
  defaults when it has accounts, account types or account categories. A database that a reset
  emptied before this version gets the defaults one more time, at the first start after the
  upgrade: reset it again to empty it. After the upgrade, v0.2.1 cannot open the database ("a
  newer version of the app saved the file"); it can open the copy that the upgrade saves next
  to the file (#37).
- "Reset to Mock Data" now writes the sample transactions: the code looked for the demo account
  by a name with an em dash in QLatin1String, which never matched. A write that fails now shows
  an error instead of a success (#38).
- Accounts: after "Reset Database", "Add" in the account dialog saves the account without a
  type, and the dialog tells that there is no account type. Before, nothing happened: the empty
  list of types gave a TypeError. An edit of an account whose type or category is not in the
  list keeps it, instead of giving it the first type (#62).
- Account History: the balance replays the transactions in booking order (the confirmation
  date), the order of the bank's own balance. A card payment made before the statement start
  and booked after it no longer moves the start of the line: the current balance is right
  (#36).
- Projects page: with no monthly contribution, "Projected Completion" says "Never" instead of
  the current month, and the save-vs-borrow text no longer says "~0 more months". With no gap,
  the text says that there is no gap, instead of the gap of a 10 000 € sample loan (the loan
  scenarios still borrow that sample amount). "Still Needed" is 0, not a negative amount, when
  the earmarked amount is above the target. A contribution below half a cent counts as none, a
  completion after 100 years shows "Never", and a new project with an amount that is not a
  number or a target date after 100 years is refused (#41).
- Cash Flow page (mock data): in a month where the spending is more than the income, the money
  flow gets an "Overspend" input (taken from the savings), so its two sides have the same
  total. Before, the savings output went to 0, and the outputs were more than the inputs (#42).
- Cash Flow page (mock data): the 3-month average line starts at the third month. Before, its
  first two points were the averages of one and two months (#56).
- Investments page (mock data): the monthly performance leaves out the deposit of the month.
  Before, the 250 € deposit counted as a gain: the second month showed 4.95 % instead of 2.48 %
  (#56).
- Money: an amount is rounded to cents before its sign is set, so a very small negative value
  shows "0,00 €", not "-0,00 €". NaN and an infinity show "—" (before, they reached a
  conversion with undefined behaviour). The pages of one account (transactions, balance
  checkpoints, balance history and its chart, category totals) show the amounts of a USD
  account in $, not in €; the other pages keep the currency of the app (#48).
- Database: a failed BEGIN or COMMIT is no longer ignored. "Reset Database", the save of a
  snapshot and the removal of a category or an account fail with a message when their SQL
  transaction cannot start or commit. Before, a failed commit counted as a success, and a reset
  without its transaction committed each table drop on its own. The table classes check that
  each statement is prepared and log the error of SQLite, instead of a misleading "Parameter
  count mismatch". The results of the WAL, secure_delete and checkpoint PRAGMAs are logged
  (#49).
- Windows: `FinanceDashboard.exe` has its icon (Explorer, the shortcuts, the taskbar), and the
  window shows the app icon on Windows and Linux. Before, only the setup had the icon (#111).
- Import: the start check of the reconciliation takes the last saved row in booking order (the
  confirmation date, else the operation date), as the balance history does. Before, it took the
  row with the latest operation date: a card payment made before the start of a statement but
  booked after it gave a false gap (#133).
- Amounts: the reconciliation of an import compares whole cents, so a gap of one cent is a gap.
  Before, it compared doubles with a tolerance of 0.01: start 0.00, 0.10 and 0.20 in, 0.31
  declared at the end gave "End balance OK". The adjustment row is the exact gap, and the
  import report, the balance history and the category totals add whole cents too. The app
  rounds each amount to the cent before it writes it, and the upgrade to schema version 4
  rounds the stored amounts (the upgrade message tells how many rows changed; the copy from
  before the upgrade keeps the old values). An amount that is not a number or is larger than
  10^13 is refused: in a statement, in the transaction and checkpoint dialogs, and in the
  database (#33).
- Account hashes: a hash belongs to one account, and it is stored in lower case. The import
  suggests the account that has the hash of the statement. When you save the statement to
  another account (or click "Link this account"), the hash moves to that account, and the next
  import suggests it; the review screen tells it before the save. Before, a hash typed in upper
  case was not found (the save added a second link), and after one wrong link the import kept
  suggesting the first account. A typed hash must be 64 hexadecimal characters that no other
  account has: the message names that account. The upgrade to schema version 5 keeps the most
  recent link of each hash and tells how many links it removed (#47).
- Account hashes: the BIC is used on 11 characters, so an 8-character BIC (`PSSTFRPP`) and the
  same BIC on 11 characters (`PSSTFRPPXXX`) give one hash. Before, a change of the export
  format unlinked the account, and the import no longer suggested it. The app keeps no IBAN or
  BIC, so it cannot compute the stored hashes again: the import also tries the hash of an
  8-character BIC from before this change, and the save (or "Link this account") replaces it
  with the new one. When another account has that old hash, the review screen tells it before
  the save. The header of `AccountHashing.h` tells what the hash is for (the grouping of the
  statements of one account, and the suggestion) and its limit: it is not a security feature.
  The comments and the Accounts page no longer call the decision not to keep account numbers a
  "security decision" (#50).
- Category prediction: the same data gives the same suggestion in every run. Before, a tie (as
  many "Transport" as "Leisure" rows for "SNCF CONNECT", two known labels equally close, equal
  neighbours) went to the label that the hash order of the run gave first, so the suggestion
  could change at each start. Now a tie goes to the label of the most recent row, in every rung
  of the predictor, and two rules of the same rank that both match give the category of the
  rule made last (#51).
- Category prediction: short merchant names keep their own key. "Card payment 1234: H&M",
  "C&A", "AS24" and "O2" all gave the key "CARD PAYMENT", so they shared their suggestions and
  their rules: after two H&M rows in "Shopping / Clothes", AS24 (fuel) and O2 (telecom) got
  "Shopping / Clothes" in green. A label with only generic words ("VIREMENT EN VOTRE FAVEUR")
  now gets no key: no suggestion, and no rule. A reference ("Internal ref.: …", a UUID) is not
  a name either. The upgrade to schema version 6 normalizes the patterns of the stored category
  rules again: a rule whose label had only generic words (such as "CARD PAYMENT") is removed;
  rules that get one label merge into the newer one when they give one category, and are
  removed when they give different categories ("TRANSFER TO JOHN DOE" for the rent and
  "RECEIVED FROM JOHN DOE" for a refund are both "JOHN DOE" now, and one rule cannot give two
  categories). The upgrade message tells how many. Note: a key has no direction words now, so a
  rule covers both directions of a transfer (a rule for "Transfer to JOHN DOE" also applies to
  "Payment received from JOHN DOE"): check the suggestions for the transfers from a person who
  has a rule (#40).
- Category prediction: ligatures are folded ("CŒUR BŒUF" is "COEUR BOEUF"), and month names
  ("MARS CARREFOUR", "RENT MARCH"), masked card numbers ("XXXXXXXXXXXX4972") and the English
  boilerplate of the Sumeria export ("Payment received from", "Transfer to", "Direct debit")
  are no longer part of the merchant key. A month name stays the name of a label that has no
  other one ("MARS", "APRIL"), and a month next to a day or a year ("05 MARS", "MARS 2026") is
  a date. Before, "RECEIVED FROM JOHN DOE" was close enough to "…JOHN SMITH" to get its
  category (#55).
- Import: the category suggestions are computed in a worker thread. With a large history, the
  training and the scoring of a statement took seconds on the interface thread (about 0.4 s to
  train and 0.8 s to score 200 rows with 10 000 categorized rows, on test data), at each import
  and at each "＋" rule: the window froze. Now the rows show at once, "The app calculates the
  category suggestions…" tells that the suggestions come, and Save waits for them. A category
  picked or a name changed during the computation stays the choice of the user, also when the
  suggestions come while you type a name. A new computation (another file, a new rule) stops
  the older one: five quick "＋" clicks cost one computation, not five (#52).

---

## v0.2.1 — 2026-10-19 — Stabilization

Stabilization release. A statement import is saved once and in one SQL transaction, the
database has schema versions with a copy before each upgrade, and CI builds and publishes the
app again: a Windows setup and portable ZIP, a Linux AppImage, .deb and archive. Also includes
the Account Details pages and the documentation pass that started this version.

### Added
- `TODO.md` — standing backlog of known limitations, bugs, and cleanups found during a full
  file-by-file review, split out of what used to be `ARCHITECTURE.MD`'s "Known Limitations /
  TODOs" section.
- `version.md` (this file) — top-level changelog, replacing the ad-hoc "Feature pass — ..."
  narrative headers that used to accumulate at the top of `ARCHITECTURE.MD`.
- `tools/generate_docs.py` — writes a file and module listing, with the descriptions of the
  `@brief`-style header comments, to `docs/generated/source-tree.md`. CI does not run it.
- **Account Details — balance chart time-range + Y-axis controls.** Time range presets (`7D` /
  `1M` / `6M` / `1Y` / `From start` / `Custom`, rolling from the account's own last transaction
  date, `Custom` via plain `yyyy-MM-dd` fields) plus a Y-axis scale toggle: "Auto" (existing
  tight-fit behavior) vs. "From 0" (pins the axis minimum to 0).
- **Account Details — "Income by category" / "Expenses by category" pies.** Two new 2-level
  nested pie charts — category ring (inner) + subcategory ring (outer), each ring its own
  `PieSeries` in its own `GraphsView` stacked via `anchors.fill` (not Qt Graphs' native
  `PieSlice` sub-slice feature — turned out to render the opposite ring order needed; and not
  two `PieSeries` sharing one `GraphsView` either — that made `onClicked` stop firing on both
  rings). Both rings' slices show labels. A click on a slice is meant to show "Category —" /
  "Subcategory —" + amount + percentage, but the slices do not get clicks yet (#57).
  Income/expense is derived per-transaction from credit/debit, not a tag on `Category`. Backed
  by the new `AccountController::accountCategoryBreakdown(accountIndex)`.
- **Category prediction on statement import** — imported rows now arrive with a suggested
  category/subcategory and a real confidence score, learned from the user's own already-
  categorized transactions. No trained model and nothing persisted but the user's rules: a
  four-rung cascade (user rule → exact merchant key → fuzzy key → TF-IDF k-NN over word tokens
  and character trigrams), plus sign gating and a monthly-recurrence boost. Confidence is
  calibrated to the review screen's existing badge thresholds — a merchant seen once scores
  0.67 (amber), twice 0.80 (green) — and drops back automatically when the user recategorizes.
  New `src/predict/LabelNormalizer.{h,cpp}` (merchant-key normalization — the step most of the
  accuracy actually comes from) and `src/predict/CategoryPredictor.{h,cpp}`. Fulfils
  `PROJECT.md` § Category System — Prediction.
- **`category_rules` table + `Data::CategoryRule`** — user-authored "always categorize labels
  like X as Y" rules, the top rung of the cascade and the fastest-learning path in the system
  (one click, permanent). `src/db/tables/CategoryRulesTable.{h,cpp}` plus
  `Database::loadCategoryRules()` / `addCategoryRule()` (upsert, so re-teaching replaces rather
  than stacks) / `removeCategoryRule()`. A category-only rule (no subcategory) saves correctly.
- **Import review screen — RULE column and confidence tooltips.** A `＋` per row teaches a rule
  from that row's merchant key and current category, then re-scores the whole statement so
  every other row for the same merchant snaps to it immediately. Hovering the CONFIDENCE badge
  explains *why* the predictor picked that category ("Categorized "EDF" as Utilities in 3 of 3
  previous transactions"). The line above the table is now a live "auto-filled N of M rows"
  summary (`SnapshotImportController::predictionInfo`) instead of the "no model exists yet"
  placeholder.
- **`SnapshotImportController::evaluatePredictor()`** — leave-one-out accuracy of the predictor
  over the user's own categorized transactions (coverage, category/pair accuracy, mean
  confidence, per-rung breakdown), so the tuning constants can be checked against real data
  instead of argued about. Backed by `Predict::CategoryPredictor::evaluate()`.
- **`TransactionsTable::allCategorized()` / `Database::allCategorizedTransactions()`** — every
  categorized transaction across every account, oldest first; the predictor's training set.
  Deliberately ignores account boundaries.
- **`tools/predictor_selftest.cpp`** — sanity tests for `src/predict/`, covering normalization,
  each cascade rung, sign gating, recurrence, subcategory ambiguity and the evaluator. It runs
  with the other tests (`tests/CMakeLists.txt`, below).
- Full CI/CD pipeline on GitHub Actions (`.github/workflows/ci.yml`, documented in `CI-CD.md`).
  Every pull request, and every push to `main`, `develop`, `release/**` and `hotfix/**`, builds
  and packages the app on Windows and Linux and runs the tests and linters as independent,
  individually re-runnable jobs. The project follows gitflow: merging a `release/*` or
  `hotfix/*` branch into `main` publishes a GitHub release and its tag, once every blocking job
  (including Tests and Changelog) is green, and CI then opens a pull request that merges `main`
  back into `develop`, opens the next version and starts CI on that pull request. Releases wait
  in a queue, one at a time, and a re-run of the release job finishes what an earlier run
  started without publishing twice. CI never commits to `main`. Ships a Windows setup (`.exe`,
  made with Inno Setup: it asks "for me only" or "for all users", and the setup of a newer
  version updates an installed copy in place) and portable `.zip`, a Linux `.AppImage`, `.deb`
  and portable `.tar.gz`, source archives and `SHA256SUMS.txt` — none of which need Qt
  installed on the target machine.
- `version.json` + `tools/version.py` — the version and the changelog are now one
  machine-readable file. `CMakeLists.txt` reads `current` straight into `project(... VERSION
  ...)`, so the build, the installer file names, the release tag and the app's own
  `setApplicationVersion()` can no longer disagree. `version.md` is generated from it
  (`version.py render`); log a change with `version.py add <Section> "<text>"`. Only the
  current version can be in progress: `bump` renames an in-progress version instead of adding a
  second one, `add` refuses a released version, and `check --base origin/main` refuses any
  change to a version that is released on `main`.
- Self-contained deployment via `qt_generate_deploy_qml_app_script()` — `cmake --install` now
  produces a directory that runs on a machine with no Qt, and every package is cut from that
  one tree. Plus `packaging/` (generated app icon, `.desktop` entry, AppStream metadata,
  AppImage and `.deb` build scripts) and `LICENSE` (MIT), which doubles as the setup's licence
  page. The QML module builds into `<build>/qml/FinanceDashboard/` (`QT_QML_OUTPUT_DIRECTORY`),
  so it no longer takes the path of the Linux executable, which made the Linux link fail.
- `tests/CMakeLists.txt` — CTest targets (`cmake -DFD_BUILD_TESTS=ON`, then `ctest`) that CI
  runs on every push: `predictor_selftest` (above), and the two Qt Test suites below. Partially
  clears `TODO.md`'s "no tests" item. `tests/import_save_test.cpp` (Qt Test) runs the
  statement-import save path end to end on a temporary database: rows without a category,
  subcategory or date, the reconciliation adjustment row, a category-only rule, a failed save
  and its retry. The app and the tests compile the same core sources (`FD_CORE_SOURCES`), and
  `cmake --build build --target fd_tests` builds every test. `tests/db_migration_test.cpp` (Qt
  Test) opens databases built the way older versions left them and checks each migration step.
- **Docker build — build the app on any machine with only Docker installed.** `compose.yaml` +
  `.env` (options documented in `.env.example`: `TARGET` = `windows`/`linux`, `LINK_MODE` =
  `shared`/`static`, `BUILD_TYPE`, `QT_VERSION`, `LLVM_MINGW_VERSION`, job counts) +
  `docker/Dockerfile` (multi-stage toolchain image, one per target × link mode) +
  `docker/scripts/` (in-container build, packaging and static-Qt-from-source scripts) +
  `tools/docker-build.ps1`/`.sh` one-command wrappers. Windows is cross-compiled with
  llvm-mingw 17.0.6 (clang) against Qt's prebuilt `win64_llvm_mingw` 6.11.1; output goes to
  `dist/<target>-<mode>-<build type>/` (launcher + `app/` with exe + DLLs/plugins/qml for
  shared, a single executable for static). Build image is Ubuntu 22.04 (glibc 2.35, so Linux
  builds run on Ubuntu 22.04+/Debian 12+) with CMake from PyPI, and aqtinstall installed from a
  pinned master commit — the 3.3.0 release can't find Qt ≥ 6.11 Windows packages (Qt split the
  Windows repo per compiler: "Failed to locate XML data for Qt version '6.11.1'"), into a venv
  (`/opt/pytools`, with CMake) because 22.04's system pip builds it against the system
  setuptools 59 ("AttributeError: ignore_egg_info_in_manifest"). Static Qt sources fall back to
  download.qt.io's `archive/`. Also `qml/static-imports/StaticImports.qml` (static builds only:
  makes Qt link the Basic Controls style) and `.gitattributes` (LF for container scripts). Not
  yet run end-to-end. See `README.md` § Building with Docker.
- **Docker build — pre-build requirement check.** `tools/check-requirements.ps1` / `.sh`
  (standalone, or run first by `tools/docker-build.*`): validates `.env`, Docker (installed,
  running, Linux containers, Compose v2, memory/disk sized for the link mode), that the Qt
  version / llvm-mingw release exist for the chosen target + link mode, that llvm-mingw's LLVM
  matches the one Qt's Windows binaries were built with (windows-shared only — static compiles
  Qt itself), and whether this computer can run the result (Windows build/CPU; Linux
  glibc/system libraries, fewer for static). New `.env` options `CHECK_REQUIREMENTS` and
  `FORCE_BUILD` (+ `-SkipChecks`/`-Force`, `--skip-checks`/`--force`).
- **Docker build — timestamped run logs.** Every `tools/docker-build.*` run writes
  `logs/docker-build/<yyyy-MM-dd_HH-mm-ss>_<variant>/` with `summary.txt` (per-step result +
  duration), `env.txt`, `requirements.log`, `image.log`, `container.log`, and per-step
  `configure.log` / `build.log` / `deploy.log` from inside the container (`logs/` mounted at
  `/work/logs`, `RUN_LOG_DIR`). Logged output is decoded as UTF-8 and empty stderr lines no
  longer show up as "System.Management.Automation.RemoteException" in Windows PowerShell.
- **Launcher.** The packages of the Docker build start through a launcher next to `app/`:
  `launcher/windows/main.cpp` (Win32, no Qt, statically linked — CMake target
  `FinanceDashboardLauncher`) and `launcher/linux/FinanceDashboard.sh`. It checks
  `app/requirements.txt` (generated by `deploy.py`: every packaged file, min Windows build,
  binaries to `ldd` on Linux), shows every requirement as OK/FAIL if something's wrong, and
  reports loader errors (missing DLL) the app itself can't. The packages that CI builds do not
  have it yet (#93).
- **Start-up stage.** `src/startup/StartupChecks.h/.cpp`, run by `main.cpp` on every launch:
  requirement checks (none yet — placeholder for future ones) then initialization (data folder
  and database open, moved out of `main.cpp`). A failed fatal step (a database that does not
  open, see Fixed) loads the new `qml/StartupErrorWindow.qml` (every step as met / not met +
  fix hint) instead of `Main.qml`.
- `CONTRIBUTING.md`, a pull-request template and issue forms (bug, feature, chore): the gitflow
  branch model (`main`, `develop`, `feature/*`, `bugfix/*`, `release/*`, `hotfix/*`), stacked
  pull requests (each one based on the one before it, merged from the bottom up), Conventional
  Commits, the label set, the definition of done and the repository settings. Dependabot pull
  requests now target `develop`.
- **Database schema versioning.** `PRAGMA user_version` and ordered migration steps in
  `Database::upgrade()`, run when the app opens the database, all in one SQL transaction: the
  file is either upgraded or unchanged. Before it upgrades an existing database, and before any
  change to it, the app saves a copy next to it (`finance_dashboard.backup-<date>.db`, made
  with `VACUUM INTO`), and a dialog at start-up says what changed. A database from a newer
  version of the app, or an upgrade that fails, stops the app at start-up with the reason, and
  the file is not changed (the connection is closed, so nothing writes to it; a failed upgrade
  removes its copy). Migration 1 drops the `iban`, `bic` and `number` columns of an old
  `accounts` table and keeps its id counter; their values are also removed from the copy, and
  the file is compacted (`VACUUM`) so that no old bytes stay in it. Migration 2 adds the
  transaction fingerprints. `resetAll()` runs the steps again on the empty tables.

### Changed
- `README.md` rewritten to be a short, professional front door (what the app is, prerequisites,
  build/run steps).
- **Account Details — transaction history table is now horizontally scrollable** instead of
  overflowing past the card's border on a narrow window: the header/row `Rectangle`s use a
  fixed `Layout.preferredWidth` and the table sits inside a `ScrollView`, which only shows a
  horizontal scrollbar when the card is narrower than the table.
- **Account Details — all five `GraphsView`s (balance chart + both pies' inner/outer rings) use
  an explicit, higher-contrast `GraphsTheme`** instead of `ColorScheme.Dark` defaults, which
  read as too washed-out against this app's near-black cards — the same Catppuccin Mocha colors
  as the rest of the app.
- **`HoverPoint.qml`'s hover hit-box enlarged (26×26 → 34×34), and its tooltip now flips
  below/clamps horizontally instead of always centering above the point** — the small hit-box
  made hovering hard to land, and always-above-centered positioning cropped the tooltip for any
  point near the chart's top edge or a side. Both are shared-component fixes, so they apply to
  every page's line-chart hover (Account Details, Savings, Cash Flow, Investments, Overview,
  Projects).
- **Confidence badge bucketing/formatting moved from QML to C++** — `Fmt::confidenceVariant()`
  / `Fmt::confidenceText()` (`src/utils/Formatter.h`) replace `ImportSnapshotPage.qml`'s
  page-level `confidenceVariant()`/`confidenceText()` JS helpers; rows now carry
  ready-to-display `confidenceText`/`confidenceVariant` alongside the raw `confidence`,
  matching the app's "values arrive pre-formatted from the controller" convention. Clears the
  corresponding `TODO.md` § Convention drift item, and keeps the 0.5/0.8 thresholds next to the
  predictor that produces the numbers.
- **`Data::ImportedTransaction` gained `predictionReason`** — one line of plain English
  explaining where the suggested category came from, shown as a tooltip on the confidence
  badge. Review-screen-only and never persisted, same status as `confidence`.
- Both packaging jobs smoke-test the app before publishing: the Windows build is launched from
  its install tree with the real `windows` platform plugin (the tree has no `offscreen` plugin)
  and its setup is installed, installed again over itself and uninstalled in both install
  modes, the Linux `.AppImage` under Xvfb with the real `xcb` plugin, each with the builder's
  own Qt removed from the environment so a package that only works on the build machine fails
  the job. The `.deb` is installed and started in a clean `ubuntu:24.04` container
  (`packaging/linux/test-deb.sh`), which checks its `Depends` line: `make-deb.sh` now computes
  it from the `NEEDED` entries of the files the app loads (the system libraries that the
  bundled Qt needs: X11/xcb, Wayland, OpenGL/EGL, fonts, D-Bus, GLib) and stops with an error
  that names the library when one is missing or no package owns it, so the package no longer
  fails with "could not load the Qt platform plugin xcb" on a machine without them.
- `cmake_minimum_required` 3.20 → 3.21 (Qt's CMake deployment API), and `main.cpp` takes its
  version from the `FD_VERSION_STRING` compile definition instead of a hard-coded `"0.2.0"`.

### Fixed
- **Account Details — the 3 KPI cards (Current balance / Transactions / Type-Category) are now
  exactly equal width and height.** Width: `Layout.fillWidth: true` alone left the middle card
  a hair narrower than its neighbors (QtQuick Layouts' leftover-pixel remainder handling wasn't
  symmetric); all three now bind an explicit, identical `Layout.preferredWidth`. Height: the
  Transactions card's empty `sub` line made QtQuick Layouts exclude it from the card's
  implicit-height calculation (a hair shorter than its two neighbors, which both have a real
  sub line) — now shows "All time" instead of an empty string.
- **Statement import — saving works for rows without a category, subcategory or date, and a
  failed save writes nothing.** A null `QString` was bound as SQL `NULL` in `TEXT NOT NULL`
  columns, so the save failed on a first import (no predicted category), a category without a
  subcategory, the reconciliation adjustment row and a cleared date in the transaction editor;
  text and dates are now bound as `''` (`Sql::text()`, `src/db/tables/SqlText.h`). The rows,
  the account link and the balance checkpoints of an import now go in one SQL transaction
  (`Database::saveImport()`). Before, the rows written before a failing one stayed in the
  database, and each retry stored them again.
- **Statement import — a statement row is saved only once.** Re-importing a statement, or
  importing one that overlaps an earlier one, saved every row again while the reconciliation
  stayed green. Each row now has a fingerprint, unique per account: the bank's reference (the
  last exact "Internal ref.:" label of the description) and the amount when the row has one, so
  that a later export with another value date or running balance still matches, else the dates,
  debit, credit and balance after in cents, and the description. Rows that the account already
  has are skipped, and the status line and the import report say how many. A skipped row with
  the reference and amount of a saved row but another operation date (the bank may reuse its
  references) is counted in the import report and the upgrade dialog, with a link to issue
  #126. Two identical rows of one statement are two transactions (the second one has its
  occurrence number in its fingerprint), and a row that breaks a `NOT NULL` column fails the
  save instead of being skipped. The upgrade to schema version 2 removes the duplicates that
  earlier re-imports saved, after it saves a copy of the database: of each row, the copy with a
  category stays, then the one with a subcategory, then the oldest one. The upgrade dialog says
  how many removed copies had another category, label, date or balance, and the application log
  lists them.
- **A database that does not open stops the app with the cause.** `Database::open()` used to
  leave the connection open after a failure, so the app started on an empty dashboard and the
  SQLite error went only to the log. It now closes the connection, and the start-up error
  window shows the cause ("file is not a database", for example) and what to do.
- **Statement import — row dates get the right year.** A row date has no year (`MM/dd`); it
  used to get the year of the period start, so a January row of a December → January statement
  was dated a year too early, and a December row of a January statement eleven months later. It
  now gets the year that puts it in the statement period (from 31 days before its start to its
  end), and a statement without a readable "Period" line is refused instead of losing every row
  (#30). When a period of 11 months or more lets a date fit two years, the later one is used,
  with a warning; a row date that cannot be placed is logged. A 29 February row is no longer
  skipped (#31). Rows that an earlier version saved with a wrong year are not corrected: a
  re-import of their statement adds the row with the right date, and the old row must be
  deleted by hand.
- **Statement import — amounts.** Amounts grouped with spaces ("1 300.00", also with no-break
  spaces), with a decimal comma ("1 234,56 €") or with a thousands comma ("1,234") are read,
  and "nan", "inf", garbled grouping ("1.2.3", "0,123") or any text that is not a number are
  refused: a debit of "-1 300.00" used to skip its row with only a warning (#32). An amount
  that an earlier version read wrong ("1,234" as 1.234) is not corrected: a re-import adds the
  right row next to the old one.

### Docs
- See `Added`/`Changed`/`Fixed` above.
- `README.md` — new "Building with Docker" section (quick start, requirement check, run logs,
  output layout) and `docker/` + `launcher/` in the project layout. `ARCHITECTURE.MD` —
  build-system row and index rows for the Docker build and the start-up stage.

---

## v0.2.0 — 2026-07-18 — Baseline

Starting point for this changelog. Everything below was already built before `version.md`
existed; recorded here as one baseline entry rather than reconstructed commit-by-commit.
Matches `CMakeLists.txt`'s `project(... VERSION 0.2.0 ...)` at the time this file was
introduced.

### Added
**Navigation & shell**
- `Main.qml` app shell: collapsible left sidebar (`SidebarCategory.qml`) + `StackLayout`,
  driven by a single `currentViewId` source of truth. "ADMIN" section divider above Account
  Management / Database Management.
- Shared QML component library: `PageHeader`, `PillButton`, `GhostButton`, `StatusBadge`,
  `FormRow`, `ColorPickerRow`, `FormDialog`, `ConfirmDialog`, `EmptyState`, `ColumnHeaderCell`,
  `KpiCard`, `ChartCard`, `SidebarCategory`, `ColorComboBox`.

**Analytics pages (UI pass, mock data)**
- Overview (net worth KPIs, stacked area by account type, allocation donut, monthly net-change
  bars), Cash Flow (income/expense bars, rolling average, category donut/stacked bars, biggest
  expenses), Savings (balance lines, ceiling/goal progress, yearly interest), Investments
  (portfolio vs. deposits, allocation, monthly performance), Projects (goal tracking + a real
  C++ annuity-math loan simulator). All five still serve `[MOCK]` data pending DB wiring.

**Transactions**
- Statement import wizard (`ImportSnapshotPage.qml` / `SnapshotImportController`): real CSV
  parsing (`SumeriaCcpCsvExtractionTemplate`), editable/categorizable review table with
  resizable + persisted columns, account auto-match by stored hash fingerprint, parse log
  popup, real save to the `transactions` table.
- Import report + reconciliation: post-save report (income/expense/net, category/subcategory
  breakdown with a pie chart), two-check balance reconciliation against declared statement
  balances, a mismatch-resolution dialog (review kept rows / add an adjustment transaction).
- Auto-remembered balance checkpoints from every statement's declared start/end balance.
- Categories & Subcategories management (add/rename/recolor/remove, SQLite-backed).
- View & Edit Transactions: full per-account transaction table with colored category/
  subcategory badges and an edit modal.

**Accounts & admin**
- Manage Accounts: add/edit/remove accounts (name/type/category/currency/notes — no
  IBAN/BIC/account number stored), per-account hash-fingerprint management, per-account
  balance-checkpoint management, a routed per-account transactions view.
- Account types & categories management (SQLite-backed CRUD).
- Account History: read-only per-account view (current balance, balance-over-time line chart
  computed by replaying transactions, transaction list).
- Database Management: whole-database reset (empty or reseeded with mock data) and per-account
  cleanup (clear transactions / delete account), all behind confirmation dialogs.

**Data layer**
- SQLite persistence (`Database` singleton + one table class per table) for categories,
  subcategories, accounts, account hashes, account categories, account types, transactions, and
  balance checkpoints.
- HMAC-SHA256 account-hash fingerprinting (`AccountHashing.h`), shared between import matching
  and manual account linking.

**Tooling**
- clang-tidy (build-time opt-in + on-demand script) and qmllint (auto-wired via
  `qt_add_qml_module`) static analysis, plus `tools/run-static-analysis.ps1` to run both and
  log to `logs/`.

### Removed
- The original Qt Widgets app and the intermediate ported-but-unwired QML generation
  (`AnalyticsController`, `EntryController`, the legacy `DatabaseController`,
  `OverviewController`, `PortfolioController`, the legacy `ImportController`, `qml/tabs/*`) —
  deleted outright once nothing referenced them; recoverable from git history before this
  baseline if ever needed again.
- Keyword-based category auto-suggestion (`CategoryKeywords.h`) — replaced by the user-managed
  category list.
- `iban`/`bic`/`number` columns on the `accounts` table — dropped for security; accounts are
  now matched only via stored hash fingerprints.
