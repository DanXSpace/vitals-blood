#!/bin/sh
# Run inside an active Wayland session. Keep the window visible throughout.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
xml=$(pkg-config --variable=pkgdatadir wayland-protocols)/stable/presentation-time/presentation-time.xml
wayland-scanner client-header "$xml" "$dir/presentation.h"
wayland-scanner private-code "$xml" "$dir/presentation.inc"
cp ./*.h "$dir"
cp host.c "$dir/native.inc"
cp tests/host-present.c "$dir/host.c"
if [ "${1:-}" = "--app" ];then
  cp ./*.blood "$dir"
  for source in ./*.c;do
    if [ "$source" != ./host.c ];then cp "$source" "$dir";fi
  done
  (cd "$dir" && BLOOD_CPU=generic blood build --release --opt 3 -o probe)
else
  cc -Wall -Wextra -Werror -O2 -DHOST_ONLY "$dir/host.c" -lSDL3 -lcairo -lfontconfig -lwayland-client -lm -o "$dir/probe"
fi
python3 - "$dir/probe" <<'PY'
import os, subprocess, sys, time
probe=sys.argv[1]
command=[probe]
cold=os.environ.get("PRESENT_COLD")=="1"
if cold:
    import pathlib, shutil, tempfile
    with_root=pathlib.Path("../build").resolve()
    with_root.mkdir(exist_ok=True)
    scratch=tempfile.TemporaryDirectory(dir=with_root)
    root=pathlib.Path(scratch.name)
    # Copy bytes into new inodes. Do not evict anyone else's shared pages.
    for line in subprocess.check_output(["ldd",probe],text=True).splitlines():
        if "linux-vdso" in line:continue
        path=pathlib.Path(line.split("=>")[-1].strip().split()[0])
        assert path.is_absolute() and path.is_file(), line
        shutil.copy(path,root/path.name)
    shutil.copy(probe,root/"app")
    loader,=root.glob("ld-linux*")
    command=[str(loader),"--library-path",str(root),str(root/"app")]
    files=list(root.iterdir())
    subprocess.run(command[:-1]+["--list",command[-1]],stdout=subprocess.DEVNULL,check=True)
    print("private cold set",len(files),"files",sum(f.stat().st_size for f in files),"bytes",flush=True)
failed=0
for n in range(int(os.getenv("PRESENT_PAIRS", "0"))*2 or 1):
    if cold:
        for path in files:
            with path.open("rb") as f:
                if n%2==0:
                    os.fsync(f.fileno())
                    os.posix_fadvise(f.fileno(),0,0,os.POSIX_FADV_DONTNEED)
                else:
                    f.read()
        for attempt in range(10):
            pages=sum(map(int,subprocess.check_output(
                ["fincore","-n","-o","PAGES",*files],text=True).split()))
            if n%2 or pages==0:break
            time.sleep(.05)
            for path in files:
                with path.open("rb") as f:
                    os.posix_fadvise(f.fileno(),0,0,os.POSIX_FADV_DONTNEED)
        print("cold" if n%2==0 else "warm","resident pages",pages,flush=True)
        if (n%2==0)!=(pages==0):sys.exit("invalid cache state")
    else:
        with open(probe,"rb") as f:
            if n%2==0:
                os.fsync(f.fileno())
                os.posix_fadvise(f.fileno(),0,0,os.POSIX_FADV_DONTNEED)
                print("executable eviction requested",flush=True)
            else:
                f.read()
                print("executable preloaded",flush=True)
    os.environ["HOST_MEASURE_START_NS"] = str(time.monotonic_ns())
    with subprocess.Popen(command) as proc:
        if os.getenv('PRESENT_RESIZE'):
            sys.path.insert(0,os.path.abspath('../tests'))
            from measure import await_window,dispatch
            tile=await_window(proc)
            if not tile['floating']:
                dispatch(proc,tile['address'],'float',', action = "on"')
            import socket,re
            addr=tile["address"]
            assert re.fullmatch('0x[0-9a-fA-F]+',addr)
            control=os.environ['XDG_RUNTIME_DIR']+'/hypr/'+os.environ['HYPRLAND_INSTANCE_SIGNATURE']+'/.socket.sock'
            t=time.monotonic()
            while proc.poll() is None and time.monotonic()-t<3.55:
                x=800+int(480*abs((time.monotonic()-t)%1-.5))
                with socket.socket(socket.AF_UNIX) as sock:
                    sock.settimeout(.2)
                    sock.connect(control)
                    sock.sendall(f'dispatch hl.dsp.window.resize({{ window = "address:{addr}", x = {x}, y = 720, relative = false }})'.encode())
                    reply=sock.recv(256)
                    if reply.strip()!=b'ok':break
                time.sleep(.0025)
        failed=max(failed,proc.wait(timeout=10)!=0)
sys.exit(failed)
PY
