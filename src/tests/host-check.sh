#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
cc -std=c17 -Wall -Wextra -Werror -O2 tests/host-smoke.c host.c -lSDL3 -lcairo -lfontconfig -lwayland-client -lm -o "$dir/smoke"
cc -std=c17 -Wall -Wextra -Werror -O2 tests/host-pixels.c -lSDL3 -lcairo -lfontconfig -lwayland-client -lm -o "$dir/pixels"
"$dir/pixels"
"$dir/smoke"
