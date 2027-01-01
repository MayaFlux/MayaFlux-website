#!/bin/sh
# usage: [ONLY=bounce] record.sh <a project made with Weave> <folder>. Builds every take once, then plays them six at a time into outputs nobody hears.
set -e
P=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2"); H=$(cd "$(dirname "$0")" && pwd); SITE=$(realpath "$H/../../../..")
python3 "$H/make.py" write "$P"
cd "$P"
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -40; exit 1; }
BIN=$(realpath "$(find build -maxdepth 1 -type f -perm -u+x | head -1)"); export BIN OUT SITE
cd "$OUT"
python3 "$H/make.py" list | grep "^${ONLY:-}" | xargs -P6 -L1 sh -c '
  k=$(pactl load-module module-null-sink sink_name="nowhere_$0_$1")
  TAKE=$0 SOURCE="$SITE/media/audio/foundations/reading-$1.wav" OUT="$OUT/$0-$1" PULSE_SINK=nowhere_$0_$1 PIPEWIRE_NODE=nowhere_$0_$1 timeout -k 5 -s INT "$2" "$BIN" > "$0-$1.log" 2>&1 < /dev/null || true
  pactl unload-module "$k"'
python3 "$H/make.py" draw "$OUT"
