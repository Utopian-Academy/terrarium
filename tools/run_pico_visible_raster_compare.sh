#!/usr/bin/env bash
# Linux-only exact rendered frame/control comparison and crop timing.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
base="$(realpath "$1")"
candidate="$(realpath "$2")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-g++}" -std=c++17 -shared -fPIC $(pkg-config --cflags sdl2) \
  "$root/tools/terrarium_pico_play_control_probe.cpp" $(pkg-config --libs sdl2) -ldl -o "$work/frames.so"
python3 "$root/tools/terrarium_pico_visible_raster_compare.py" "$base" "$candidate" "$work/frames.so"
python3 "$root/tools/terrarium_pico_voyage_compare.py" "$base" "$candidate" "$work/frames.so"
python3 "$root/tools/terrarium_pico_steady_sky_profile.py" "$base" "$candidate" "$work/frames.so"
