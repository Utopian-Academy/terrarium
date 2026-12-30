#!/usr/bin/env bash
# Publish the exact files a Plugins run built and tested, with their page.
#   tools/publish_release.sh RUN TAG        checks everything, publishes nothing
#   tools/publish_release.sh RUN TAG --go   publishes it as a preview release
set -euo pipefail
[[ $# == 2 || ( $# == 3 && "$3" == --go ) ]] || { echo "usage: $0 RUN TAG [--go]" >&2; exit 2; }
run="$1" tag="$2" go="${3:-}"
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+$ ]] || { echo "unexpected tag: $tag" >&2; exit 2; }
root="$(cd "$(dirname "$0")/.." && pwd)"
repo="${GITHUB_REPOSITORY:-Utopian-Academy/terrarium}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

read -r sha branch result name < <(gh api "repos/$repo/actions/runs/$run" \
  --jq '[.head_sha, .head_branch, (.conclusion // "running"), .name] | join(" ")')
echo "Run $run: $name on $branch at $sha, $result"
if [[ -n "$go" ]]; then
  [[ "$name" == Plugins && "$branch" == main && "$result" == success ]] ||
    { echo "only a finished, fully passed Plugins run on main can be published" >&2; exit 1; }
fi

gh run download "$run" -R "$repo" -n terrarium-release-copy -D "$work/files"
cd "$work/files"
sha256sum -c SHA256SUMS.txt
BASE="https://github.com/$repo/releases/download/$tag" COMMIT="$sha" python3 - "$root/packaging/release-page.md" > "$work/page.md" <<'PY'
import os, re, sys
page = open(sys.argv[1], encoding="utf-8").read()
for key, value in {"BASE": os.environ["BASE"], "COMMIT": os.environ["COMMIT"],
                   "CHECKSUMS": open("SHA256SUMS.txt").read().strip()}.items():
    page = page.replace("{{" + key + "}}", value)
linked = set(re.findall(re.escape(os.environ["BASE"]) + r"/([^)\s]+)", page))
if "{{" in page or linked != set(os.listdir(".")):
    sys.exit(f"the page and the files differ: {sorted(linked ^ set(os.listdir('.')))}")
sys.stdout.write(page)
PY
echo "=== the page ==="
cat "$work/page.md"
[[ -n "$go" ]] || { echo "=== checked, nothing published ==="; exit 0; }
version="${tag#v}"
gh release create "$tag" ./* -R "$repo" --target "$sha" --prerelease \
  --title "Terrarium ${version%-preview.*}, Installer Preview ${version##*.}" --notes-file "$work/page.md"
