"""Check identity, coverage and hard limits. Show hourly medians for trend review."""
import argparse
import hashlib
import json
from pathlib import Path
from statistics import median

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('log', type=Path)
parser.add_argument('--binary', type=Path, default=Path('build/vitals-blood'))
parser.add_argument('--accelerated', type=Path, help='Pair a 92-minute run with a separate churn log')
parser.add_argument('--exit-record', type=Path, help='External shutdown observation for an early close')
args = parser.parse_args()
if args.exit_record and not args.accelerated:
    parser.error('--exit-record requires --accelerated')
minimum = 5520 if args.accelerated else 28800
header, *records = [json.loads(line) for line in args.log.read_text().splitlines()]
if header['sha256'] != hashlib.sha256(args.binary.read_bytes()).hexdigest():
    raise SystemExit('Wrong executable for this endurance record')
if header['seconds'] < minimum:
    raise SystemExit('Short test cannot qualify')
summary = records.pop() if records and records[-1].get('completed') else None
if not records:
    raise SystemExit('No samples')
elapsed = [r['elapsed'] for r in records]
peak = max(r['rss_kib'] for r in records)
if peak >= 25 * 1024 or any(r['write_bytes'] for r in records):
    raise SystemExit('RSS or monitoring writes exceeded the specification')
if elapsed[0] > 1 or any(not 0 < b-a <= 120 for a, b in zip(elapsed, elapsed[1:])):
    raise SystemExit('Incomplete sampling coverage')
print(f'{len(records)} samples, {elapsed[-1]:.1f} s, peak {peak} KiB, zero writes')
for hour in range(int(elapsed[-1] // 3600) + 1):
    block = [r for r in records if hour * 3600 <= r['elapsed'] < (hour + 1) * 3600]
    if block:
        print('hour', hour + 1, 'samples', len(block), 'median KiB',
              median(r['rss_kib'] for r in block), 'median fds', median(r['fds'] for r in block))
if elapsed[-1] < minimum:
    raise SystemExit('Insufficient elapsed time')
if args.exit_record:
    observed = json.loads(args.exit_record.read_text())
    if (summary or observed['pid'] != header['pid'] or observed['sha256'] != header['sha256']
            or observed['elapsed'] != elapsed[-1] or observed['requested_seconds'] != header['seconds']
            or observed['exit_code'] != 0 or observed['write_bytes'] or observed['peak_kib'] >= 25600):
        raise SystemExit('Invalid shutdown observation')
elif not summary or elapsed[-1] < header['seconds']:
    raise SystemExit('Pending full duration and normal shutdown')
elif (summary['cycles'] != len(records) - 1 or summary['peak_rss_kib'] != peak
        or summary['write_bytes'] != 0):
    raise SystemExit('Inconsistent final summary')
if args.accelerated:
    info, start, *runs, done = map(json.loads, args.accelerated.read_text().splitlines())
    if info['sha256'] != header['sha256'] or info['mode'] != 'accelerated':
        raise SystemExit('Accelerated executable or mode mismatch')
    if (len(runs) != 10 or done.get('completed') is not True or done['exit_code'] != 0
            or done['children'] != 500 or done['cycles'] != 100):
        raise SystemExit('Incomplete churn test')
    samples = [start['baseline']]
    for i, row in enumerate(runs, 1):
        loaded, cleared = row['loaded'], row['cleared']
        if row['batch'] != i or loaded['opened'] != 50 or cleared['matches'] != 0:
            raise SystemExit(f'Invalid churn or retained files in batch {i}')
        samples.extend([loaded, cleared])
    if not all(row['loaded']['matches'] > 0 for row in runs):
        raise SystemExit('Missing evidence of cached process files in one or more batches')
    if any(s['write_bytes'] or max(s['rss_kib'], s['peak_kib']) >= 25600 for s in samples):
        raise SystemExit('Churn resource limit exceeded')
    print('500 children, 100 cycles, all observed process handles cleared after each batch')
print('Duration, identity, sampled limits and shutdown verified. Review growth over time.')
