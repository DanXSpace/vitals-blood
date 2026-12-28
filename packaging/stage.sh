#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Use inside a staged source or binary tree. Never modify the running desktop.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$(realpath -m -- "${2:?Supply a staging directory}")
if [[ "$root" = / || ! -d "$root" ]]; then
  echo "Supply an existing staging directory other than /." >&2
  exit 1
fi
files=(bin/vitals-blood share/applications/vitals-blood.desktop
       share/icons/hicolor/scalable/apps/vitals-blood.svg share/licenses/vitals-blood/LICENSE)
inputs=(build/vitals-blood packaging/vitals-blood.desktop packaging/vitals-blood.svg LICENSE)
for i in "${!files[@]}"; do
  file="$root/usr/${files[i]}"
  [[ "$(realpath -m -- "$file")" == "$file" ]] || exit 1
  case "$1" in
    install)
      mode=644
      if ((i == 0)); then mode=755; fi
      install -Dm "$mode" "${inputs[i]}" "$file";;
    remove)
      if [[ -e "$file" ]]; then
        cmp -s "${inputs[i]}" "$file" || { echo "Preserving modified $file" >&2; exit 1; }
        rm -- "$file"
      fi;;
    *) echo "usage: $0 install|remove STAGING_DIRECTORY" >&2; exit 2;;
  esac
done
