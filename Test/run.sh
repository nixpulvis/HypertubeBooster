#!/usr/bin/env bash
# Builds and runs the tests. See README.md.
#
#   ./run.sh [tubes] [preview] [rides]
#
# CXX sets the compiler, and STATIONS the folder of Hypertube Stations.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
mod="$here/../Source/HypertubeRegulator"
stations="${STATIONS:-$here/../../HypertubeDestinations}/Source/HypertubeDestinations"
build="$here/Build"
cxx="${CXX:-g++}"
failed=0
skipped=0

# Copies files into one build folder, so that fake headers can replace those of the mod or the game.
prepare() {
  out="$build/$1"
  shift
  mkdir -p "$out"
  find "$out" -type f -delete
  cp "$@" "$out"
}

# Generates a header that includes Game.h for each include without a file.
add_missing_headers() {
  local header
  grep -hoE '^#include "[^"]+"' "$out"/*.h "$out"/*.cpp | cut -d'"' -f2 | sort -u | while read -r header; do
    if [ ! -e "$out/$header" ]; then
      mkdir -p "$(dirname "$out/$header")"
      printf '#pragma once\n#include "Game.h"\n' > "$out/$header"
    fi
  done
}

# Compiles these files from the build folder and runs the result.
run() {
  local name="$1"
  shift
  echo "== $name"
  # The tests read private members, and the fakes cause many warnings.
  if ! (cd "$out" && "$cxx" -std=c++20 -fno-access-control -O1 -g -w -fsanitize=address,undefined -fno-sanitize=vptr -I. "$@" -o "$name.out" && "./$name.out"); then
    failed=1
  fi
}

test_tubes() {
  prepare tubes "$here"/Tubes/* "$mod"/Private/Hypertube{Join,Line}.{h,cpp} "$mod"/Private/HypertubeRegulatorAssets.h
  add_missing_headers
  run tubes TubesTest.cpp HypertubeJoin.cpp HypertubeLine.cpp
}

test_preview() {
  prepare preview "$here"/Preview/* "$mod"/Private/Hypertube{Join,Line,RegulatorHologram,OtherPreviews}.{h,cpp} "$mod"/Private/HypertubeRegulatorAssets.h
  cp "$here/Tubes/Game.h" "$out/TubeGame.h"
  add_missing_headers
  run regulator RegulatorTest.cpp HypertubeJoin.cpp HypertubeLine.cpp HypertubeRegulatorHologram.cpp
  run branch BranchTest.cpp HypertubeJoin.cpp HypertubeLine.cpp HypertubeRegulatorHologram.cpp HypertubeOtherPreviews.cpp
}

test_rides() {
  if [ ! -d "$stations" ]; then
    echo "== rides: SKIPPED, Hypertube Stations not found in $stations"
    skipped=1
    return
  fi
  prepare rides "$here"/Rides/* "$mod"/Public/*.h "$mod"/Private/Hypertube{Regulator,RegulatorSettings,RegulatorRCO}.cpp "$mod"/Private/Hypertube{RegulatorRCO,RegulatorAssets,RegulatorView,Join}.h \
    "$stations"/Public/*.h "$stations"/Private/Hypertube{RoutePlanner,DestinationSubsystem,Destinations}.cpp
  add_missing_headers
  run rides RidesTest.cpp Hypertube{Regulator,RegulatorSettings,RegulatorRCO,RoutePlanner,DestinationSubsystem,Destinations}.cpp
}

for name in "${@:-all}"; do
  case "$name" in
    all) test_tubes; test_preview; test_rides ;;
    tubes | preview | rides) "test_$name" ;;
    *) echo "Unknown test: $name. Use tubes, preview or rides." >&2; exit 2 ;;
  esac
done

if [ "$failed" -ne 0 ]; then
  echo "== FAILED"
  exit 1
fi
if [ "$skipped" -ne 0 ]; then
  echo "== Passed, but some tests did not run"
else
  echo "== All tests passed"
fi
