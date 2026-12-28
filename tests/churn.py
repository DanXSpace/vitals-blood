"""Exercise the candidate with real short-lived children on private Sway."""
import ctypes
import struct
import json
import os
import subprocess as sp
import time
from pathlib import Path


def churn(app, send, window, batches=10):
    root = Path('/proc') / str(app.pid)
    libc = ctypes.CDLL(None, use_errno=True)
    watched = set()
    started = time.monotonic()

    def read():
        targets = []
        for fd in (root / 'fd').iterdir():
            try:
                targets.append(os.readlink(fd))
            except FileNotFoundError:
                pass
        matched = sum(t.split(' ')[0] in watched for t in targets)
        metrics = {k: int(v.split()[0]) for line in (root / 'status').read_text().splitlines()
                   for k, v in [line.split(':', 1)] if k in ('VmHWM', 'VmRSS')}
        writes = next(int(x.split()[1]) for x in (root / 'io').read_text().splitlines()
                      if x.startswith('write_bytes:'))
        assert writes == 0 and metrics['VmHWM'] < 25 * 1024
        return dict(matches=matched, fds=len(targets), rss_kib=metrics['VmRSS'],
                    peak_kib=metrics['VmHWM'], write_bytes=writes)

    def wait_for(predicate):
        end = time.monotonic() + 6
        while time.monotonic() < end:
            assert app.poll() is None
            sample = read()
            if predicate(sample['matches']):
                return sample
            time.sleep(.08)
        raise RuntimeError(f'Unexpected number of remaining handles {sample}')

    def change(command):
        assert all(result['success'] for result in send(command)), command

    print(json.dumps(dict(baseline=read())), flush=True)
    for batch in range(batches):
        jobs = []
        watches = set()
        fd = libc.inotify_init1(os.O_NONBLOCK | os.O_CLOEXEC)
        assert fd >= 0
        try:
            for _ in range(50):
                p = sp.Popen(['/usr/bin/sleep', '30'])
                jobs.append(p)
                watched.update(f'/proc/{p.pid}/{f}' for f in ('stat', 'io'))
                watch = libc.inotify_add_watch(fd, f'/proc/{p.pid}/stat'.encode(), 0x20)
                assert watch >= 0
                watches.add(watch)
            assert len(watches) == 50
            def opened_all(_):
                try:
                    events = os.read(fd, 65536)
                except BlockingIOError:
                    return False
                for wd, mask, _, length in struct.iter_unpack('iIII', events):
                    assert length == 0
                    if mask & 0x20:
                        watches.discard(wd)
                return not watches
            wait_for(opened_all)
            time.sleep(2.5)
            loaded = read()
            loaded['opened'] = len(jobs)
            assert all(p.poll() is None for p in jobs)
            for i in range(10):
                width, height = (800, 600) if i % 2 == 0 else (1024, 720)
                change(f'output * mode {width}x{height}')
                change('workspace 2')
                time.sleep(.08)
                assert any(w['focused'] and w['name']=='2' for w in send('-t','get_workspaces'))
                change('workspace 1')
                time.sleep(.08)
                tile = window(send('-t','get_tree'))
                assert tile and tile['visible'] and tile['rect']['width']==width
                read()
        finally:
            os.close(fd)
            for p in jobs:
                p.terminate()
            for p in jobs:
                p.wait(timeout=3)
        clear = wait_for(lambda count: count == 0)
        print(json.dumps(dict(batch=batch+1, loaded=loaded, cleared=clear)), flush=True)
    change(f'[pid={app.pid}] kill')
    assert app.wait(timeout=5)==0
    print(json.dumps(dict(completed=True, children=50*batches, cycles=10*batches,
                          seconds=round(time.monotonic()-started,2), exit_code=0)), flush=True)
