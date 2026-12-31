#!/bin/sh
# usage: [SRC=<folder of the program's sources>] check/trio.sh <the project> <folder> [alike|swapped|keeping|sight]. Films every window of the board on a screen nobody sees, with its sound sent nowhere.
P=$1; S=$2; N=${3:-trio}; T=Trio; [ $N = alike ] && T=Alike; [ $N = swapped ] && T=Swapped; [ $N = keeping ] && T=Keeping; [ $N = sight ] && T=Sight; H=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$S"; cp -r "$P"/cmake "$P"/CMakeLists.txt "$P"/CMakePresets.json "$P"/community.cmake "$P"/data "$S/"; mkdir -p "$S/src"; cp "$P"/src/main.cpp "${SRC:-$H/../../../../max/max_board/src}"/*.hpp "$H/trio.hpp" "$H/alike.hpp" "$H/swapped.hpp" "$H/keeping.hpp" "$H/sight.hpp" "$S/src/"
sed "s/drive.hpp/$N.hpp/; s/, window, screen, drive = Drive {}/, drive = std::make_shared<$T>()/; s/drive.step(\*board, window, screen)/drive->step(*board)/" "$H/patch.py" > "$S/patch.py"
sed -i 's/assert "drive.step"/assert "drive->step"/' "$S/patch.py"
python3 -I "$S/patch.py" "$S/src/user_project.hpp" || exit 1
# Both spaces are filmed all the while, so this copy opens the second at once
[ -n "$WHOLE" ] || sed -i 's/^    board->voiced->activate(board->sound);$/    open_space(board->voiced, board->other);\n&/' "$S/src/user_project.hpp"
cd "$S" || exit 1
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -30; exit 1; }
sink=$(pactl load-module module-null-sink sink_name=nowhere_$N)
PULSE_SINK=nowhere_$N PIPEWIRE_NODE=nowhere_$N timeout -k 5 -s INT 100 dbus-run-session kwin_wayland --virtual --width 3840 --height 2160 --socket wl-film-$N --no-lockscreen --no-global-shortcuts --exit-with-session ./build/max_patcher > run.log 2>&1
pactl unload-module "$sink"
grep -aE 'PASS|FAIL|^window|Error running' run.log
