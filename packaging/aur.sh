#!/usr/bin/env bash
# Produce reviewable recipes for the approved GitHub release without uploading.
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(realpath "${1:-dist}")
(cd "$out" && sha256sum -c SHA256SUMS)
for package in vitals-blood vitals-blood-bin; do
  dest="$out/aur/$package"
  mkdir -p "$dest"
  {
    sed -e '/^# Local/d' -e '/^source=/,$d' "$out/$package/PKGBUILD"
    echo "url='https://github.com/DanXSpace/vitals-blood'"
    if [[ $package == vitals-blood ]]; then
      cat <<'RECIPE'
_sdk=blood-0.0.25-linux-x86_64.tar.gz
source=("$url/releases/download/v$pkgver/$pkgname-$pkgver.tar.gz"
        "https://github.com/anomalyco/blood/releases/download/v0.0.25/$_sdk")
noextract=("$_sdk")
RECIPE
      sed -n "/^sha256sums=/s/)$/\n            '0c5e90877eda2a174500dbe02f37b35b0c5e771a7e60919b3eb42cb517fd7e84')/p" "$out/$package/PKGBUILD"
      cat <<'RECIPE'

prepare() {
  mkdir -p "$srcdir/compiler"
  bsdtar -xf "$_sdk" -C "$srcdir/compiler"
}

build() {
  cd "$pkgname-$pkgver"
  make build BLOOD="$srcdir/compiler/blood"
}

RECIPE
    else
      echo 'source=("$url/releases/download/v$pkgver/vitals-blood-$pkgver-linux-x86_64.tar.gz")'
      grep '^sha256sums=' "$out/$package/PKGBUILD"
      echo
    fi
    sed -n '/^package()/,$p' "$out/$package/PKGBUILD"
  } >"$dest/PKGBUILD"
  (cd "$dest" && makepkg --printsrcinfo >.SRCINFO)
done
