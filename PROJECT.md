# Product Notes — Finance Dashboard

> **Audience:** product/design reference. What the app should do, independent of the current code.
> For code structure and build info, see `ARCHITECTURE.MD` / `README.md`.

## Context

Personal finance analytics app for:

- 2 main bank (checking) accounts
- Savings accounts (Livret A, LDDS, assurance vie, …)
- 1 trading account

**No auto-fetching from banks.** The data comes from the statements that the user exports from the bank and imports into the app (a CSV file), and from manual input.

**Data model: one row for each transaction.** The import saves each line of a statement as a transaction of an account, with a category. The balance of an account at a date comes from its transactions and from its balance checkpoints ("the balance was X on this date"). An investment account holds assets (shares, ETFs, funds). The user enters each buy and sell (units, unit price, fees). From time to time, the user enters the price of one unit of each asset. Its value is the units held × the latest price. An investment account with no asset yet can still have manual valuations, because its value changes without a transaction. There is no monthly snapshot form: the monthly figures of the pages are sums of the transactions.

The analysis charts are month-bucketed, typically 12–24 month windows with a range selector. The history of one account shows each day.

---

## Net worth

The user thinks in **net worth** ("patrimoine"): a set of accounts (checking, livrets, investments).

- A move of money **inside** the set is neither income nor spending: checking → Livret A, or a sale of shares followed by a purchase. The net worth does not change.
- Each account has a flag "part of my net worth" (on by default). An account that the user only follows (a joint account, the account of a child) is outside: money that goes to it is spending.
- The questions the app answers: **how much did I save this year?** (external income − external spending) and **how did my net worth change since last year?** (savings + gains and losses of the investments, from manual valuations).

---

## Pages

### 1. Overview (Net Worth)

Landing page — "how am I doing overall?"

- KPI cards: total net worth, change this month and over 12 months (€ and %), savings rate this month
- Stacked area chart: net worth over time, split by group of accounts (day-to-day / savings / investments)
- Donut: current allocation across account types
- Bar chart: monthly net change over last 12 months (green/red bars)
- Spending by category: from 1 January to today, against the same days of last year
- Account Details tab: one dashboard for each kind of account. Current: balance, income, expenses, categories. Savings: value against the money paid in, gains, return per year. Investment: value, gains, lines, performance
- The totals convert an account in another currency with the last known euro rate. With no rate, they leave it out, and the page names it

### 2. Cash Flow (checking accounts)

"Where does my money go?"

- Grouped bars: income vs expenses per month
- Line: rolling 3-month average spending
- Donut or horizontal bars: spending by category for a selected month
- Stacked bars: category spending across months (spot category drift)
- Table: biggest expenses of the month
- One tab for each current account: its balance, the same figures for this account, its internal transfers, and its operations

### 3. Savings (livrets, assurance vie)

"Is my safety net growing?"

- A grid of tiles: the total and its line over 12 months, a donut with the share of each account, the KPIs
- One tile for each account: balance, rate, line, gains of the year, ceiling
- Line per account: balance over time
- Progress bars toward livret ceilings (Livret A 22 950 €, LDDS 12 000 €, or the ceiling of the user) and personal goals
- For each account: its rate, with the history, and its ceiling
- Forecast tab: the balance to come of each account, with a payment each month, its rate and its ceiling
- Line per account: the value against the money paid in (deposits − withdrawals)
- Bar: gains of each year, from the interest and from the valuations
- KPIs: total, money paid in, gains (€ and % of the money paid in), return per year across all savings and for each account

### 4. Investments (trading account)

"Am I actually making money, or just depositing it?"

The entry of the dock opens a menu of the pages, in three groups:

- Direct access: Overview, Explore the markets
- Portfolio: My positions, Update, History, Portfolio vs Deposits, Asset Allocation
- Performance: Monthly Performance, Look back, Forecast

