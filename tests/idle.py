"""Exercise the installed release build in a private compositor without changing the user's session."""
import argparse, hashlib, json, os, pathlib, subprocess as sp, tempfile, time

def run(exe, seconds, samples=3):
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix='vitals-soak-') as name:
        temp = pathlib.Path(name)
        cfg = temp/'sway.conf'
        cfg.write_text("xwayland disable\nswaybg_command -\ndefault_border none\noutput * mode 1261x1390\n")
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
            # Only the disposable compositor receives window commands.
            # Use live Hyprland observations and the regular palette.
            appenv=dict(os.environ,WAYLAND_DISPLAY=str(displays[0].resolve()))
            appenv.pop('DISPLAY',None)
            app=sp.Popen([exe],env=appenv)
            def window(n):
                if n.get("pid")==app.pid: return n
                for child in n.get("nodes",[]):
                    found=window(child)
                    if found:return found
            time.sleep(.6)
            tile=window(send("-t","get_tree"))
            assert tile and tile["rect"]["width"]==1261 and tile["rect"]["height"]==1390
            print(json.dumps(dict(sha256=digest,seconds=seconds,pid=app.pid)),flush=True)
            from measure import observe,field
            def reading():
                stats=observe(app.pid)
                io=pathlib.Path('/proc')/str(app.pid)/'io'
                stats.update(reads=field(io,'syscr'),writes=field(io,'syscw'))
                return stats
            results=[]
            time.sleep(3)
            prev=reading()
            print(json.dumps(prev),flush=True)
            for n in range(samples):
                time.sleep(seconds)
                sample=reading()
                elapsed=sample['t_ns']-prev['t_ns']
                pct=100*(sample['cpu_ns']-prev['cpu_ns'])/elapsed
                if prev['threads']!=sample['threads'] or pct<=0:
                    raise RuntimeError('Incomplete CPU observation')
                if sample['reads']<=prev['reads'] or sample['writes']<=prev['writes']:
                    raise RuntimeError('No collection or output observed')
                if sample['write_bytes']:
                    raise RuntimeError('Storage writes detected')
                main=str(app.pid)
                ui=100*(sample['per_thread_ns'][main]-prev['per_thread_ns'][main])/elapsed
                results.append(pct)
                print(json.dumps(dict(sample,cpu_pct=pct,ui_pct=ui,other_pct=pct-ui)),flush=True)
                prev=sample
            send("[pid="+str(app.pid)+"] kill")
            assert app.wait(timeout=5)==0
            return results
        finally:
            for p in (app,server):
                if p and p.poll() is None:
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--seconds',type=int,default=20)
    parser.add_argument('--binary',type=pathlib.Path,default=pathlib.Path('build/vitals-blood'))
    parser.add_argument('--compare',type=pathlib.Path)
    parser.add_argument('--samples', type=int, help='successive intervals for a single binary')
    args=parser.parse_args()
    if args.seconds <= 0 or (args.samples is not None and (args.samples <= 0 or args.compare)):
        parser.error('use positive intervals and reserve --samples for single-binary tests')
    if not args.compare:
        values=run(args.binary.resolve(), args.seconds, samples=args.samples or 3)
        if max(values)>=0.5:
            raise SystemExit(1)
    else:
        import statistics
        variants=[args.compare.resolve(),args.binary.resolve()]
        trials=[[],[]]
        for i in range(5):
            for k,exe in enumerate(variants):
                trials[k].extend(run(exe,args.seconds,samples=1))
        for exe,values in zip(variants,trials):
            print(json.dumps(dict(binary=exe.name,errors=0,trials=len(values),
                  median=statistics.median(values),low=min(values),high=max(values),
                  within_budget=max(values)<0.5)))
        if max(trials[1])>=0.5:raise SystemExit(1)
