import json, os, pathlib, subprocess as sp, tempfile, time

def run(root):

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
            cmd=['bwrap','--unshare-net','--unshare-pid','--die-with-parent',
                 '--ro-bind',str(root),'/', '--dev','/dev','--proc','/proc','--tmpfs','/tmp','--tmpfs','/run',
                 '--bind',name,'/run/user/test','--chdir','/tmp','--clearenv',
                 '--setenv','HOME','/tmp','--setenv','PATH','/usr/bin',
                 '--setenv','XDG_RUNTIME_DIR','/run/user/test','--setenv','WAYLAND_DISPLAY',displays[0].name,
                 ]
            def mapped(n):
                if n.get("app_id")=="vitals-blood":return n
                for child in n.get("nodes",[]):
                    found=mapped(child)
                    if found:return found
            # Keep PID 1 alive while gio backgrounds the desktop application.
            app=sp.Popen(cmd+['/usr/bin/bash','-c','gio launch /usr/share/applications/vitals-blood.desktop && sleep 10'],env=env)
            for i in range(50):
                time.sleep(.1)
                tile=mapped(send('-t','get_tree'))
                if tile:break
            assert tile and tile['rect']['width']==1024, 'No Vitals desktop window'
            print('Desktop entry opened',tile['app_id'],tile['rect'])
            send('[con_id='+str(tile['id'])+'] kill')
            time.sleep(.25)
            assert not mapped(send('-t','get_tree'))
        finally:
            for p in (app,server):
                if p and p.poll() is None:
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
if __name__=='__main__':
    import sys
    run(sys.argv[1])
