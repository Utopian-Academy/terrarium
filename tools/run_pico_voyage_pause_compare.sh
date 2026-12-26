#!/usr/bin/env bash
# Linux actual software-renderer regression of guarded voyage pause time.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
base="$(realpath "$1")"
candidate="$(realpath "$2")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-g++}" -std=c++17 -shared -fPIC $(pkg-config --cflags sdl2) \
  "$root/tools/terrarium_pico_voyage_pause_probe.cpp" $(pkg-config --libs sdl2) -ldl -o "$work/probe.so"
(cd "$work" && python3 "$root/tools/terrarium_pico_voyage_pause_compare.py" "$base" "$candidate" "$work/probe.so")
