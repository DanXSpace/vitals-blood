#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'chmod -R u+rwX -- "$work/image" 2>/dev/null || true; rm -r -- "$work"' EXIT
root=$work/image
mkdir -p "$work"/{db/local,archives} "$root"/{usr/bin,var/cache/pacman/pkg,var/lib/pacman,var/log,etc,proc,dev,tmp}
chmod 1777 "$root/tmp"
ln -s /var/lib/pacman/sync "$work/db/sync"
pacman --dbpath "$work/db" -Sp --print-format '%f %h %l' glibc sdl3 cairo fontconfig wayland json-c libxkbcommon ttf-dejavu >"$work/list"
while read -r file digest url; do
  target="$work/archives/$file"
  if [[ $url == file://* ]]; then
    ln -s "${url#file://}" "$target"
  elif [[ -n ${ARCH_CACHE:-} && -f $ARCH_CACHE/$file ]]; then
    ln -s "$(realpath "$ARCH_CACHE/$file")" "$target"
  else
    curl --proto '=https' --proto-redir '=https' --max-time 90 --retry 2 -fsSL "$url" -o "$target"
  fi
  echo "$digest  $target" | sha256sum -c --quiet
done <"$work/list"
echo "Verified $(wc -l <"$work/list") runtime archives against repository hashes"
printf '[options]\nArchitecture = auto\nSigLevel = Required DatabaseOptional\nLocalFileSigLevel = Optional\n' >"$work/pacman.conf"
image_pacman(){
  bwrap --unshare-user --uid 0 --gid 0 --unshare-pid --unshare-net --cap-add CAP_SYS_CHROOT \
    --ro-bind / / --proc /proc --dev /dev --bind "$root" /mnt --proc /mnt/proc --dev /mnt/dev \
    --ro-bind /usr/bin/vercmp /mnt/usr/bin/vercmp -- pacman --config "$work/pacman.conf" \
    --root /mnt --cachedir /mnt/var/cache/pacman/pkg --dbpath /mnt/var/lib/pacman \
    --logfile /mnt/var/log/pacman.log --noconfirm "$@"
}
image_pacman -U "$work"/archives/*.pkg.tar.zst
for package in vitals-blood vitals-blood-bin; do
  dir="${PACKAGE_DIR:-$PWD/dist}/$package"
  image_pacman -U "$dir/$package-1.0.0-1-x86_64.pkg.tar.zst"
  cmp "$root/usr/bin/vitals-blood" build/vitals-blood
  python3 tests/launcher.py "$root"
  mkdir "$work/$package"
  cp "$dir"/{PKGBUILD,*.tar.gz} "$work/$package/"
  (
    cd "$work/$package"
    sed -i 's/^pkgrel=1$/pkgrel=2/' PKGBUILD
    makepkg --cleanbuild --nosign --nocolor
  )
  image_pacman -U "$work/$package/$package-1.0.0-2-x86_64.pkg.tar.zst"
  image_pacman -Q "$package" | grep -Fx "$package 1.0.0-2"
  cmp "$root/usr/bin/vitals-blood" build/vitals-blood
  python3 tests/launcher.py "$root"
  image_pacman -R "$package"
  test ! -e "$root/usr/bin/vitals-blood"
  test ! -e "$root/usr/share/applications/vitals-blood.desktop"
  echo "PASS $package fresh install, desktop launch, upgrade, relaunch and removal"
done
