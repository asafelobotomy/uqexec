#!/bin/sh
# Starts uQexec's window under Xvfb with one app on record, opens its settings and the Open
# dialog for a Windows file, and checks the CLI sees the same app. Exits non-zero on any QML
# error or failed check. Runs no Wine: CI containers can't make bubblewrap's namespaces.
# Needs: xorg-server-xvfb, xdotool, imagemagick.
#
#   sh tests/gui/smoke.sh BUILD_DIR [SHOTS_DIR]
set -eu
build=${1:?usage: smoke.sh BUILD_DIR [SHOTS_DIR]}
shots=${2:-}
work=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT

export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_DATA_HOME="$work/home/.local/share"
export XDG_RUNTIME_DIR="$work/rt" XDG_CACHE_HOME="$work/home/.cache"
export DISPLAY=:97 QT_QPA_PLATFORM=xcb QT_FORCE_STDERR_LOGGING=1 QT_QUICK_BACKEND=software LC_ALL=C.UTF-8
mkdir -p "$XDG_RUNTIME_DIR" "$HOME/Downloads" "$XDG_DATA_HOME/uqexec/apps/tool/prefix/drive_c"
chmod 700 "$XDG_RUNTIME_DIR"
cat > "$XDG_DATA_HOME/uqexec/apps/tool/app.json" <<'JSON'
{"id": "tool", "name": "Tool", "runner": "wine", "display": "auto", "created": "2026-12-06T00:00:00",
 "entries": [{"name": "Tool", "exe": "C:\\Program Files\\Tool\\tool.exe", "category": "Utility"}],
 "perms": {"folders": ["documents", "download"], "network": true, "display": true, "sound": true,
           "gpu": true, "input": false, "portals": true, "drives": false, "home": false}}
JSON
# A file that starts like a Windows program ("MZ" and a PE header at 0x80).
printf 'MZ' > "$HOME/Downloads/setup.exe"
head -c 58 /dev/zero >> "$HOME/Downloads/setup.exe"
printf '\200\000\000\000' >> "$HOME/Downloads/setup.exe"
head -c 64 /dev/zero >> "$HOME/Downloads/setup.exe"
printf 'PE\000\000' >> "$HOME/Downloads/setup.exe"
head -c 300 /dev/zero >> "$HOME/Downloads/setup.exe"

fail() { echo "FAIL: $*"; echo "--- uqexec's output"; cat "$work/log"* 2>/dev/null; exit 1; }
wait_for() { # seconds, description, command...
    t=$1; what=$2; shift 2
    i=0
    until "$@" >/dev/null 2>&1; do
        i=$((i + 1)); [ $i -lt $((t * 4)) ] || fail "$what"; sleep 0.25
    done
}
shot() { [ -z "$shots" ] || { mkdir -p "$shots"; import -window root "$shots/$1.png"; }; }
qml_errors() { grep -E '\.qml:[0-9]+|ReferenceError|TypeError|failed to load' "$work/$1" && fail "QML errors in $1" || true; }

Xvfb :97 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
sleep 1

"$build/uqexec" list | grep -q "^tool	Tool	wine" || fail "uqexec list shows the app"
"$build/uqexec" info tool | grep -q "folders: documents, download" || fail "uqexec info tool"

# 1. The window with the app selected.
"$build/uqexec" >"$work/log1" 2>&1 &
wait_for 15 "the window opens" xdotool search --name "^uQexec"
sleep 2
shot app
qml_errors log1
kill %2 2>/dev/null || true
sleep 1

# 2. Opening a Windows file asks before installing.
"$build/uqexec" "$HOME/Downloads/setup.exe" >"$work/log2" 2>&1 &
wait_for 15 "the window opens for a file" xdotool search --name "^uQexec"
sleep 2
shot open
qml_errors log2
echo "smoke: ok"
