#!/usr/bin/env python3
"""Screenshots of every page of Finance Dashboard at several window sizes.

Linux only: the app runs on an X display (Xvfb in run.sh), xdotool clicks the
sidebar and resizes the window, ImageMagick `import` takes the screenshots.
See README.md in this folder.

The app reads and writes its data under $XDG_DATA_HOME and $XDG_CONFIG_HOME
(QStandardPaths). This script refuses to start unless both point inside a
sandbox folder, so it never touches the data of a real install.
"""
import argparse
import configparser
import glob
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))

# ── Sidebar geometry (qml/components/Sidebar.qml, SidebarCategory.qml) ──────
# y of the centre of each category row at 1280x780, with every category
# collapsed. One category is open at a time: its actions (30 px each) push the
# categories below it down. Update these when the sidebar changes.
BASE_Y = {
    "overview": 56, "cashflow": 96, "savings": 136, "investments": 176,
    "projects": 216, "transactionsManagement": 256,
    # ADMIN header between the two groups
    "accountManagement": 331, "databaseManagement": 371, "updates": 411,
    "settings": 451,
}
ACTION_COUNT = {"overview": 5, "cashflow": 4, "savings": 4, "investments": 4,
                "projects": 3, "transactionsManagement": 4, "accountManagement": 2}
ORDER = list(BASE_Y)
FIRST_ACTION_OFFSET = 35  # first action row below its category row
ACTION_HEIGHT = 30

# page name -> (category id, action index or None)
PAGES = {
    "overview": ("overview", None),
    "cashflow": ("cashflow", None),
    "savings": ("savings", None),
    "investments": ("investments", None),
    "portfolioVsDeposits": ("investments", 0),
    "assetAllocation": ("investments", 1),
    "monthlyPerformance": ("investments", 2),
    # Not "Explore the markets" (action 3): it calls Yahoo Finance.
    "projects": ("projects", None),
    "transactions": ("transactionsManagement", None),
    "import": ("transactionsManagement", 0),
    "categories": ("transactionsManagement", 1),
    "viewEditTransactions": ("transactionsManagement", 2),
    "internalTransfers": ("transactionsManagement", 3),
    "accountManagement": ("accountManagement", None),
    "manageAccounts": ("accountManagement", 0),
    "accountTypes": ("accountManagement", 1),
    "database": ("databaseManagement", None),
    "updates": ("updates", None),
    "settings": ("settings", None),
}

DEFAULT_SIZES = "1920x1080,1366x768,1280x780,1024x768,800x600,1080x1920,768x1024,600x800"


def xdo(*args):
    return subprocess.run(["xdotool", *args], check=True, capture_output=True, text=True).stdout


