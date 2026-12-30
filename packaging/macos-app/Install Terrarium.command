#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if ! xcrun --find clang++ >/dev/null 2>&1; then
  echo 'Finish installing Apple Command Line Tools, then double-click this installer again.'
  xcode-select --install
  exit 1
fi
work=$(mktemp -d)
trap 'hdiutil detach "$work/disk" >/dev/null 2>&1 || true' EXIT
hdiutil attach -readonly -nobrowse -mountpoint "$work/disk" SDL2.dmg
framework="$work/disk/SDL2.framework"
dest="$HOME/Applications"
mkdir -p "$dest"
build_app() {
  local name="$1"
  shift
  local app="$work/$name.app"
  local contents="$app/Contents"
  echo "Building $name..."
  mkdir -p "$contents/MacOS" "$contents/Frameworks"
  ditto "$framework" "$contents/Frameworks/SDL2.framework"
  xcrun clang++ -std=c++17 -O2 -Igenerated -I"$framework/Headers" -F"$work/disk" \
    "$@" -framework SDL2 -Wl,-rpath,@executable_path/../Frameworks -o "$contents/MacOS/$name"
  cat > "$contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>$name</string>
<key>CFBundleName</key><string>$name</string>
<key>CFBundleIdentifier</key><string>org.utopian-academy.$name</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>0.70.5</string>
</dict></plist>
PLIST
  codesign --force --deep --sign - "$app"
  codesign --verify --deep "$app"
  if [[ -e "$dest/$name.app" ]]; then
    mv "$dest/$name.app" "$dest/$name-previous-$(date +%s).app"
    echo "Previous app saved in $dest"
  fi
  mv "$app" "$dest/"
}
build_app Terrarium src/main.cpp src/terrarium_{core,audio,app,glyphs,midi_names,visuals,ui,render,runtime,patch}.cpp
build_app Terrarium-Pico -DTERRA_W=200 -DTERRA_H=200 -DTERRARIUM_PICO_FRAME_INPUTS=1 -DSDL_MAIN_HANDLED src/terrarium_{pico,core}.cpp
open -R "$dest/Terrarium.app"
