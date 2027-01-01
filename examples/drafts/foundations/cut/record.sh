#!/bin/sh
# usage: [ONLY=retold] record.sh <a project made with Weave> <folder>. Builds every take once, then plays them side by side into outputs nobody hears.
set -e
P=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2"); H=$(cd "$(dirname "$0")" && pwd)
python3 "$H/make.py" write "$P"
cd "$P"
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -40; exit 1; }
BIN=$(find build -maxdepth 1 -type f -perm -u+x | head -1); BIN=$(realpath "$BIN")
cd "$OUT"
python3 "$H/make.py" list | grep "^${ONLY:-}" > takes
while read -r take seconds; do
  (
    sink=$(pactl load-module module-null-sink sink_name="nowhere_$take")
    TAKE=$take PULSE_SINK=nowhere_$take PIPEWIRE_NODE=nowhere_$take timeout -k 5 -s INT "$seconds" "$BIN" > "$take.log" 2>&1 < /dev/null || true
    pactl unload-module "$sink"
  ) &
done < takes
wait
python3 "$H/make.py" draw "$OUT"
