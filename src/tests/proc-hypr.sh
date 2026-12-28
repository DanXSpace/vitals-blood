#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
${CC:-cc} -O2 -Wall -Wextra -Werror -o build/proc-hypr tests/proc-hypr.c processes.c -lSDL3 -ljson-c
ulimit -c 0
timeout 10 build/proc-hypr
