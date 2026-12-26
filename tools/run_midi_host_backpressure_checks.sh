#!/usr/bin/env bash
# Actual Linux ABI acceptance for bounded output, not real DAW/hardware.
# Arguments are patched CLAP, VST3 DSP, and LV2 DSP module files.
set -euo pipefail
[[ $# == 3 ]]
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
mkdir -p "$work/home" "$work/config";export HOME="$work/home" XDG_CONFIG_HOME="$work/config"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$root/plugin" "$root/tools/terrarium_midi_delivery_check.cpp" -o "$work/native"
"$work/native"
for pair in clap vst3 lv2; do
 "${CXX:-g++}" -std=c++17 -O2 -I"$root/plugin/dpf/distrho/src" "$root/tools/terrarium_${pair}_backpressure_check.cpp" -ldl -pthread -o "$work/$pair"
done
"$work/clap" "$1";"$work/vst3" "$2";"$work/lv2" "$3"
"${CXX:-g++}" -std=c++17 -O2 -I"$root/plugin/dpf/distrho/src" "$root/tools/terrarium_clap_rate_resume_check.cpp" -ldl -o "$work/rate"
"$work/rate" "$1"
