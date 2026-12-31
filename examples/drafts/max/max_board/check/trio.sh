#!/bin/sh
# usage: check/trio.sh <the project> <folder> [alike|swapped|keeping]. Films every window of the board on a screen nobody sees, with its sound sent nowhere.
P=$1; S=$2; N=${3:-trio}; T=Trio; [ $N = alike ] && T=Alike; [ $N = swapped ] && T=Swapped; [ $N = keeping ] && T=Keeping; H=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$S"; cp -r "$P"/cmake "$P"/CMakeLists.txt "$P"/CMakePresets.json "$P"/community.cmake "$P"/data "$S/"; mkdir -p "$S/src"; cp "$P"/src/main.cpp "$H"/../../../../max/max_board/src/*.hpp "$H/trio.hpp" "$H/alike.hpp" "$H/swapped.hpp" "$H/keeping.hpp" "$S/src/"
sed "s/drive.hpp/$N.hpp/; s/, window, screen, drive = Drive {}/, drive = std::make_shared<$T>()/; s/drive.step(\*board, window, screen)/drive->step(*board)/" "$H/patch.py" > "$S/patch.py"
sed -i 's/assert "drive.step"/assert "drive->step"/' "$S/patch.py"
python3 -I "$S/patch.py" "$S/src/user_project.hpp" || exit 1
cd "$S" || exit 1
[ -d build ] || cmake --preset release > configure.log 2>&1
cmake --build --preset release > build.log 2>&1 || { grep -E 'error:' -A4 build.log | head -30; exit 1; }
sink=$(pactl load-module module-null-sink sink_name=film_nowhere)
PULSE_SINK=film_nowhere PIPEWIRE_NODE=film_nowhere timeout -k 5 -s INT 100 dbus-run-session kwin_wayland --virtual --width 3840 --height 2160 --socket wl-film --no-lockscreen --no-global-shortcuts --exit-with-session ./build/max_patcher > run.log 2>&1
pactl unload-module "$sink"
grep -aE 'PASS|FAIL|^window|Error running' run.log
