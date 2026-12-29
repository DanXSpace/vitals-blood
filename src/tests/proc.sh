#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
${CC:-cc} -O2 -Wall -Wextra -Werror ${CFLAGS:-} -o build/proc-test tests/proc.c processes.c -lSDL3 -ljson-c
timeout 10 build/proc-test
${CC:-cc} -O2 -Wall -Wextra -Werror -shared -fPIC -o build/proc-test.so processes.c -lSDL3 -ljson-c
timeout 10 python3 tests/proc-windows.py
${CC:-cc} -O2 -Wall -Wextra -Werror ${CFLAGS:-} -o build/proc-lifetime tests/proc-lifetime.c processes.c -Wl,--wrap=clock_gettime -lSDL3 -ljson-c
(ulimit -c 0; timeout 10 build/proc-lifetime)
(ulimit -n 64; timeout 10 build/proc-lifetime)
${CC:-cc} -O2 -Wall -Wextra -Werror ${CFLAGS:-} -o build/proc-pressure tests/proc-pressure.c processes.c -Wl,--wrap=opendir -Wl,--wrap=fopen -lSDL3 -ljson-c
timeout 10 build/proc-pressure
timeout 10 build/proc-pressure fd
timeout 10 build/proc-pressure user
