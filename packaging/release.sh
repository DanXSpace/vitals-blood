#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Assemble archives and checksummed local Arch recipes, without uploading.
set -euo pipefail
out=$(realpath -m -- "${1:-dist}")
cd "$(dirname "$0")/.."
version=1.0.0
name="vitals-blood-$version"
epoch=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct 2>/dev/null || echo 0)}
[[ -x build/vitals-blood && -f LICENSE && -f README.md && -f Makefile ]] ||
  { echo "Run make build in the project root first." >&2; exit 1; }
grep -Fq "version: \"$version\"" src/package.blood
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
src=$stage/$name
bin=$stage/$name-linux-x86_64
mkdir -p "$src"/{src,tests} "$bin"/{build,packaging}
cp LICENSE README.md Makefile "$src/"
cp LICENSE README.md "$bin/"
cp -r packaging "$src/"
cp packaging/{stage.sh,vitals-blood.desktop,vitals-blood.svg} "$bin/packaging/"
cp build/vitals-blood "$bin/build/"
shopt -s nullglob
cp src/*.{c,h,blood,lock} "$src/src/"
for item in src/tests tests/*.{c,h,py,sh,blood,tsv} tests/fixtures tests/pressure tests/hardware docs GLOSSARY.md decisions.tsv; do
  if [[ -e $item ]]; then cp -r --parents "$item" "$src/"; fi
done
if [[ -f SPEC.md ]]; then cp -L SPEC.md "$src/"; fi
if [[ -d tools ]]; then
  mkdir -p "$src/tools"
  for item in tools/*.{c,py,sh}; do cp "$item" "$src/tools/"; done
fi
for package in vitals-blood vitals-blood-bin; do
  dir=$name
  if [[ "$package" == vitals-blood-bin ]]; then dir=$name-linux-x86_64; fi
  archive=$dir.tar.gz
  tar -C "$stage" --sort=name --owner=0 --group=0 --numeric-owner --mtime="@$epoch" \
    --mode='u+rwX,go+rX,go-w' -cf - "$dir" | gzip -n >"$stage/$archive"
  sha=$(sha256sum "$stage/$archive" | cut -c1-64)
  mkdir "$stage/$package"
  cp "$stage/$archive" "$stage/$package/"
  sed "s/@SHA256@/$sha/" "packaging/$package/PKGBUILD" >"$stage/$package/PKGBUILD"
  (cd "$stage/$package" && makepkg --printsrcinfo >.SRCINFO)
done
(cd "$stage" && sha256sum "$name.tar.gz" "$name-linux-x86_64.tar.gz" >SHA256SUMS)
cp "$stage"/*.tar.gz "$stage/SHA256SUMS" "$out/"
cp -r "$stage"/vitals-blood{,-bin} "$out/"
