#!/bin/sh
# Export a single commit, build the exported ZIP, and leave only verified assets.
set -eu
cd "$(dirname "$0")/.."
py=${PYTHON:-python3}
if [ -n "$(git status --porcelain)" ]; then
  echo "Commit changes before exporting a release" >&2
  exit 1
fi
commit=$(git rev-parse HEAD)
version=$("$py" -c 'import sys; sys.path.insert(0, "tools"); from version import VERSION; print(VERSION)')
prefix="DarkCore-KD87A-$version"
dest="$PWD/build/release-$version"
if [ -e "$dest" ]; then
  echo "Output already exists: $dest" >&2
  exit 1
fi
mkdir -p build
work=$(mktemp -d "$PWD/build/export.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
out="$work/assets"
mkdir "$out"
git archive --format=zip --prefix="$prefix/" -o "$out/$prefix-Source.zip" "$commit"
git archive --format=zip -o "$out/$prefix-Wiki.zip" "$commit:docs/wiki"
unzip -q "$out/$prefix-Source.zip" -d "$work"
(
  cd "$work/$prefix"
  sh tools/build.sh > "$work/tests.log"
  "$py" tests/run.py >> "$work/tests.log"
  sh tools/test-windows.sh >> "$work/tests.log"
  tr -d '\r' < "$work/tests.log" > "$work/results.txt"
  cat "$work/results.txt"
  diff -u docs/Test-results.txt "$work/results.txt"
  "$py" tools/bundle.py
  cp build/DarkCore-KD87A.bin build/"$prefix"-*-Win64.zip docs/Test-results.txt "$out/"
  cp CHANGELOG.md "$out/RELEASE.md"
)
(
  cd "$out"
  shasum -a 256 *.zip *.bin *.txt *.md >SHA256SUMS
  shasum -a 256 -c SHA256SUMS
)
mv "$out" "$dest"
echo "$commit -> $dest"