- **My positions**: the lines held in every investment account. They are in groups by account, by category, or in one list. In a group by account, the lines of each category have a sub-group when the account holds more than one category. A search and two filters (account, category) select them. The view "Gains of the year" splits the gain of a year, in total and for each line. One part is for the units held at its start, the other for the units bought during it.
- Each line shows its units, cost of a unit, last price and price over 12 months. It also shows its value, share of the portfolio and unrealized gain.
- A typed price older than 7 days is orange. Under the cursor: Buy and Sell. A click opens the page of the line.
- **Update**: the linked lines and their last online price. "Read the prices" reads them again.
- The other lines have two fields: the price of a unit and the value of the line. The new value of the portfolio shows before the save.
- The dock and its menu show the number of typed prices older than a week.
- Assets: each asset has a free name. The first buy creates it.
- **Link**: links an asset to the matching asset of Yahoo Finance. Its value then follows the online price of each day since the first buy, converted to the currency of the account. The prices of the user stay stored, and count again with no link.
- Euro rate in dollars: a one-line banner at the top of the Overview. It shows the rate, a small line, the change over 7 days (or 1 or 3 months), the low and the high.
- **Buy / sell**: date, units with up to 8 decimals, unit price, fees. A button next to the price sets the price and the fees in dollars (in euros for an account in dollars). The app then converts them with the exchange rate of the date. With no rate, the form does not save. The total of the operation shows next to the title.
- **Update the values** (Overview) opens the Update page: one date, and one price for each line held that has no online prices.
- The app keeps every price with its date, so the value has a history. The History page lists every operation of the account. The page of a line shows its value, gains, chart, share of the portfolio, price changes and operations. The chart shows the value of the line, or the price of a unit and the cost of a unit held. A button opens the price history. The user can change or remove each operation there.
- Table of the assets: units, average cost (PRU), latest price and its date, value, unrealized gain (€ and %).
- Line chart, two series: **value vs money invested** (buys and fees, minus sells). The gap is the real gain.
- Gain chart: the total gain as a line, or the gain of each month as a waterfall.
- Asset allocation: one bar with every line, and the shares by type, location, sector and currency (of the risk or of the price). Real diversification, and a fall of 20 % of the largest line. A click on a group shows its lines
- Risk of the euro: the exposed part, and the gain and the loss for a move of 1 to 25 %. The effect already passed over 1 month, 3 months or 1 year, for each currency
- Bar: money invested each month, and the money of the sells
- Investor style: size of the buys, rhythm, sells, weight of the largest line (habits, not a judgement)
- Look back: the user against a regular investor and the average of the market. The regular investor has the same start, then the same new money in equal monthly parts of the index. This year first, or another period. A verdict from 6 months for a period, and from 12 months of average age for the whole history. The gain over time and the result of each year against both. A dashboard of the regular investor. The effect of the lines and of the dates, and each buy against the index. The verdict is careful when the lead is recent or comes from one line
- Forecast: what was put in and gained over the last months, this year or since the start. Then the value in 1 to 15 years, with three scenarios (worse, the same, better) and three sliders (payment a month, return a year, time). The amounts can be in the money of today. Each year has its own line, next year first. The page is not a promise, and says it
  - Saved goals: a payment each year, an amount at the end of a year, or a better return than the MSCI World. Each goal says where the user is, how many past periods reached it, and which payment reaches it
- Waterfall: monthly performance % (the change of the value without the new money of the month). Each bar starts at the level of the month before.
- KPIs: current value, money invested, gain / loss (€ and % of the money invested), unrealized gain
- Dividends are not entered here: they arrive on another account as a transaction.
- Later: the content of the ETFs (countries, sectors, currencies), when a source gives it.

### 5. Projects (mid/long-term goals)

"Can I afford a house / car / X, and do I need a loan?"

A project is a small sheet that the app saves. A script defines it: the purchases and the sales with their dates, their named costs, the loans, and the calculations. There is no fixed type of project. A new one starts from an example: a car, a house, two flats, a house and a car, or generic. It can also start from a script that the user pastes or opens. The script has no account of the user, so the user can share it. Each line is an amount or a formula. A formula uses the other lines, the loans, and the figures of the app.

The monthly income at the top of a project is the average of the last months. The user can change it for the project, because the project can be years away.

A right click on a project of the list opens a menu to duplicate, rename or remove it.

Each project has five tabs:

