#!/usr/bin/env bash
# Headless save/load check for Red Alert.
#
# Starts a scenario, saves at frame SAVE_AT, keeps running to END_AT, then
# loads that save and runs to END_AT again. Vehicles and vessels must be at
# the same coordinates in both runs; any difference means the save lost
# state. Aircraft, and the infantry that react to them, are logged but not
# compared: two fresh runs already disagree about them.
#
# With --load-fixture it instead loads src/ra/testdata/SAVEGAME.SCG01EA, a save
# written by an older binary, and checks that it loads and runs to END_AT:
# the proof that saves already on players' disks still decode. The
# ra_save_fixture_test ctest runs this mode.
#
# Usage: tools/ra_saveload_smoke.sh [--load-fixture] [rasdl] [scenario]
#   rasdl     path to the binary (default: cmake-build-strict-ra-clang/src/ra/rasdl)
#   scenario  scenario name without .INI (default: SCG01EA)
# Set RA_CD to the game data directory if it is not the Steam default.
# Exits with 77 when there is no game data; ctest reports that as a skip.

set -euo pipefail

LOAD_FIXTURE=0
if [ "${1:-}" = "--load-fixture" ]; then
  LOAD_FIXTURE=1
  shift
fi
FIXTURE=$(realpath "$(dirname "$0")/../src/ra/testdata/SAVEGAME.SCG01EA")
SAVELOAD_H=$(realpath "$(dirname "$0")/../src/ra/saveload/saveload.h")

RASDL=${1:-cmake-build-strict-ra-clang/src/ra/rasdl}
SCENARIO=${2:-SCG01EA}
RA_CD=${RA_CD:-"$HOME/.local/share/Steam/steamapps/common/Command & Conquer Red Alert"}
SAVE_AT=60
END_AT=120
SLOT=99
# A failed load waits at the menu until this many seconds have passed.
TIMEOUT=300

if [ ! -d "$RA_CD" ]; then
  echo "SKIP: $RA_CD: no game data; set RA_CD"
  exit 77
fi

RASDL=$(realpath "$RASDL")
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
# The game saves next to its binary, so run it through a link in a directory of
# this run's own: a run started meanwhile, such as the ctest, uses the same slot.
ln -s "$RASDL" "$WORK/rasdl"
RASDL="$WORK/rasdl"
cd "$WORK"
# Without this the game takes the run for the first launch after installing,
# which starts the campaign and ignores -NEWGAME and -LOADGAME.
printf '[Intro]\nPlayIntro=no\n' > REDALERT.INI

run() {
  timeout "$TIMEOUT" env SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
    "$RASDL" -NOMOVIES "$@" -CD"$RA_CD" > "$WORK/raw.log" 2>&1 || true
  grep -o 'frame .*' "$WORK/raw.log" || true
}

if [ "$LOAD_FIXTURE" = 1 ]; then
  # A save of another version is rejected and the game then waits at the menu
  # until the timeout, so compare the versions here. The header is a 44-byte
  # description, the magic, then the version as a little-endian int32.
  want=$(sed -n 's/.*kSaveGameVersion = \([0-9]*\);.*/\1/p' "$SAVELOAD_H")
  have=$(od -An -tu4 -j48 -N4 "$FIXTURE" | tr -d ' ')
  if [ "$have" != "$want" ]; then
    echo "FAIL: $FIXTURE is a version $have save and kSaveGameVersion is $want;" \
      "regenerate it (src/ra/testdata/README.md)"
    exit 1
  fi
  # A good load reaches END_AT in about five seconds.
  # A Debug build under a busy parallel ctest has needed over 60 s, so allow
  # up to just under the 120 s the save_fixture ctest gives the whole script.
  TIMEOUT=110
  cp "$FIXTURE" "SAVEGAME.0$SLOT"
  run "-LOADGAME$SLOT" "-QUITFRAME$END_AT" > "$WORK/fixture.log"
  rm -f "SAVEGAME.0$SLOT"
  positions=$(awk -v at="$END_AT" '$2 == at && ($3 == "unit" || $3 == "vessel")' "$WORK/fixture.log" | wc -l)
  if [ "$positions" -eq 0 ]; then
    echo "FAIL: fixture save did not load and run to frame $END_AT"
    grep -v 'frame [0-9]' "$WORK/raw.log" | head -5 || true
    exit 1
  fi
  echo "OK: fixture save loaded and ran to frame $END_AT ($positions object positions)"
  exit 0
fi

rm -f "SAVEGAME.0$SLOT"
run "-NEWGAME$SCENARIO" "-QUITFRAME$SAVE_AT" "-SAVESLOT$SLOT" > "$WORK/first.log"
test -s "SAVEGAME.0$SLOT" || { echo "no save written"; exit 1; }
run "-NEWGAME$SCENARIO" "-QUITFRAME$END_AT" > "$WORK/continuous.log"
run "-LOADGAME$SLOT" "-QUITFRAME$END_AT" > "$WORK/loaded.log"
rm -f "SAVEGAME.0$SLOT"

filter() { awk -v from="$SAVE_AT" '$2 > from && ($3 == "unit" || $3 == "vessel")' "$1"; }
filter "$WORK/continuous.log" > "$WORK/a"
filter "$WORK/loaded.log" > "$WORK/b"

if [ ! -s "$WORK/b" ]; then
  echo "FAIL: no object positions logged after load"
  exit 1
fi
if diff -q "$WORK/a" "$WORK/b" > /dev/null; then
  echo "OK: $(wc -l < "$WORK/b") object positions identical across save/load"
else
  echo "FAIL: object positions diverge after load"
  diff "$WORK/a" "$WORK/b" | head -20
  exit 1
fi
