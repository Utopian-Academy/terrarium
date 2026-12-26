#!/usr/bin/env bash
# Linux software-renderer comparison of two actual Pico executables.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
base="$(realpath "$1")"
candidate="$(realpath "$2")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for test in calibration play_control; do
  "${CXX:-g++}" -std=c++17 -shared -fPIC $(pkg-config --cflags sdl2) \
    "$root/tools/terrarium_pico_${test}_probe.cpp" $(pkg-config --libs sdl2) -ldl -o "$work/$test.so"
done
python3 "$root/tools/terrarium_pico_calibration_compare.py" "$base" "$candidate" "$work/calibration.so"
python3 "$root/tools/terrarium_pico_play_compare.py" "$base" "$candidate" "$work/play_control.so"
