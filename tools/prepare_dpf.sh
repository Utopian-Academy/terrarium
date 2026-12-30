#!/usr/bin/env bash
# Fetch the exact plugin framework Terrarium is tested with and apply the
# fixes in plugin/patches. Safe to run again. Used by people and by CI alike.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
dpf="$root/plugin/dpf"
commit=b2db699be0a10fb06690313ac5e097bfb4fe5d66
if [[ ! -e "$dpf" ]]; then
  git clone --no-checkout https://github.com/DISTRHO/DPF.git "$dpf"
  git -C "$dpf" -c core.autocrlf=false checkout --detach "$commit"
  git -C "$dpf" submodule update --init --recursive
fi
if [[ "$(git -C "$dpf" rev-parse HEAD)" != "$commit" ]]; then
  echo "plugin/dpf is not at $commit; move it aside and run this again." >&2
  exit 1
fi
for patch in "$root"/plugin/patches/*.patch; do
  if git -C "$dpf" apply --reverse --check "$patch" 2>/dev/null; then
    echo "already applied: $(basename "$patch")"
  else
    git -C "$dpf" apply --whitespace=nowarn "$patch"
    echo "applied: $(basename "$patch")"
  fi
done
