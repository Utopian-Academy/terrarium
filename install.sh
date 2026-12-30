#!/bin/sh
set -eu
cd "$(dirname "$0")"

if ! (command -v cmake && command -v g++ && command -v make &&
      command -v pkg-config && pkg-config --exists sdl2) >/dev/null; then
    if ! command -v apt-get >/dev/null || ! command -v sudo >/dev/null; then
        echo "Install CMake, g++, Make, pkg-config and SDL2 development headers, then retry." >&2
        exit 1
    fi
    sudo apt-get install cmake g++ make pkg-config libsdl2-dev
fi

build=cmake-build-installer
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DTERRARIUM_BUILD_PLUGIN=OFF
cmake --build "$build" --target terrarium terrarium-pico --parallel "${JOBS:-2}"

bin="$HOME/.local/bin"
install -d "$bin"
install -m 755 "$build/terrarium" "$build/terrarium-pico" "$bin/"
echo 'Installed! Run ~/.local/bin/terrarium --windowed or ~/.local/bin/terrarium-pico'
