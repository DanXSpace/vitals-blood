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
  cat >src/main.blood <<'EOF'
namespace fixture
pub fn main() fails {std.sys.IoError}{
    provide {std.sys.Host}{std.sys.Stdio.write_out("fixture\n")?}
}
EOF
  printf 'build: src/main.blood\n\tmkdir -p build\n\tcd src && blood build -o ../build/vitals-blood\n.PHONY: build\n' >Makefile
  echo fixture >README.md
  echo MIT >LICENSE
  printf 'Package { name: "fixture", version: "1.0.0", toolchain: "0.0.25", entry: "fixture.main" }\n' >src/package.blood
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
