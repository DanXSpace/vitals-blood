#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build both package types, using only disposable staging directories.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
case ${1:-fixture} in
fixture)
  mkdir -p "$work/project/src" "$work/project/tests"
  cp -r packaging "$work/project/"
  cd "$work/project"
  printf '#include <stdio.h>\nint main(void) { puts("fixture"); }\n' >src/main.c
  printf 'build: src/main.c\n\tmkdir -p build\n\tcc -o build/vitals-blood src/main.c\n.PHONY: build\n' >Makefile
  echo fixture >README.md
  echo MIT >LICENSE
  printf 'version: "1.0.0"\n' >src/package.blood
  make build
  ;;
project)
  make build
  ;;
*) echo "usage: $0 [fixture|project]" >&2; exit 2;;
esac
desktop-file-validate packaging/vitals-blood.desktop
mkdir "$work/expected"
packaging/stage.sh install "$work/expected"
packaging/stage.sh remove "$work/expected"
[[ -z $(find "$work/expected" -type f -print -quit) ]]
packaging/stage.sh install "$work/expected"
packaging/release.sh "$work/dist"
(cd "$work/dist" && sha256sum -c SHA256SUMS)
for package in vitals-blood vitals-blood-bin; do
  (
    cd "$work/dist/$package"
    PKGDEST=$PWD SRCDEST=$PWD BUILDDIR=$PWD makepkg --cleanbuild --nocolor --nosign
    pkgs=(*.pkg.tar.zst)
    [[ ${#pkgs[@]} = 1 ]]
    pacman -Qp "${pkgs[0]}" | grep -Fx "$package 1.0.0-1"
    mkdir root
    bsdtar -C root -xf "${pkgs[0]}" usr
    diff -r "$work/expected/usr" root/usr
    if [[ ${1:-fixture} = fixture ]]; then
      [[ $(root/usr/bin/vitals-blood) = fixture ]]
    fi
  )
done
echo "Both Arch package payloads verified."
