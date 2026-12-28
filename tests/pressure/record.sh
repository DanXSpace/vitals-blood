#!/usr/bin/env bash
set -euo pipefail
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
mkdir -p "$dir/root"/{dev,proc}
cc -Wall -O2 -static "$(dirname "$0")/guest.c" -o "$dir/root/init"
(cd "$dir/root" && find . | cpio -o -H newc --quiet >../ramdisk)
truncate -s 16M "$dir/io"
truncate -s 512M "$dir/swap"
chmod 600 "$dir/swap"
mkswap "$dir/swap" >/dev/null
timeout 420 qemu-system-x86_64 -accel kvm -cpu host -m 256 -smp 1 -nodefaults -no-reboot \
  -display none -serial stdio -nic none -kernel "/usr/lib/modules/$(uname -r)/vmlinuz" \
  -initrd "$dir/ramdisk" -append 'console=ttyS0 quiet panic=1 psi=1' \
  -drive file="$dir/io",if=virtio,format=raw,readonly=on,throttling.iops-read=50 \
  -drive file="$dir/swap",if=virtio,format=raw >"$dir/serial"
if ! grep -q "^COMPLETE" "$dir/serial"; then cat "$dir/serial" >&2; exit 1; fi
echo "phase,elapsed_ms,cpu_pct,cpu_psi_bp,memory_psi_bp,io_psi_bp,available_bp"
tr -d "\r" <"$dir/serial" | sed -n "s/^TRACE,//p"
