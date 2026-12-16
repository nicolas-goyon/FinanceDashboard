#!/usr/bin/env bash
# Screenshots of every page of Finance Dashboard at several window sizes and
# orientations, on a virtual screen. See README.md in this folder.
#
#   tools/ui-snapshots/run.sh <AppImage | AppRun | FinanceDashboard binary> [out-dir] [snap.py options]
#
# Needs: Xvfb, xdotool, ImageMagick, python3 (Debian/Ubuntu:
#   sudo apt install xvfb xdotool imagemagick python3 libgl1 libegl1 libxkbcommon-x11-0 libxcb-cursor0)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
app="${1:?usage: run.sh <AppImage|AppRun|binary> [out-dir] [snap.py options]}"
out="$(realpath -m "${2:-ui-snapshots-out}")"
shift; [ $# -gt 0 ] && shift

sandbox="$(mktemp -d -t fd-ui-snapshots.XXXXXX)"
trap 'kill "${xvfb_pid:-0}" 2>/dev/null || true; rm -rf "$sandbox"' EXIT

# An AppImage: extract it once (no FUSE needed).
case "$app" in
  *.AppImage)
    (cd "$sandbox" && "$(realpath "$app")" --appimage-extract >/dev/null)
    app="$sandbox/squashfs-root/AppRun" ;;
esac

# The data and the settings of the app go to the sandbox, never to the
# folders of a real install.
export UI_SNAPSHOTS_SANDBOX="$sandbox"
export XDG_DATA_HOME="$sandbox/data" XDG_CONFIG_HOME="$sandbox/config"
export LANG=C.UTF-8 LC_ALL=C.UTF-8

display=":$((90 + RANDOM % 100))"
Xvfb "$display" -screen 0 2600x2000x24 -nolisten tcp >/dev/null 2>&1 &
xvfb_pid=$!
export DISPLAY="$display"
sleep 1

python3 "$here/snap.py" --app "$app" --out "$out" "$@"

# One contact sheet for each window size.
mkdir -p "$out/sheets"
for size in $(ls "$out" | grep -oE '[0-9]+x[0-9]+(_end)?\.png$' | sort -u); do
  montage -label '%t' "$out"/*_"$size" -tile 4x -geometry 640x480+6+6 -background '#202020' \
    -fill white "$out/sheets/${size}" 2>/dev/null || true
done
echo "Screenshots in $out"
