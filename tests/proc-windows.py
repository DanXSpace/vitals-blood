"""Run the process API against an isolated Wayland compositor IPC fixture."""
import struct
import shutil
import json
import os
import pathlib
import socket
import subprocess
import tempfile
import threading

root=pathlib.Path(__file__).resolve().parents[1]
scratch=tempfile.TemporaryDirectory()
d=pathlib.Path(scratch.name)
for source in (root/'src').glob('*.blood'):
    shutil.copy(source,d)
shutil.copy(root/'tests/process_driver.blood',d/'main.blood')
subprocess.run(['blood','build','--release','-o','probe'],cwd=d,check=True)
def call(code,i=0,k=0,j=0):
    driver.stdin.write(struct.pack('<QQQQ',code,i,k,j))
    driver.stdin.flush()
    return int(driver.stdout.readline())
def get(i,k,j):return call(6,i,k,j)
def act(i,j,op):return call(7,i,j,op)
def tick():return call(3)

pid=os.getpid()
def window(address,space):
    return dict(address=address,pid=pid,workspace=dict(id=space),mapped=True,
                hidden=False,title="two windows",**{"class":"Test browser"})
clients=[window("0xdef",3),window("0xabc",1)]
active=clients[0]
dispatches=[]
def serve():
    while True:
        conn,_=listener.accept()
        with conn:
            request=conn.recv(1024)
            if request==b'j/clients':
                reply=json.dumps(clients).encode()
            elif request==b'j/activewindow':
                reply=json.dumps(active).encode()
            else:
                dispatches.append(request)
                reply=b'ok'
            conn.sendall(reply)

with tempfile.TemporaryDirectory(dir="build") as runtime:
    runtime=os.path.relpath(runtime)
    base=pathlib.Path(runtime,"hypr","fixture")
    base.mkdir(parents=True)
    os.environ.update(XDG_RUNTIME_DIR=runtime,HYPRLAND_INSTANCE_SIGNATURE='fixture')
    listener=socket.socket(socket.AF_UNIX)
    listener.bind(str(base/".socket.sock"))
    listener.listen()
    events=socket.socket(socket.AF_UNIX)
    events.bind(str(base/".socket2.sock"))
    events.listen()
    driver=subprocess.Popen([d/'probe'],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    threading.Thread(target=serve,daemon=True).start()
    assert call(1)==1
    stream,_=events.accept()
    stream.sendall(b"movewindow>>abc,3\n")
    assert call(2)==1
    def changed(payload):
        stream.sendall(payload)
        return call(2)

    assert changed(b"activewindow>>foo,legacy\n")==1
    assert changed(b"activewindowv2>>abc\n")==1
    titles=(b"windowtitle>>abc\nwindowtitlev2>>abc,workspace monitor openwindow\n"
            b"activewindow>>foo,window 1\nactivewindowv2>>abc\n")
    assert sum(changed(titles) for _ in range(1000))==0
    assert changed(b"activewindowv2>>def\n")==1
    assert changed(b"activewindowv2>>def\n")==0
    assert changed(b"activewindowv2>>\n")==1
    assert changed(b"activewindowv2>>abc\n")==1
    assert changed(titles*100+b"movewindowv2>>abc,1,1\n")==1
    for name in [b"workspace",b"focusedmon",b"openwindow",b"closewindow",
                 b"movewindow",b"monitoradded",b"workspacev2",b"activespecial",b"pin",
                 b"focusedmonv2",b"activewindowv2",b"togglegroup",b"moveintogroup",
                 b"moveoutofgroup"]:
        # A stream can split an event key or its payload between reads.
        for byte in name+b">>f":
            assert changed(bytes([byte]))==0
        assert changed(b"ff\n")==1
    assert changed(b"windowtitlev2>>abc,"+b"x"*9000+b"workspace\n")==0
    assert changed(b"activewindowv2>>fff\n")==0
    stream.close()
    assert call(2)==1
    assert call(1)==1
    stream,_=events.accept()
    assert changed(b"activewindowv2>>fff\n")==1
    tick()
    def group():
        matches=[i for i in range(call(5)) if get(i,11,0) and get(i,3,0)==pid]
        assert len(matches)==1
        return matches[0]
    row=group()
    assert get(row,5,0)==2
    assert [get(row,6,j) for j in (0,1)]==[1,3]
    assert get(row,4,0)==2  # fixture plus driver child
    assert get(row,14,0)==1
    unknown=2**64-1
    assert get(row,0,0)==unknown and get(row,15,0)==0
    with subprocess.Popen(["sleep","5"]) as child:
        try:
            tick()
            row=group()
            assert get(row,4,0)==3
            parent=next(i for i in range(call(5)) if not get(i,11,0) and get(i,3,0)==pid)
            probe=next(i for i in range(call(5)) if get(i,3,0)==driver.pid)
            assert get(row,0,0)==get(parent,0,0)+get(probe,0,0)!=unknown and get(row,15,0)==1
            tick()
            row=group()
            assert get(row,0,0)!=unknown and get(row,15,0)==0
        finally:
            child.terminate()
    assert act(row,1,0)
    assert b'address:0xdef' in dispatches[-1]
    active=dict(clients[0])
    del active["hidden"]
    assert not act(row,1,0)
    for attrs in (dict(mapped=False),dict(hidden=True)):
        active=dict(clients[0],**attrs)
        assert not act(row,1,0)
    active=dict(clients[0],workspace=dict(id=8))
    assert not act(row,1,0)
    active=clients[1]
    assert not act(row,1,0)
    clients[0]["workspace"]["id"]=4
    assert not act(row,1,0)
    assert call(4)==1
    row=group()
    assert call(4)==0
    clients[0]["title"]="renamed window"
    assert call(4)==1
    clients.clear()
    assert not act(row,1,0)
    assert len(dispatches)==6
    assert call(4)==1
    assert get(group(),5,0)==0
    assert not act(group(),0,0)
    driver.stdin.close()
    assert driver.wait(timeout=3)==0
print("ok: shared usage, workspace ordering, verified focus, stale targets and closed windows")
