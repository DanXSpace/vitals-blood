#!/bin/bash
# Inspect only this candidate in an isolated Wayland session. Delete traces on exit.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -r -- "$dir"' EXIT
export TRACE="$dir/log"
export APP="$PWD/build/vitals-blood"
cat > "$dir/probe" <<'SCRIPT'
#!/bin/sh
exec strace -D -qq -f -yy -s 0 -o "$TRACE" -e trace=openat,creat,connect,socket,write,writev,pwrite64,unlink,rename,truncate,execve "$APP"
SCRIPT
chmod +x "$dir/probe"
python3 tests/endurance.py --seconds 8 --binary "$dir/probe"
test -s "$TRACE"
python3 - "$TRACE" <<'PY'
import sys,re
lines=open(sys.argv[1]).readlines()
forbidden=['openat.*O_(WRONLY|RDWR|CREAT|TRUNC)',r'socket\(AF_INET',r'connect.*AF_INET',
           r'(writev?|pwrite64)\(\d+</(?!memfd:|dev/null)',r'(creat|rename|unlink|truncate)\(']
bad=False
for pattern in forbidden:
    hits=[l for l in lines if re.search(pattern,l)]
    print(pattern,len(hits))
    if hits:bad=True
print('exec count',sum('execve(' in l for l in lines))
assert not bad
PY
