#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p "$HOME/.vst3"
cp -R terrarium-vat.vst3 "$HOME/.vst3/"
mkdir -p "$HOME/.lv2" "$HOME/.clap"
cp -R terrarium-vat.lv2 "$HOME/.lv2/"
cp terrarium-vat.clap "$HOME/.clap/"
echo "Installed CLAP, LV2 and VST3. Rescan plugins in your DAW."
