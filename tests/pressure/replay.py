"""Feed recorded guest observations to the compiled Blood application."""
import csv
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
with Path(__file__).with_name("guest.csv").open() as f:
    rows = list(csv.DictReader(f))
assert len(rows) == 311
with tempfile.TemporaryDirectory() as tmp:
    d = Path(tmp)
    import sys
    sys.path.insert(0, str(root / "tests"))
    import fixture
    shutil.copy(root / "tests/pressure/guest.csv",d)
    fixture.build(root,d)
    env = dict(os.environ, EVENTS=','.join(['2']*(len(rows)-1)), XDG_CONFIG_HOME=tmp,
               WIDTH='1040', HEIGHT='720', PRESSURE='recorded')
    frames = subprocess.check_output([d / 'probe'], env=env, text=True,
                                     cwd=d,timeout=20).split('FRAME\n')[1:]
assert len(frames)==len(rows)
previous = None
changes = []
for row, f in zip(rows, frames):
    level = next((x for x in ['Critical','Warning'] if x+' ·' in f), '')
    subject = next((x for x in ['Memory stalls','I/O stalls','CPU '] if
                    any(line.startswith(x) and '≥' in line for line in f.splitlines())), '')
    assert bool(level)==bool(subject)
    state = (level,subject)
    if previous != state:
        print(row['phase'],row['elapsed_ms'],level,subject or 'quiet')
        changes.append((row['phase'], level, subject))
    previous=state
assert changes == [
    ('quiet','',''), ('memory','Critical','Memory stalls'),
    ('recover1','Warning','Memory stalls'), ('recover1','',''),
    ('io','Warning','I/O stalls'), ('recover2','',''),
    ('cpu','Warning','CPU '), ('recover3','','')]
