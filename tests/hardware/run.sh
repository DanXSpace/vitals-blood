#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
root="$work/root"
mkdir -p "$root"/{dev,proc,sys,tmp,run/test,usr/bin,usr/lib,usr/share/fonts,etc/fonts}
ln -s usr/lib "$root/lib"
ln -s usr/lib "$root/lib64"
ln -s usr/bin "$root/bin"
iasl -p "$work/battery" tests/hardware/battery.asl
tests/guest/build.sh "$root"
ln "$root/init" "$root/usr/bin/load-test"
mkdir "$work/probe"
cp src/*.blood "$work/probe/"
cp tests/hardware/verify.blood "$work/probe/main.blood"
(cd "$work/probe" && BLOOD_CPU=generic blood build --release --opt 3 -o "$root/usr/bin/proc-bench")
cp tests/hardware/exercise "$root/exercise"
cp "${BINARY:-build/vitals-blood}" "$root/usr/bin/vitals-blood"
for tool in bash sway swaymsg grep sleep head; do cp "/usr/bin/$tool" "$root/usr/bin/"; done
for exe in "$root"/usr/bin/*; do
  [[ $exe == */load-test ]] && continue
  ldd "$exe" | awk '/=> \//{print $3} /^\s*\//{print $1}'
done | sort -u | while read -r lib; do cp -L "$lib" "$root/usr/lib/"; done
cp -L /usr/lib/{ld-linux-x86-64.so.2,libxkbcommon.so.0,libwayland-cursor.so.0,libwayland-egl.so.1} "$root/usr/lib/"
cp -r /usr/share/xkeyboard-config-2 "$root/usr/share/"
cp "$(fc-match -f '%{file}' monospace)" "$root/usr/share/fonts/"
echo '<fontconfig><dir>/usr/share/fonts</dir><cachedir>/run/test/cache</cachedir></fontconfig>' >"$root/etc/fonts/fonts.conf"
echo 'tester:x:1000:1000::/run/test:/usr/bin/bash' >"$root/etc/passwd"
(cd "$root" && find . | cpio -o -H newc --quiet >../ramdisk)
sha256sum "${BINARY:-build/vitals-blood}"
python3 tests/hardware/wake.py "$work/qmp" &
watch=$!
timeout 70 "${QEMU:-qemu-system-x86_64}" -accel kvm -cpu "${VM_CPU:-Nehalem}" -smp 2 -m 1280 -nodefaults -no-reboot \
  -qmp "unix:$work/qmp,server=on,wait=off" -acpitable file="$work/battery.aml" -display none -nic none -serial stdio -kernel "/usr/lib/modules/$(uname -r)/vmlinuz" \
  -initrd "$work/ramdisk" -append 'console=ttyS0 quiet panic=1 psi=1' | tee "$work/log"
wait "$watch"
grep -q 'Guest returned from sleep' "$work/log"
grep -q 'GUEST PASS' "$work/log"
