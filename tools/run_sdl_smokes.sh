#!/usr/bin/env bash
# Linux-only isolated software-renderer entry-point smoke.
set -euo pipefail
build="$(cd "$1" && pwd)"
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/home" "$work/config"
export HOME="$work/home" XDG_CONFIG_HOME="$work/config"
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
"${CXX:-g++}" -std=c++17 -shared -fPIC $(pkg-config --cflags sdl2) \
  "$root/tools/terrarium_sdl_smoke.cpp" $(pkg-config --libs sdl2) -ldl -o "$work/hook.so"
"$build/terrarium" --version
for biome in meadow sky ocean; do
  for target in terrarium terrarium-pico; do
    echo "=== $target $biome ==="
    args=(--biome "$biome" --watersheds --microclimates --tps 30)
    if [[ "$target" == terrarium ]]; then
      args+=(--windowed --kiosk --patch "$work/$biome.txt")
    else
      args+=(--scale 2 --seed 1234 --tps 60)
    fi
    timeout --preserve-status 15s env LD_PRELOAD="$work/hook.so" "$build/$target" "${args[@]}" 2>&1 | tee "$work/$target.log"
    grep -Eq 'SDL_SMOKE frames=[1-9][0-9]* sampled_changes=[1-9][0-9]* .*graceful_quit_posted=1' "$work/$target.log"
    [[ "$target" != terrarium ]] || grep -q '^terrarium-patch 1$' "$work/$biome.txt"
  done
done
# Drive the actual desktop keyboard path, including paused B and single-step.
echo "=== desktop B-key pause/transition/step ==="
timeout --preserve-status 15s env LD_PRELOAD="$work/hook.so" TERRARIUM_SDL_BIOME_TEST=1 "$build/terrarium" --biome meadow --windowed --kiosk --patch "$work/biome.txt" --tps 30 2>&1 | tee "$work/biome.log"
grep -q 'SDL_BIOME paused=1 wetland=1 stable=1 stepped=1 resumed=1' "$work/biome.log"
