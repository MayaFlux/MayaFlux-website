#!/bin/sh
# usage: [ONLY=splash] record.sh <a project made with Weave> <folder> <material>. Films every program on a screen nobody sees, three at a time, with its sound sent nowhere.
set -e
P=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2"); M=$(realpath "$3"); H=$(cd "$(dirname "$0")" && pwd)
python3 "$H/make.py" write "$P"
cd "$P"
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -40; exit 1; }
BIN=$(realpath "$(find build -maxdepth 1 -type f -perm -u+x | head -1)"); export BIN OUT M
python3 "$H/make.py" list | grep "^${ONLY:-}" | xargs -P3 -L1 sh -c '
  k=$(pactl load-module module-null-sink sink_name="nowhere_$0")
  TAKE=$0 PICTURE="$M/$1.png" SOUND="$M/lesson4_$2.wav" OUT="$OUT/$0" PULSE_SINK=nowhere_$0 PIPEWIRE_NODE=nowhere_$0 timeout -k 5 -s INT 23 dbus-run-session kwin_wayland --virtual --width 1280 --height 720 --socket wl-film-$0 --no-lockscreen --no-global-shortcuts --exit-with-session "$BIN" > "$OUT/$0.log" 2>&1 < /dev/null || true
  pactl unload-module "$k"'
[ -n "$ONLY" ] || python3 "$H/make.py" draw "$OUT" "$M"
