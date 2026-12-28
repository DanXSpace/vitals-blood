"""Exercise the installed release build in a private compositor without changing the user's session."""
import argparse, hashlib, json, os, pathlib, subprocess as sp, tempfile, time

def run(exe, seconds):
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
            env['XDG_STATE_HOME']=name
            theme=temp/'omarchy/current/theme/colors.toml'
            theme.parent.mkdir(parents=True)
            theme.write_text('background = "#161a20"\nforeground = "#c8d3ec"\n')
            config=temp/'vitals-blood/config.toml'
            config.parent.mkdir()
            config.write_text('font_size = 19\nanimations = false\nsort_by = "invalid"\n')
            app=sp.Popen([exe],env=env)
            def window(n):
                if n.get("pid")==app.pid: return n
                for child in n.get("nodes",[]):
                    found=window(child)
                    if found:return found
            time.sleep(.6)
            if not window(send("-t","get_tree")):raise RuntimeError("No mapped Vitals window")
            print(json.dumps(dict(sha256=digest,seconds=seconds,pid=app.pid)),flush=True)
            from PIL import Image
            def check(colour,identifier):
                time.sleep(.8)
                target=pathlib.Path('build')/(identifier+'.png')
                sp.run(['grim',str(target)],env=env,check=True)
                im=Image.open(target).convert('RGB')
                print(identifier,im.size,im.getpixel((3,3)))
                assert im.getpixel((3,3))==colour
                assert len(im.getcolors(100000))>60
                if identifier=='fractional':
                    # G in GPU and M in Memory must have a dark text core.
                    for rect in [(22,151,72,186),(400,95,505,128)]:
                        assert min(sum(pixel) for pixel in im.crop(rect).get_flattened_data())<400
            check((22,26,32),'dark')
            theme.write_text('background = "#fafafa"\nforeground = "#222222"\nblue = "#002277"\n')
            check((250,250,250),'light')
            send('output * mode 800x600')
            send('output * scale 1.25')
            check((250,250,250),'fractional')
            send('output * mode 1440x1080')
            send('output * scale 2')
            check((250,250,250),'hidpi')
            send("[pid="+str(app.pid)+"] kill")
            assert app.wait(timeout=5)==0
        finally:
            for p in (app,server):
                if p and p.poll() is None:
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
if __name__=='__main__':
    run(pathlib.Path("build/vitals-blood").resolve(),4)
