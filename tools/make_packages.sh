#!/usr/bin/env bash
# Put the download archives together from a finished build. Publishes nothing.
set -euo pipefail
[[ $# == 3 ]] || { echo "usage: $0 linux|windows|macos BUILD OUT" >&2; exit 2; }
system="$1"
build="$(cd "$2" && pwd)"
mkdir -p "$3"
out="$(cd "$3" && pwd)"
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python="$(command -v python3 || command -v python)"
# Python's zip keeps the executable bits and exists on every build machine.
zip_folder() { chmod -R u=rwX,go=rX "$1"; (cd "$1" && "$python" -c 'import shutil,sys; shutil.make_archive(sys.argv[1], "zip", ".")' "$(native "$2")"); }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }

plugins="$work/plugins"
mkdir -p "$plugins"
cp -R "$root/packaging/notices" "$plugins/"

case "$system" in
  linux|windows)
    cp -R "$build"/bin/terrarium-vat.{clap,vst3,lv2} "$plugins/"
    cp "$root/packaging/plugins-README.txt" "$plugins/README.txt"
    ;;
esac
case "$system" in
  linux)
    cp "$root/packaging/linux/install.sh" "$plugins/"
    find "$plugins" \( -name '*.so' -o -name '*.clap' \) -exec strip --strip-unneeded {} +
    zip_folder "$plugins" "$out/Terrarium-Plugins-Linux"
    app="$work/Terrarium"
    mkdir "$app"
    cp "$build/terrarium" "$build/terrarium-pico" "$root/LICENSE" "$app/"
    strip "$app/terrarium" "$app/terrarium-pico"
    cat > "$app/README.txt" <<'TEXT'
Terrarium for Linux x86-64: Ubuntu 22.04, Debian 12 or newer, with SDL2.
Open terrarium for the desktop world or terrarium-pico for the pixel garden.
Optional audio is not built in. The plugins are a separate download.
TEXT
    tar -C "$work" --owner=0 --group=0 -czf "$out/Terrarium-Linux-x86_64.tar.gz" Terrarium
    git -C "$root" archive --format=tar.gz --prefix=terrarium/ -o "$out/Terrarium-source.tar.gz" HEAD
    ;;
  windows)
    cp "$root/packaging/windows/Install.cmd" "$plugins/"
    # Linker by-products are not part of the plugin.
    find "$plugins" -type f \( -name '*.lib' -o -name '*.exp' -o -name '*.pdb' -o -name '*.ilk' \) -delete
    zip_folder "$plugins" "$out/Terrarium-Plugins-Windows"
    app="$work/windows-app/Windows"
    mkdir -p "$app"
    cp "$root"/packaging/windows-app/* "$root/LICENSE" "$app/"
    cp "$build/Release/terrarium.exe" "$app/Terrarium.exe"
    cp "$build/Release/terrarium-pico.exe" "$app/Terrarium-Pico.exe"
    cp "${SDL2_DLL:?set SDL2_DLL to the 64-bit SDL2.dll}" "$app/"
    zip_folder "$work/windows-app" "$out/Terrarium-Windows"
    ;;
  macos)
    cp "$root"/packaging/macos-plugins/* "$plugins/"
    chmod +x "$plugins"/*.command
    cp -R "$root/src" "$root/plugin" "$plugins/"
    # The framework, with our fixes already applied, minus its demos.
    find "$plugins/plugin/dpf" -name .git -prune -exec rm -rf {} +
    rm -rf "$plugins/plugin/dpf"/{examples,lac,tests}
    zip_folder "$plugins" "$out/Terrarium-Plugins-Mac-AU"
    app="$work/mac-app/Mac"
    mkdir -p "$app/generated"
    cp "$root"/packaging/macos-app/* "$root/LICENSE" "$app/"
    chmod +x "$app"/*.command
    cp -R "$root/src" "$app/"
    # The header CMake writes for a normal build, without needing one.
    cat > "$work/version.cmake" <<'CMAKE'
file(READ "${ROOT}/CMakeLists.txt" text)
if(NOT text MATCHES "project\\(Terrarium VERSION (([0-9]+)\\.([0-9]+)\\.([0-9]+))")
  message(FATAL_ERROR "no version in CMakeLists.txt")
endif()
set(PROJECT_NAME Terrarium)
set(PROJECT_VERSION ${CMAKE_MATCH_1})
set(PROJECT_VERSION_MAJOR ${CMAKE_MATCH_2})
set(PROJECT_VERSION_MINOR ${CMAKE_MATCH_3})
set(PROJECT_VERSION_PATCH ${CMAKE_MATCH_4})
configure_file("${ROOT}/src/terrarium_version.hpp.in" "${OUT}" @ONLY)
CMAKE
    cmake -DROOT="$root" -DOUT="$app/generated/terrarium_version.hpp" -P "$work/version.cmake"
    cp "${SDL2_DMG:?set SDL2_DMG to SDL2-2.32.4.dmg}" "$app/SDL2.dmg"
    zip_folder "$work/mac-app" "$out/Terrarium-Mac"
    ;;
  *) echo "unknown system: $system" >&2; exit 2;;
esac
ls -l "$out"
