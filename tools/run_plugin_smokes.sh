#!/usr/bin/env bash
# Linux ABI host smoke for actual compiled CLAP, VST3 and LV2 DSP modules.
# Not an editor/DAW or a physical realtime hardware test.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$(cd "$1" && pwd)"
dpf="$(cd "${2:-$root/plugin/dpf}" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/home" "$work/config"
export HOME="$work/home" XDG_CONFIG_HOME="$work/config"
for format in clap vst3 lv2; do
  "${CXX:-g++}" -std=c++17 -O2 -I"$dpf/distrho/src" "$root/tools/terrarium_${format}_smoke.cpp" -ldl -o "$work/$format"
  case "$format" in
    clap) artifact="$build/bin/terrarium-vat.clap";;
    vst3) artifact="$build/bin/terrarium-vat.vst3/Contents/x86_64-linux/terrarium-vat.so";;
    lv2) artifact="$build/bin/terrarium-vat.lv2/terrarium-vat_dsp.so";;
  esac
  "$work/$format" "$artifact" 2>&1 | tee "$work/$format.log"
  if grep -qiE 'assertion failure|FAIL ' "$work/$format.log"; then exit 1; fi
done
test -f "$build/bin/terrarium-vat.lv2/terrarium-vat_ui.so"
