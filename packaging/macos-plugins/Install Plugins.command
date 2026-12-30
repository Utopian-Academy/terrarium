#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if ! xcrun --find clang++ >/dev/null 2>&1; then
  echo "Reopen this installer after Apple Command Line Tools finish installing."
  xcode-select --install
  exit 1
fi
# DPF invokes its metadata exporter using an absolute path.
stage=$(mktemp -d /tmp/terrarium-build.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
echo "Building Terrarium's plugins for this Mac. This takes a few minutes."

cp -R Makefile plugin src "$stage/"
cd "$stage"
make -j2 vst3 lv2_sep
make -j2 DPF_BUILD_DIR=build-clap EDITOR_FLAGS=-DTERRARIUM_DIRECT_EDITOR=1 clap
xcrun clang plugin/dpf/utils/lv2-ttl-generator/lv2_ttl_generator.c -o bin/generate
for lib in bin/terrarium-vat.lv2/*.dylib; do codesign --force --sign - "$lib"; done
(cd bin/terrarium-vat.lv2 && ../generate "$PWD/terrarium-vat_dsp.dylib" && test -s manifest.ttl)
base="$HOME/Library/Audio/Plug-Ins"
for format in vst3 clap lv2; do
  bundle="terrarium-vat.$format"
  if [[ "$format" != lv2 ]]; then codesign --force --sign - "bin/$bundle"; fi
  dest="$base/$(echo "$format" | tr a-z A-Z)"
  mkdir -p "$dest"
  if [[ -e "$dest/$bundle" ]]; then mv "$dest/$bundle" "$dest/$bundle.previous-$(date +%s)"; fi
  ditto "bin/$bundle" "$dest/$bundle"
done
make -j2 DPF_BUILD_DIR=build-au EDITOR_FLAGS=-DTERRARIUM_AU=1 au
bundle=terrarium-vat.component
plutil -lint "bin/$bundle/Contents/Info.plist"
codesign --force --sign - "bin/$bundle"
codesign --verify "bin/$bundle"
dest="$base/Components"
mkdir -p "$dest"
if [[ -e "$dest/$bundle" ]]; then mv "$dest/$bundle" "$dest/$bundle.previous-$(date +%s)"; fi
ditto "bin/$bundle" "$dest/$bundle"
open "$base" || true
# macOS notices a new Audio Unit only after its registrar restarts, and then
# takes a moment. Without this Apple's check reports a component not found.
echo "Checking the Audio Unit with Apple's auval..."
killall -9 AudioComponentRegistrar 2>/dev/null || true
found=
for _ in 1 2 3 4 5 6 7 8 9 10; do
  if /usr/bin/auval -a 2>/dev/null | grep -q 'aumi Tera UtAc'; then found=1; break; fi
  sleep 2
done
if [[ -z "$found" ]]; then
  echo "VST3, CLAP and LV2 are installed. macOS has not picked up the Audio Unit yet:"
  echo "restart your Mac, then run: auval -v aumi Tera UtAc"
  exit 1
fi
if ! /usr/bin/auval -v aumi Tera UtAc; then
  echo "VST3, CLAP and LV2 are installed, but the Audio Unit failed Apple's check."
  echo "Do not use the Logic MIDI effect. The log above says why."
  exit 1
fi
echo "Installed VST3, CLAP, LV2 and the Audio Unit. Rescan plugins in your DAW."
