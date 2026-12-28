"""Exercise the installed release build in a private compositor without changing the user's session."""
import argparse, hashlib, json, os, pathlib, subprocess as sp, tempfile, time

def run(exe, seconds, *, accelerated=False):
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix='vitals-soak-') as name:
        temp = pathlib.Path(name)
        cfg = temp/'sway.conf'
        cfg.write_text("xwayland disable\nswaybg_command -\ndefault_border none\noutput * mode 1024x720\n")
        env = dict(os.environ, XDG_RUNTIME_DIR=name, XDG_CONFIG_HOME=name, WLR_BACKENDS="headless", WLR_LIBINPUT_NO_DEVICES="1", WLR_RENDERER="pixman", XDG_CURRENT_DESKTOP="sway")
        for key in ('WAYLAND_DISPLAY','SWAYSOCK','DISPLAY','HYPRLAND_INSTANCE_SIGNATURE','DBUS_SESSION_BUS_ADDRESS'):
            env.pop(key,None)
        server=sp.Popen(['sway','--unsupported-gpu','-c',str(cfg)],env=env,stdout=sp.DEVNULL)
        app=None
        try:
            for _ in range(100):
                sockets=list(temp.glob('sway-ipc.*.sock'))
                displays=[f for f in temp.glob("wayland-*") if f.is_socket()]
                if sockets and displays: break
                time.sleep(.05)
            env.update(SWAYSOCK=str(sockets[0]),WAYLAND_DISPLAY=displays[0].name)
            def send(*args):
                return json.loads(sp.check_output(['swaymsg','-s',str(sockets[0]),'-r',*args],env=env,timeout=5))
            app=sp.Popen([exe],env=env)
            def window(n):
                if n.get("pid")==app.pid: return n
                for child in n.get("nodes",[]):
                    found=window(child)
                    if found:return found
            time.sleep(.6)
            if not window(send("-t","get_tree")):raise RuntimeError("No mapped Vitals window")
            if accelerated:
                from churn import churn
                print(json.dumps(dict(sha256=digest, mode="accelerated")), flush=True)
                return churn(app, send, window)
            print(json.dumps(dict(sha256=digest,seconds=seconds,pid=app.pid)),flush=True)
            start=time.monotonic()
            cycle=0
            samples=[]
            while True:
                if app.poll() is not None:raise RuntimeError("Vitals exited early")
                t=time.monotonic()-start
                root=pathlib.Path('/proc')/str(app.pid)
                rss=int((root/'smaps_rollup').read_text().split('Rss:')[1].split()[0])
                writes=int(next(x.split()[1] for x in (root/'io').read_text().splitlines() if x.startswith('write_bytes:')))
                print(json.dumps(dict(elapsed=round(t,2),rss_kib=rss,write_bytes=writes,fds=len(list((root/'fd').iterdir())))),flush=True)
                samples.append((rss,writes,len(list((root/'fd').iterdir()))))
                if t>=seconds:break
                if cycle%5==0:
                    # Exercise resize, visibility and short-lived processes in the private session.
                    send("output * mode "+("800x600" if cycle%10==0 else "1024x720"))
                    send("workspace 2")
                    time.sleep(.3)
                    send("workspace 1")
                    with sp.Popen(['sleep','1.2']) as child:child.wait()
                cycle+=1
                time.sleep(max(0,min(60,seconds-(time.monotonic()-start))))
            send("[pid="+str(app.pid)+"] kill")
            assert app.wait(timeout=5)==0
            peak=max(x[0] for x in samples)
            writes=max(x[1] for x in samples)
            base=min(16,len(samples)-1)
            growth=samples[-1][0]-samples[base][0]
            print(json.dumps(dict(completed=True,cycles=cycle,peak_rss_kib=peak,write_bytes=writes,
                  rss_change_after_warmup_kib=growth,fd_range=[min(x[2] for x in samples),max(x[2] for x in samples)])),flush=True)
            assert peak<25*1024 and writes==0
        finally:
            for p in (app,server):
                if p and p.poll() is None:
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--seconds',type=int,default=28800)
    parser.add_argument('--binary',type=pathlib.Path,default=pathlib.Path('build/vitals-blood'))
    parser.add_argument('--accelerated', action='store_true',
                        help='Use a separate 500-child, 100-cycle test without simulating elapsed time')
    args=parser.parse_args()
    run(args.binary.resolve(),args.seconds,accelerated=args.accelerated)
