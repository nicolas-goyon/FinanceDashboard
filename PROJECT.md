# Product Notes — Finance Dashboard

> **Audience:** product/design reference. What the app should do, independent of the current code.
> For code structure and build info, see `ARCHITECTURE.MD` / `README.md`.

## Context

Wealth management app (decision of 2026-12-30) for:

- Savings accounts (Livret A, LDDS, assurance vie, …)
- Investment accounts (PEA, CTO, …)
- Projects (a house, a car, …)

The app does not follow current accounts, daily spending or regular payments. An older version did. Its code is in the branch `archive/avant-gestion-de-patrimoine`, and its data stays in the database, not shown.

**No auto-fetching from banks.** The data comes from manual input, and from a CSV file for the history of an investment account.

**Data model.** A savings account has operations (deposits, withdrawals, interest) and valuations ("the balance was X on this date"). Its balance at a date comes from both. An investment account holds assets (shares, ETFs, funds). The user enters each buy and sell (units, unit price, fees). From time to time, the user enters the price of one unit of each asset. Its value is the units held × the latest price. An investment account with no asset yet can still have manual valuations, because its value changes without a transaction. There is no monthly snapshot form.

The analysis charts are month-bucketed, typically 12–24 month windows with a range selector. The history of one account shows each day.

---

## Net worth

The user thinks in **net worth** ("patrimoine"): a set of accounts (savings, investments).

- Each account has a flag "part of my net worth" (on by default). An account that the user only follows (a joint account, the account of a child) is outside.
- The questions the app answers: **how much did I add this year?**, **how much did it earn?** and **how did my net worth change since last year?** (money added + gains).

---

## Pages

### 1. Overview (Net Worth)

Landing page — "how am I doing overall?"

- KPI cards: total net worth, change over the chosen period, this month, this year and over 12 months (€ and %), gains of the period. Each one next to the period before
- Stacked area chart: net worth over time, split by group of accounts (savings / investments)
- Donut: current allocation across account types
- Bar chart: monthly net change over last 12 months (green/red bars)
- Year by year: money added, gains and losses, change of the net worth
- Look back tab: a period of all the accounts (last year, two dates…). The change of the net worth, the money added, the gains, over time, by month and by account
- Account Details tab: one dashboard for each kind of account. Savings: value against the money paid in, gains, return per year. Investment: value, gains, lines, performance
- The totals convert an account in another currency with the last known euro rate. With no rate, they leave it out, and the page names it

### 2. Savings (livrets, assurance vie)

"Is my safety net growing?"

- A grid of tiles: the total and its line over this year (or another period), a donut with the share of each account, the KPIs
- One tile for each account: balance, rate, line, gains of the period, ceiling
- Line per account: balance over time
- Progress bars toward livret ceilings (Livret A 22 950 €, LDDS 12 000 €, or the ceiling of the user) and personal goals
- For each account: its rate, with the history, and its ceiling
- Forecast tab: the balance to come of each account, with a payment each month, its rate and its ceiling
- Line per account: the value against the money paid in (deposits − withdrawals)
- Bar: gains of each year, from the interest and from the valuations
- KPIs: total, then money paid in, gains and return of the chosen period, with the totals and the return per year under them, across all savings and for each account

### 3. Investments (trading account)

"Am I actually making money, or just depositing it?"

The entry of the dock opens a menu of the pages, in three groups:

- Direct access: Overview, Explore the markets
- Portfolio: My positions, Portfolio vs Deposits, Asset Allocation
- Performance: Monthly Performance, Look back, Forecast

Buttons open Update (from My positions and the Overview) and History (from My positions, Portfolio vs Deposits and the Overview).

- **My positions**: the lines held in every investment account. They are in groups by account, by category, or in one list. In a group by account, the lines of each category have a sub-group when the account holds more than one category. A search and two filters (account, category) select them. The view "Gains of the year" splits the gain of a year, in total and for each line. One part is for the units held at its start, the other for the units bought during it.
- Each line shows its units, cost of a unit, last price and price over 12 months. It also shows its value, share of the portfolio and unrealized gain.
- A typed price older than 7 days is orange. Under the cursor: Buy and Sell. A click opens the page of the line.
- **Update**: the linked lines and their last online price. "Read the prices" reads them again.
- The other lines have two fields: the price of a unit and the value of the line. The new value of the portfolio shows before the save.
- The dock, its menu and the "Update" button of My positions show the number of typed prices older than a week.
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
- Risk of the euro: the exposed part, and the gain and the loss for a move of 1 to 25 %. The effect already passed this year, or over 1 month, 3 months or 1 year, for each currency
- Bar: money invested each month, and the money of the sells
- Investor style: size of the buys, rhythm, sells, weight of the largest line (habits, not a judgement)
- Look back: the user against a regular investor and the average of the market. The regular investor has the same start, then the same new money in equal monthly parts of the index. This year first, or another period (last year, two dates…). A verdict from 6 months for a period, and from 12 months of average age for the whole history. The gain over time and the result of each year against both. A dashboard of the regular investor. The effect of the lines and of the dates, and each buy against the index. The verdict is careful when the lead is recent or comes from one line
- Forecast: what was put in and gained over the last months, this year or since the start. Then the value in 1 to 15 years, with three scenarios (worse, the same, better) and three sliders (payment a month, return a year, time). The amounts can be in the money of today. Each year has its own line, next year first. The page is not a promise, and says it
  - Saved goals: a payment each year, an amount at the end of a year, or a better return than the MSCI World. Each goal says where the user is, how many past periods reached it, and which payment reaches it
- Waterfall: monthly performance % (the change of the value without the new money of the month). Each bar starts at the level of the month before.
- KPIs: current value, then money invested, gain / loss and performance of the chosen period, with the totals under them
- Dividends are not entered here: they arrive on another account as a transaction.
- Later: the content of the ETFs (countries, sectors, currencies), when a source gives it.

### 4. Projects (mid/long-term goals)

"Can I afford a house / car / X, and do I need a loan?"

A project is a small sheet that the app saves. A script defines it: the purchases and the sales with their dates, their named costs, the loans, and the calculations. There is no fixed type of project. A new one starts from an example: a car, a house, two flats, a house and a car, or generic. It can also start from a script that the user pastes or opens. The script has no account of the user, so the user can share it. Each line is an amount or a formula. A formula uses the other lines, the loans, and the figures of the app.

The user types the monthly income at the top of a project. The app does not know the income or the spending of the user.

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

### 5. Accounts

- **Manage Accounts**: the accounts (name, type, category, currency, part of the net worth or not) and their valuations.
- **Account types & categories**: the two lists that classify the accounts, and the asset categories.
- Savings and the Investments Overview each have a button that adds an account of their kind. It opens the same form, with the kind set.

### 6. Settings

- **Database Management**: sync two computers with a file encrypted by a password (an import replaces the data), clear the transactions of an account, reset the lists or the whole database, sample data; in the Test app, a copy of the prod database.
- **Updates**: the version of the app, the check for a new version, and its installation.
- **Settings**: the language of the app (English, French).

---

## Design Notes / Open Decisions

- Monthly granularity on the analysis pages; avoid daily-looking charts there. The history of one account is the exception.
- Loan math: standard annuity formula (fixed-rate amortization). Insurance (assurance emprunteur) as optional flat % input for realism on house projects.
