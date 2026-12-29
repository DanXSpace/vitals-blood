"""Only signal disposable children created by this test. Keep desktop APIs stubbed."""
from pathlib import Path
import os, resource, shutil, signal, struct, subprocess, sys, tempfile, time

root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    for src in (root/'src').glob('*.blood'):
        shutil.copy(src,d)
    shutil.copy(root/'tests/process_driver.blood',d/'main.blood')
    proc=d/'processes.blood'
    proc.write_text(proc.read_text().replace('Desktop.clipboard(data)','data.len()>1')
                    .replace('Desktop.url(url)','url.len()>8'))
    subprocess.run(['blood','build','--release','-o','probe'],cwd=d,check=True)
    for limit in (64,4096):
        def restrict():
            resource.setrlimit(resource.RLIMIT_NOFILE,(limit,limit))
        driver=subprocess.Popen([d/'probe'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                env=dict(os.environ,HYPRLAND_INSTANCE_SIGNATURE=''),preexec_fn=restrict)
        def call(code,i=0,k=0,j=0):
            driver.stdin.write(struct.pack('<QQQQ',code,i,k,j))
            driver.stdin.flush()
            return int(driver.stdout.readline())
        def find(pid):
            call(3)
            return next(i for i in range(call(5)) if call(6,i,3)==pid)
        def row(child):
            i=find(child.pid)
            assert call(6,i,9)==os.getpid() and call(6,i,7)>0
            return i
        def wait_state(child,stopped):
            for _ in range(100):
                if (Path(f'/proc/{child.pid}/status').read_text().split('State:')[1].strip()[0]=='T')==stopped:
                    return
                time.sleep(.01)
            raise AssertionError('Unexpected process state')
        try:
            assert not call(7,find(driver.pid),0,1)
            for op,sig in [(1,signal.SIGTERM),(2,signal.SIGKILL)]:
                child=subprocess.Popen(['sleep','20'])
                try:
                    i=row(child)
                    assert call(6,i,0)==2**64-1
                    assert all(call(7,i,0,k) for k in (5,6,7))
                    assert call(7,i,0,3)
                    wait_state(child,True)
                    i=row(child)
                    assert call(7,i,0,4)
                    wait_state(child,False)
                    assert call(7,i,0,op)
                    assert child.wait(timeout=3)==-sig
                    assert not call(7,i,0,op)
                finally:
                    if child.poll() is None:child.kill();child.wait()
            if os.getuid()!=0:
                child=subprocess.Popen([sys.executable,'-c','''import ctypes,sys
for line in sys.stdin:
    assert ctypes.CDLL(None).prctl(4,int(line),0,0,0)==0
    print('ok',flush=True)'''],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
                try:
                    for allowed in (1,0,1):
                        child.stdin.write(f'{allowed}\n');child.stdin.flush()
                        assert child.stdout.readline()=='ok\n'
                        if not allowed:assert not call(7,i,0,6)
                        i=row(child)
                        assert bool(call(6,i,14)&2)==bool(allowed)
                finally:
                    child.stdin.close();child.wait(timeout=3)
        finally:
            driver.stdin.close()
            assert driver.wait(timeout=3)==0
        print('PASS disposable child actions, owner recovery and stale targets at fd limit',limit)
