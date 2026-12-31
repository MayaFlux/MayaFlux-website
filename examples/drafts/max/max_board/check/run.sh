#!/bin/sh
# usage: check/run.sh <folder>, builds a self-driving copy there and runs it once
set -e
P=$(cd "$(dirname "$0")/.." && pwd); S=$1
mkdir -p "$S"; cp -r "$P"/cmake "$P"/CMakeLists.txt "$P"/CMakePresets.json "$P"/community.cmake "$P"/src "$P"/data "$S/"; cp "$P"/check/drive.hpp "$S/src/"
python3 -I "$P/check/patch.py" "$S/src/user_project.hpp"
cd "$S"
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E ' error ?:|error:' -A4 build.log | head -30; exit 1; }
stdbuf -oL ./build/max_patcher > run.log 2>&1 &
pid=$!
n=0
while kill -0 $pid 2>/dev/null; do
    n=$((n + 1))
    if grep -q 'Error running user code' run.log || [ $n -gt 90 ]; then kill -INT $pid; sleep 3; kill -9 $pid 2>/dev/null || true; break; fi
    sleep 0.5
done
grep -E 'PASS|FAIL|cards|chunk|scenes|sounded|round:|Error running' run.log
