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
    for f in (root / 'src').glob('*.blood'):
        shutil.copy(f, d)
    manifest = d / 'package.blood'
    manifest.write_text(manifest.read_text().replace(
        '"host.c", "processes.c", "metrics.c", "sampler.c"', '"fixture.c"'))
    values = [[int(r[k]) for k in ('elapsed_ms', 'cpu_pct', 'cpu_psi_bp',
              'memory_psi_bp', 'io_psi_bp', 'available_bp')] for r in rows]
    assert all(900 <= b[0]-a[0] <= 1500 for a,b in zip(values,values[1:]))
    data = ',\n'.join('{' + ','.join(map(str, v)) + '}' for v in values)
    (d / 'recorded.h').write_text('static const U trace[][6] = {\n'+data+'\n};\n')
    shutil.copy(root / 'tests/fixture.c', d)
    subprocess.run(['blood','build','--release','--opt','z','-o','probe'],cwd=d,check=True)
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