- **Home**: the state of the project, its calendar, and the accounts that pay for it. The project never uses an account that the user did not choose. Each chosen account can keep an amount.
- **Calculations**, the costs: each cost line, and the same project at other prices.
- **Calculations**, the savings: the return and the monthly payment of each account, until the date of the purchase. A table compares other dates.
- **Calculations**, the loans: the app finds the payment, the duration, the rate or the amount from the other three. It includes the insurance and the fees, and checks a maximum payment and a latest end. With no amount, the loan is what the savings do not pay. It can be 0, and the page then shows how much is left.
- **Presentation**: where the money goes and comes from, the price of the loan, the balance of the loan, and the calendar. A purchase with a resale can also have its cost against a rent, in total and a month.
- **Presentation**, the situations: the script can compare several ones, such as buy, sell and buy again, buy later, or stay a tenant. Each month has the same budget in all of them. The table and the chart show what each one costs in all, what it loses and what it saves. They also show the value of the purchases and the net worth at a date. A second table shows the costs and the savings of a month before and after each purchase. The other tabs show one situation, which the user chooses at the top.
- **Presentation**, the graphs: the script can add graphs of its own, as curves over time or as bars.
- **Script**: the text of the project, with the lines to fix and the result of each purchase. A guide explains the words, and a button copies the text. A panel beside the text lists what a script can use, by category, with the type and an explanation. It also lists the names of the project with their results. A click inserts one. A comment of the script shows next to its line in the other tabs. The other tabs change the same text.
- **Resources**: links to trusted pages about the costs of a purchase in France, by subject (real estate, car, other projects). The project chooses the first subject. The app does not copy their figures and writes no advice.

The user types the rates and the returns (no market data).

### 6. Operations (tabs of Cash Flow)

- **Import a statement**: choose a statement file, review each row (name, category, subcategory, keep or not), choose the account, then save. The import removes the bank identifiers of each row before it shows or saves it. A check compares the balances of the statement with the balances of the account. A report shows the income, the spending and the categories of the import.
- **All operations**: the saved transactions of every account or of one, with filters (income, expenses, no category, a text). They are **editable**, including **re-categorizing past transactions**.
- **Categories**: add, rename, recolour, remove (see Category System).
- **Category rules**: the rules "always put this merchant in this category" that the user made in an import: change their category, remove them.
- **Regular Operations**: find and confirm the payments that come back (subscriptions, bills, income, automatic transfers), and see what they weigh in a month.
- **Internal Transfers**: find, confirm and mark the moves of money between two accounts of the net worth. The buys and sells of an investment account are included. The round-ups of the payments are apart. A credit with no other side can be the starting balance of a savings account.

The yearly summary (savings and net worth, year by year) is on the Overview.

### 7. Accounts

- **Manage Accounts**: the accounts (name, type, category, currency, part of the net worth or not), their link to the bank account of a statement, their balance checkpoints and valuations.
- **Account types & categories**: the two lists that classify the accounts, and the asset categories.
- Cash Flow, Savings and the Investments Overview each have a button that adds an account of their kind. It opens the same form, with the kind set.

### 8. Settings

- **Database Management**: sync two computers with a file encrypted by a password (an import replaces the data), clear the transactions of an account, reset the lists or the whole database, sample data; in the Test app, a copy of the prod database.
- **Updates**: the version of the app, the check for a new version, and its installation.
- **Settings**: the language of the app (English, French).

---

## Category System

A new database starts with 13 broad default categories: Income, Housing, Utilities, Shopping (supermarket, clothes and beauty, home and electronics, other), Subscriptions (streaming and music, software and cloud, sport, other), Transport (fuel, vehicle costs, public transit, train, plane and rideshare), Health (care, health insurance), Leisure, Children and education, Savings and investments, Taxes and fees, Gifts and donations, Other. A subcategory can be linked to the internal transfers (Savings and Investments are): an operation that gets it is not income and not spending. A database with the older, more detailed defaults can move to this list from the Categories page. A preview shows what changes, and the operations and the rules follow.

### Editing

Categories of previously entered transactions/inputs can be edited at any time from the history table. Edits recompute all affected aggregates (cash-flow charts, monthly summaries).

### Prediction

When a statement is imported, the app suggests a category for each row:

1. **Rules first:** a rule that the user made in the review ("always put this merchant in this category") wins.
2. **Same merchant:** if transactions with the same (normalized) label already have a category, reuse it.
3. **Similar merchant:** a label close to a known one gets its category, with a lower confidence. No external ML dependency — plain C++.
4. The suggestion is **always editable** before saving, and a badge shows its confidence. The saved transactions are the training data, so accuracy improves with use.
5. Re-categorizing past entries (see above) also changes the next suggestions.

---

## Design Notes / Open Decisions

- Cash-flow tracking depth: **category-level** (chosen — enables Cash Flow page + prediction) vs totals-only.
- Monthly granularity on the analysis pages; avoid daily-looking charts there. The history of one account is the exception.
- Emergency-fund KPI needs a user-defined "monthly essential expenses" setting.
- Loan math: standard annuity formula (fixed-rate amortization). Insurance (assurance emprunteur) as optional flat % input for realism on house projects.
