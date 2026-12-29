#!/bin/bash
# Bootstrap only a newly staged initramfs.
set -euo pipefail
root=$(realpath -- "${1:?Supply a test initramfs root}")
[[ "$root" != / && -d "$root/proc" && -d "$root/dev" && ! -e "$root/init" ]]
cd "$(dirname "$0")"
BLOOD_CPU=generic blood build --release --opt 3 -o "$root/init" >&2
touch "$root/vitals-test-initramfs"
mkdir -p "$root/usr/lib"
cp -L /usr/lib/{ld-linux-x86-64.so.2,libc.so.6} "$root/usr/lib/"
if [[ ! -e "$root/lib64" ]]; then ln -s usr/lib "$root/lib64"; fi
if [[ ! -e "$root/lib" ]]; then ln -s usr/lib "$root/lib"; fi