class App:
    def __init__(self, args):
        self.args = args
        self.proc = None
        self.win = None
        self.open_category = "overview"  # the app starts on Overview, open

    # The data folder of the prod app and of the Test app.
    def data_dirs(self):
        root = os.path.join(os.environ["XDG_DATA_HOME"], "DataAnalysis")
        return [os.path.join(root, n) for n in ("FinanceDashboard", "FinanceDashboardTest")]

    def write_settings(self):
        conf_dir = os.path.join(os.environ["XDG_CONFIG_HOME"], "DataAnalysis")
        os.makedirs(conf_dir, exist_ok=True)
        for name in ("FinanceDashboard.conf", "FinanceDashboardTest.conf"):
            path = os.path.join(conf_dir, name)
            cp = configparser.RawConfigParser()
            cp.optionxform = str
            cp.read(path)
            if not cp.has_section("ui"):
                cp.add_section("ui")
            cp.set("ui", "language", self.args.lang)
            cp.set("ui", "theme", self.args.theme)
            # No update check: no call to GitHub, and no banner above the
            # pages that would move them (UpdateController.cpp).
            if not cp.has_section("updates"):
                cp.add_section("updates")
            cp.set("updates", "checkAtStart", "false")
            with open(path, "w") as f:
                cp.write(f, space_around_delimiters=False)

    def start(self, db=None):
        self.stop()
        if db:
            for d in self.data_dirs():
                os.makedirs(d, exist_ok=True)
                shutil.copy(db, os.path.join(d, "finance_dashboard.db"))
        self.write_settings()
        self.proc = subprocess.Popen([self.args.app], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL, start_new_session=True)
        for _ in range(60):
            time.sleep(0.5)
            ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--pid",
                                  str(self.proc.pid), "--name", "Finance Dashboard"],
                                 capture_output=True, text=True).stdout.split()
            if not ids:  # AppRun starts the app as a child process
                ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name",
                                      "Finance Dashboard"], capture_output=True, text=True).stdout.split()
            if ids:
                self.win = ids[0]
                time.sleep(2)
                self.open_category = "overview"
                self.resize(1280, 780)
                return
        sys.exit("The window of the app did not open.")

    def stop(self):
        if self.proc and self.proc.poll() is None:
            os.killpg(self.proc.pid, 15)
            try:
                self.proc.wait(10)
            except subprocess.TimeoutExpired:
                os.killpg(self.proc.pid, 9)
            time.sleep(1)
        self.proc = None

    def resize(self, w, h):
        xdo("windowsize", self.win, str(w), str(h))
        time.sleep(1.5)

    def click(self, x, y):
        xdo("mousemove", "--window", self.win, str(x), str(y), "click", "1")
        time.sleep(1.2)

    def category_y(self, cat):
        y = BASE_Y[cat]
        if ORDER.index(cat) > ORDER.index(self.open_category):
            y += ACTION_COUNT.get(self.open_category, 0) * ACTION_HEIGHT
        return y

    def open_page(self, page):
        cat, action = PAGES[page]
        if self.open_category == cat:  # a second click could close it
            self.click(60, self.category_y("overview"))
            self.open_category = "overview"
        self.click(60, self.category_y(cat))
        self.open_category = cat
        if action is not None:
            self.click(90, BASE_Y[cat] + FIRST_ACTION_OFFSET + ACTION_HEIGHT * action)

    def shot(self, w, h, path):
        subprocess.run(["import", "-window", "root", "-crop", f"{w}x{h}+0+0", path], check=True)

    def scroll(self, w, h, down):
        xdo("mousemove", "--window", self.win, str(w // 2 + 120), str(h // 2))
        xdo("click", "--repeat", "40", "--delay", "15", "5" if down else "4")
        time.sleep(0.8)


def make_seed_db(app, out):
    """Starts the app once on an empty sandbox (it creates and migrates its
    database), then fills that database with seed.py."""
    for d in app.data_dirs():
        shutil.rmtree(d, ignore_errors=True)
    app.start()
    app.stop()
    made = [os.path.join(d, "finance_dashboard.db") for d in app.data_dirs()]
    made = [p for p in made if os.path.exists(p)]
    if not made:
        sys.exit("The app made no database.")
    subprocess.run([sys.executable, "-I", os.path.join(HERE, "seed.py"), made[0]], check=True)
    shutil.copy(made[0], out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--app", required=True, help="AppRun of an extracted AppImage, or the FinanceDashboard binary")
    p.add_argument("--out", required=True, help="folder of the screenshots")
    p.add_argument("--sizes", default=DEFAULT_SIZES, help="window sizes, WxH, comma separated")
    p.add_argument("--pages", default="all", help="page names, comma separated: " + ",".join(PAGES))
    p.add_argument("--lang", choices=["en", "fr"], default="en")
    p.add_argument("--theme", choices=["dark", "light"], default="dark")
    p.add_argument("--scroll", action="store_true", help="also take a screenshot at the end of each page")
    p.add_argument("--click", help="x,y to click at 1280x780 after opening each page (opens a dialog)")
    p.add_argument("--db", help="a seeded database; made with seed.py when missing")
    args = p.parse_args()

    sandbox = os.environ.get("UI_SNAPSHOTS_SANDBOX")
    for var in ("XDG_DATA_HOME", "XDG_CONFIG_HOME"):
        if not sandbox or not os.environ.get(var, "").startswith(sandbox):
            sys.exit(f"{var} must be inside $UI_SNAPSHOTS_SANDBOX: use run.sh, which sets them.")

    app = App(args)
    os.makedirs(args.out, exist_ok=True)
    db = args.db or os.path.join(sandbox, "seeded.db")
    if not os.path.exists(db):
        make_seed_db(app, db)

    pages = list(PAGES) if args.pages == "all" else args.pages.split(",")
    sizes = [tuple(int(v) for v in s.split("x")) for s in args.sizes.split(",")]
    try:
        for page in pages:
            app.start(db)  # a fresh start: the sidebar state is known
            app.open_page(page)
            name = page
            if args.click:
                cx, cy = (int(v) for v in args.click.split(","))
                app.click(cx, cy)
                name += "_dialog"
            for w, h in sizes:
                app.resize(w, h)
                app.shot(w, h, os.path.join(args.out, f"{name}_{w}x{h}.png"))
                if args.scroll:
                    app.scroll(w, h, True)
                    app.shot(w, h, os.path.join(args.out, f"{name}_{w}x{h}_end.png"))
                    app.scroll(w, h, False)
            print("done", name, flush=True)
    finally:
        app.stop()


if __name__ == "__main__":
    main()
