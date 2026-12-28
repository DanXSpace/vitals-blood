"""Record aggregate CPU, available memory and PSI only. No task identities."""
import argparse
import csv
from pathlib import Path
import sys
import time

def read(cpu):
    counters = list(map(int, Path('/proc/stat').read_text().splitlines()[0].split()[1:9]))
    total = sum(counters)
    idle = counters[3] + counters[4]
    mem = {s.split(':')[0]: int(s.split()[1]) for s in Path('/proc/meminfo').read_text().splitlines()}
    available = 10000 * mem['MemAvailable'] // mem['MemTotal']
    pressure = []
    for resource in ['cpu','memory','io']:
        row = Path('/proc/pressure', resource).read_text().splitlines()[0].split()
        assert row[0] == 'some' and row[1].startswith('avg10=')
        pressure.append(round(100 * float(row[1].split('=')[1])))
    if cpu:
        dt = total-cpu[0]
        assert dt > 0 and idle >= cpu[1]
        usage = 100 - (100 * (idle-cpu[1]) + dt//2)//dt
        writer.writerow([round((time.monotonic()-start)*1000),usage,*pressure,available])
    return total,idle

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds',type=int,default=90)
    args=parser.parse_args()
    writer=csv.writer(sys.stdout,lineterminator='\n')
    writer.writerow(['elapsed_ms','cpu_pct','cpu_psi_bp','memory_psi_bp','io_psi_bp','available_bp'])
    start=time.monotonic()
    previous=read(None)
    for tick in range(1,args.seconds+1):
        time.sleep(max(0,start+tick-time.monotonic()))
        previous=read(previous)
