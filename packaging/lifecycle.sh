#!/usr/bin/env bash
# Exercise pacman in a disposable root using the host's installed dependency records.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
packaging/release.sh "$work/dist"
for package in vitals-blood vitals-blood-bin; do
  root="$work/root-$package"
  mkdir -p "$root"/{var/lib/pacman/local,var/log,etc,usr}
  cp /var/lib/pacman/local/ALPM_DB_VERSION "$root/var/lib/pacman/local/"
  for dep in glibc sdl3 cairo fontconfig wayland json-c libxkbcommon; do
    cp -r "/var/lib/pacman/local/$dep-$(pacman -Q "$dep"|cut -d' ' -f2)" "$root/var/lib/pacman/local/"
  done
  provider=$(awk '/^%/{provides=$0=="%PROVIDES%"} provides&&/^ttf-font(=|$)/{print FILENAME;exit}' /var/lib/pacman/local/*/desc)
  test -n "$provider"
  cp -r "$(dirname "$provider")" "$root/var/lib/pacman/local/"
  pac=(fakeroot pacman --config /etc/pacman.conf --root "$root" --dbpath "$root/var/lib/pacman"
    --logfile "$root/var/log/pacman.log" --noconfirm)
  dir="$work/dist/$package"
  for release in 1 2; do
    sed -i "s/^pkgrel=.*/pkgrel=$release/" "$dir/PKGBUILD"
    (cd "$dir" && makepkg --cleanbuild --nocolor --nosign)
    "${pac[@]}" -U "$dir/$package-1.0.0-$release-x86_64.pkg.tar.zst"
    "${pac[@]}" -Q "$package"|grep -Fx "$package 1.0.0-$release"
    cmp build/vitals-blood "$root/usr/bin/vitals-blood"
    desktop-file-validate "$root/usr/share/applications/vitals-blood.desktop"
    python3 tests/endurance.py --binary "$root/usr/bin/vitals-blood" --seconds 2
  done
  "${pac[@]}" -R "$package"
  test -z "$(find "$root/usr" -type f -print -quit)"
  echo "PASS $package install, launch, upgrade, removal"
done
