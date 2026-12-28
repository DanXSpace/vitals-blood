"""Exercise Blood alert thresholds on the recorded, quiet desktop workload."""
import csv
from pathlib import Path
import shutil
import subprocess
import tempfile

with open('docs/results/revision2/desktop.csv') as trace:
    rows = list(csv.DictReader(trace))
assert len(rows) == 90
with tempfile.TemporaryDirectory() as tmp:
    target = Path(tmp)
    for source in Path('src').glob('*.blood'):
        shutil.copy(source, target)
    manifest = target / 'package.blood'
    native = '"host.c", "processes.c", "metrics.c", "sampler.c"'
    config = manifest.read_text()
    assert native in config
    manifest.write_text(config.replace(native, '"fixture.c"'))
    shutil.copy('tests/fixture.c', target)
    cases = []
    for row in rows:
        cpu, mem, io = [int(row[x + '_psi_bp']) for x in ('cpu', 'memory', 'io')]
        available = int(row['available_bp'])
        usage = int(row['cpu_pct'])
        cases.extend([
            f'assert severity(0,{usage},{cpu},{available})==0',
            f'assert severity(1,{mem},{mem},{available})==0',
            f'assert severity(2,{io},{io},{available})==0',
        ])
    (target / 'quiet_tests.blood').write_text(
        'namespace vitals\ntest "desktop control" {\n' + '\n'.join(cases) + '\n}\n')
    subprocess.run(['blood', 'test'], cwd=target, check=True)
    print('PASS', len(cases), 'quiet desktop threshold checks')
