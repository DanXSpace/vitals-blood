"""Compare GUI defaults under private Sway and btop with a drained PTY.
Run from project root. Supply an extracted Arch Mission Center usr directory.
"""
import argparse,json,os,pathlib,pty,signal,subprocess as sp,tempfile,termios,threading,time
P=pathlib.Path
arg=argparse.ArgumentParser(description=__doc__)
arg.add_argument("usr",type=P)
arg.add_argument("--seconds",type=int,default=20)
a=arg.parse_args()
usr=a.usr.resolve()
schema=usr/'share/glib-2.0/schemas'
sp.run(['glib-compile-schemas',schema],check=True)
def stats(group):
    cpu=rss=0
    names=[]
    for proc in P('/proc').glob('[0-9]*'):
        try:
            if os.getpgid(int(proc.name))!=group:continue
            name=(proc/'comm').read_text().strip()
            if name not in ('missioncenter','missioncenter-m','vitals-blood','btop'):continue
            names.append(name)
            rss+=int((proc/'smaps_rollup').read_text().split('Rss:')[1].split()[0])
            for task in (proc/'task').iterdir():
                cpu+=int((task/'schedstat').read_text().split()[0])
        except (OSError,IndexError):pass
    return cpu,rss,names
def drain(fd):
    try:
        while os.read(fd,65536):pass
    except OSError:pass
def close(p):
    try:os.killpg(p.pid,signal.SIGTERM)
    except ProcessLookupError:pass
    try:p.wait(timeout=3)
    except sp.TimeoutExpired:os.killpg(p.pid,signal.SIGKILL);p.wait()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,HOME=d,XDG_CONFIG_HOME=d,XDG_RUNTIME_DIR=d,XDG_CACHE_HOME=d,
             WLR_BACKENDS='headless',WLR_LIBINPUT_NO_DEVICES='1',WLR_RENDERER='pixman',
             GSK_RENDERER='cairo',GSETTINGS_BACKEND='memory',GSETTINGS_SCHEMA_DIR=str(schema),
             XDG_CURRENT_DESKTOP='sway',TERM='xterm-256color',NO_AT_BRIDGE='1')
    for key in ('DISPLAY','WAYLAND_DISPLAY','HYPRLAND_INSTANCE_SIGNATURE','SWAYSOCK','DBUS_SESSION_BUS_ADDRESS'):
        env.pop(key,None)
    cfg=P(d)/'sway.conf'
    cfg.write_text('swaybg_command -\nxwayland disable\ndefault_border none\noutput * mode 1024x720\n')
    server=sp.Popen(['sway','--unsupported-gpu','-c',cfg],env=env,start_new_session=True,stdout=sp.DEVNULL)
    try:
        time.sleep(.6)
        env['WAYLAND_DISPLAY']=next(f.name for f in P(d).glob('wayland-*') if f.is_socket())
        env['SWAYSOCK']=str(next(P(d).glob('sway-ipc.*.sock')))
        mc=['bwrap','--ro-bind','/','/','--dev','/dev','--tmpfs','/tmp','--bind',d,d,'--unshare-net',
            '--tmpfs','/usr/share','--setenv','PATH',str(usr/'bin')+':/usr/bin']
        for f in P('/usr/share').iterdir():
            if not f.is_symlink() and f.is_dir() and f.name!='missioncenter':mc+=['--ro-bind',f,f]
        mc+=['--ro-bind',usr/'share/missioncenter','/usr/share/missioncenter']
        mc+=['dbus-run-session','--','missioncenter']
        for label,cmd in [('missioncenter',mc),('vitals',['build/vitals-blood']),('btop',['btop'])]:
            r,w=pty.openpty()
            termios.tcsetwinsize(w,(38,125))
            p=sp.Popen(cmd,env=env,start_new_session=True,stdin=w,stdout=w,stderr=w if label=='btop' else None)
            os.close(w)
            threading.Thread(target=drain,args=(r,),daemon=True).start()
            try:
                time.sleep(3)
                if p.poll()!=None:raise RuntimeError(label+' failed to start')
                if label!='btop':
                    tree=json.loads(sp.check_output(['swaymsg','-rt','get_tree'],env=env))
                    assert 'app_id' in str(tree) and any(v in str(tree).lower() for v in ('missioncenter','vitals'))
                cpu,rss,names=stats(p.pid)
                t=time.monotonic()
                time.sleep(a.seconds)
                end,mem,after=stats(p.pid)
                elapsed=time.monotonic()-t
                assert p.poll()==None and end>cpu
                print(json.dumps(dict(label=label,elapsed=elapsed,threads_cpu_pct=(end-cpu)/1e7/elapsed,
                   rss_kib=[rss,mem],processes=[names,after])),flush=True)
            finally:close(p);os.close(r)
    finally:close(server)
