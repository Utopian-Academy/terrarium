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
  if [[ "$format" == vst3 ]]; then
    "$work/$format" "$artifact" --short-read
    "$work/$format" "$artifact" --suspended | tee "$work/vst3-suspended.log"
    cmp "$work/$format.log" "$work/vst3-suspended.log"
  fi
  if [[ "$format" == clap || "$format" == lv2 ]]; then
    if [[ "$format" == clap ]]; then
      "${CXX:-g++}" -std=c++17 -O2 -I"$dpf/distrho/src" "$root/tools/terrarium_clap_state_check.cpp" -ldl -o "$work/clap-state"
      "$work/clap-state" "$artifact"
      "$work/clap-state" "$artifact" --short-read
      "$work/$format" "$artifact" --burst 2>&1 | tee "$work/$format-burst.log"
      if grep -qiE 'assertion failure|FAIL ' "$work/$format-burst.log"; then exit 1; fi
      cmp "$work/$format.log" "$work/$format-burst.log"
    fi
    "${CXX:-g++}" -std=c++17 -O2 -I"$dpf/distrho/src" "$root/tools/terrarium_${format}_multi_check.cpp" -ldl -pthread -o "$work/$format-multi"
    "$work/$format-multi" "$artifact" | tee "$work/$format-multi-single.log"
    "$work/$format-multi" "$artifact" --partner-solo | tee "$work/$format-multi-partner.log"
    for mode in paired concurrent migrated; do
      "$work/$format-multi" "$artifact" "--$mode" | tee "$work/$format-multi-$mode.log"
      grep '^first ' "$work/$format-multi-$mode.log" | cmp "$work/$format-multi-single.log" -
      if [[ "$mode" != migrated ]]; then
        grep '^partner ' "$work/$format-multi-$mode.log" | cmp "$work/$format-multi-partner.log" -
      fi
    done
    if [[ "$format" == lv2 ]]; then
      "$work/$format-multi" "$artifact" --suspended | tee "$work/$format-suspended.log"
      cmp "$work/$format-multi-single.log" "$work/$format-suspended.log"
    fi
  fi
done
test -f "$build/bin/terrarium-vat.lv2/terrarium-vat_ui.so"
