#!/bin/bash
# Builds the plugin and its tests on the evo disk, so that the Mac's own disk stays free.
# Usage: Design/build-mac.sh [build folder]
B=${1:-/Volumes/evo/VND-AMPS-work/build}
[ -d "$(dirname "$B")" ] || { echo "The evo disk is not connected"; exit 1; }
cd "$(dirname "$0")/.." && cmake -S . -B "$B" -DCMAKE_BUILD_TYPE=Release && cmake --build "$B" --parallel 6
