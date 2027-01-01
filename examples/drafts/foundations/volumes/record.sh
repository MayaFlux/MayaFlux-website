#!/bin/sh
# usage: [ONLY=stones] record.sh <a project made with Weave> <folder> <material>. Films every program of lesson 7 on a screen nobody sees, one at a time, since each has the graphics card to itself.
set -e
P=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2"); MATERIAL=$(realpath "$3"); H=$(cd "$(dirname "$0")" && pwd)
python3 -B "$H/make.py" write "$P"
cd "$P"
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -40; exit 1; }
BIN=$(realpath "$(find build -maxdepth 1 -type f -perm -u+x | head -1)"); export BIN OUT MATERIAL
python3 -B "$H/make.py" list | grep "^${ONLY:-}" | xargs -P1 -L1 sh -c '
  k=$(pactl load-module module-null-sink sink_name="nowhere_$0")
  TAKE=$0 OUT="$OUT/$0" PULSE_SINK=nowhere_$0 PIPEWIRE_NODE=nowhere_$0 timeout -k 5 -s INT 27 dbus-run-session kwin_wayland --virtual --width 1600 --height 900 --socket wl-film-$0 --no-lockscreen --no-global-shortcuts --exit-with-session "$BIN" > "$OUT/$0.log" 2>&1 < /dev/null || true
  pactl unload-module "$k"'
