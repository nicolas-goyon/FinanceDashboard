# UI snapshots: the app at several window sizes

`run.sh` starts Finance Dashboard on a virtual screen (Xvfb), opens each page with the
command palette (Ctrl+K), and takes a screenshot of it at each window size: landscape (1920×1080, 1366×768,
1280×780, 1024×768, 800×600) and portrait (1080×1920, 768×1024, 600×800). Use it to find
the text and the controls that a small or narrow window cuts. It does not compare images:
you look at the screenshots and at the contact sheets.

Linux only (or WSL). It needs `Xvfb`, `xdotool`, ImageMagick and `python3`:

```sh
sudo apt install xvfb xdotool imagemagick python3 libgl1 libegl1 libxkbcommon-x11-0 libxcb-cursor0
```

## Run it

```sh
# An AppImage of a release or pre-release, or the binary of your build
tools/ui-snapshots/run.sh FinanceDashboardTest-0.3.3-exp.386-linux-x86_64.AppImage out/
# French and light theme, two sizes, two pages, and the end of each page too
tools/ui-snapshots/run.sh build/FinanceDashboard out-fr/ --lang fr --theme light \
    --sizes 1280x780,800x600 --pages overview,investments --scroll
# A dialog: click a point (at 1280x780) after opening the page
tools/ui-snapshots/run.sh app.AppImage out-dialog/ --pages manageAccounts --click 1185,34 \
    --sizes 1280x780,800x600,600x800
```

`out/` gets `<page>_<W>x<H>.png` for each page and size, and `out/sheets/<W>x<H>.png`, one
contact sheet for each size. `python3 tools/ui-snapshots/snap.py --help` lists the options
and the page names.

## What it does to your computer

Nothing outside a temporary folder: `run.sh` points `XDG_DATA_HOME` and `XDG_CONFIG_HOME` to
it, so the app makes its database and its settings there, and `snap.py` refuses to run
without them. Your data and a running copy of the app are not touched. The update check is
off for these runs (no call to GitHub, no banner).

The data comes from `seed.py`: two years of sample data with long account and asset names, on
a new database that the app makes at the first start.

## When a page is added

`snap.py` opens each page with the command palette: Ctrl+K, the id of the page (the `id` of
its entry in `sections`, qml/Main.qml), Enter. The palette puts the page with that id first,
in any language. Add a new page to `PAGES` at the top of `snap.py`.
