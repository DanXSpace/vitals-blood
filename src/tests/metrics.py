"""Drive the public collector API with a simulated Linux tree."""
from ctypes import CDLL, c_uint64, c_void_p, c_size_t, create_string_buffer
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import subprocess

project = Path(__file__).resolve().parents[1]
scratch = TemporaryDirectory()
os.chdir(scratch.name)
subprocess.run([os.environ.get("CC", "cc"), "-shared", "-fPIC", "-Wall",
                "-Wextra", "-Werror", "-DMETRICS_FIXTURE", str(project / "metrics.c"),
                "-o", "libmetrics.so"], check=True)
m = CDLL("./libmetrics.so")
for f in (m.metric_read, m.metric_staged):
    f.argtypes = (c_uint64, c_uint64)
    f.restype = c_uint64
m.metric_text.argtypes = (c_uint64, c_uint64, c_void_p, c_size_t)
m.metric_text.restype = c_uint64
NA = 2**64 - 1


def data(path, text):
    p = Path(path)
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(str(text) + "\n")


def get(key, index=0):
    return m.metric_read(key, index)


def rows(key):
    result = []
    b = create_string_buffer(256)
    for i in range(100):
        n = m.metric_text(key, i, b, len(b))
        if n == 0:
            return result
        result.append(b.raw[:n].decode())
    raise AssertionError("unbounded rows")


def sample(ms, reset=0):
    m.metrics_collect(c_uint64(ms), reset)
    m.metrics_publish()
    m.metrics_acquire()


data("proc/stat", "cpu 100 0 0 500 0 0 0 0 100 0\ncpu0 100 0 0 400")
data("proc/meminfo", "MemTotal: 30000 kB\nMemAvailable: 18600 kB\nCached: 6200 kB")
data("proc/pressure/cpu", "some avg10=9.87 avg60=0.00 avg300=0.00 total=0")
data("proc/uptime", "133.65 100.61")
assert get(0) == NA
sample(1000, 1)
assert get(0) == NA and get(1) == 38 and get(13) == 6200 and get(27) == 6200
assert get(7) == 133 and get(8) == 987 and get(9) == NA
data("proc/stat", "cpu 110 0 0 650 0 0 0 0 110 0\ncpu0 110 0 0 400")
m.metrics_collect(2000, 0)
assert m.metric_staged(0, 0) == 6 and get(0) == NA
m.metrics_publish()
assert get(0) == NA
m.metrics_acquire()
assert get(0) == 6 and get(17) == 1 and get(18) == 100 and get(18, 1) == NA
sample(3000, 1)
assert get(0) == NA

def counters(r, t):
    data("proc/net/dev", f"eth0: {r} 0 0 0 0 0 0 0 {t} 0")
    data("proc/diskstats", f"8 0 sda 10 0 {r} 0 10 0 {t} 0")


data("sys/block/sda/diskseq", 3)
data("sys/class/net/eth0/ifindex", 2)
data("proc/self/mounts", "/dev/sda / ext4 rw 0 0\n/dev/sdb /external ext4 rw 0 0")
data("stats", "1000 250 220 4096")
data("external/stats", "1000 35 20 4096")
counters(0, 0)
sample(4000, 1)
assert get(4) == NA and get(23) == NA
assert get(3) == 75 and get(25) == 22 and get(26) == 2
assert rows(20) == ["/external"]
counters(3000, 1500)
sample(5500)
assert get(4) == 2000 and get(5) == 1000
assert get(23) == 1024000 and get(24) == 512000
counters(120, 110)
sample(7000)
assert get(4) == NA and get(24) == NA
counters(5000, 6000)
data("sys/class/net/eth0/ifindex", 4)
data("sys/block/sda/diskseq", 5)
sample(8000)
assert get(4) == NA and get(23) == NA
gpu = "sys/class/drm/card7/device/"
data(gpu+"vendor", "0x1002")
data(gpu+"gpu_busy_percent", 77)
data(gpu+"mem_info_vram_total", 2**30)
data(gpu+"mem_info_vram_used", 2**29)
chip = "sys/class/hwmon/hwmon7/"
data(chip+"name", "amdgpu")
data(chip+"temp1_label", "edge")
data(chip+"temp1_input", 64000)
data(chip+"temp2_label", "junction")
data(chip+"temp2_input", 90000)
data(chip+"temp2_max", 89000)
data(chip+"temp2_crit", 95000)
data(chip+"power1_average", 48000000)
data(chip+"fan1_input", 654)
data(chip+"freq1_input", 1320000000)
sysbat = "sys/class/power_supply/BAT1/"
peripheral = "sys/class/power_supply/controller/"
data(peripheral+"type", "Battery")
data(peripheral+"scope", "Device")
data(peripheral+"capacity", 98)
sample(11000)
assert get(2) == 77 and get(16) == 64 and get(21) == 1
assert get(28) == 90 and get(29) == 89
assert get(22) == NA and rows(22) == []
assert any("VRAM" in r for r in rows(2))
assert any("654" in r for r in rows(2))
assert any("1320" in r for r in rows(2))
data(chip+"temp2_input", 99000)
data(sysbat+"type", "Battery")
data(sysbat+"scope", "System")
data(sysbat+"capacity", 75)
data(sysbat+"status", "Charging")
sample(18000)
assert get(21) == 2 and get(22) == 75 and "Charging" in rows(22)[0]
Path(chip+"temp2_input").unlink()
Path(gpu+"gpu_busy_percent").unlink()
sample(21000)
assert get(2) == NA and get(21) == NA
assert get(28) == NA and rows(21) == []
data("proc/stat","cpu 160 0 0 660 0 0 0 0 110 0\ncpu0 160 0 0 400")
sample(21500)
assert get(18) == 100
Path('proc/stat').unlink()
Path('proc/meminfo').unlink()
sample(22000)
assert get(0) == get(1) == get(17) == get(18) == get(19) == NA
data('proc/stat', 'cpu 1000 0 0 5000 0 0 0 0 100 0\ncpu0 1000 0 0 400')
sample(23000)
assert get(0) == get(18) == NA
# Alerts concern real writable filesystems, never read-only media, tmpfs, bind
# pseudo-devices or remote storage. Thresholds use strict < comparisons.
data("proc/self/mounts", "overlay / overlay rw 0 0\n/dev/sda /external ext4 rw 0 0\n"
     "/dev/fuse /virtual fuse.sshfs rw 0 0\n/dev/loop0 /iso squashfs ro 0 0\n"
     "/dev/tmp /tmp tmpfs rw 0 0\nserver:/store /net nfs rw 0 0")
for path in ["virtual", "iso", "tmp", "net"]:
    data(path + "/stats", "1000 10 1 4096")
data("external/stats", "10000 950 500 4096")
data("stats", "1000 10 0 4096")
data("proc/pressure/io", "some avg10=5.00 avg60=0.00 avg300=0.00 total=0")
data("proc/pressure/memory", "some avg10=0.99 avg60=0.00 avg300=0.00 total=0")
data("proc/meminfo", "MemTotal: 1000000 kB\nMemAvailable: 49999 kB")
sample(60000, 1)
assert get(26) == 5 and rows(20) == ["/external"]
assert get(10) == 500 and get(9) == 99 and get(27) == 499
data("external/stats", "10000 950 499 4096")
sample(90000)
assert get(26) == 4
data("external/stats", "10000 1100 1000 4096")
sample(120000)
assert get(26) == 10
data("external/stats", "10000 1100 999 4096")
sample(150000)
assert get(26) == 9
# Hardware readings stay fresh across cadences, threshold edits, device
# disappearance and replacement at the same hwmon number.
data(chip + "temp1_max", 65000)
data(chip + "temp1_input", 66000)
sample(152000)
assert get(21) == 1
data(chip + "temp1_input", 70000)
sample(153000)
assert get(16) == 66
data(chip + "temp1_max", 71000)
sample(154000)
assert get(21) == 0 and get(16) == 70
Path(chip).rename("retired")
sample(156000)
assert get(16) == NA
data(chip + "name", "k10temp")
data(chip + "temp2_label", "Package")
data(chip + "temp2_input", 55000)
sample(158000)
assert get(6) == 55 and get(16) == NA
assert any("Package" in row for row in rows(5))
nvme = "sys/class/hwmon/hwmon10/"
data(nvme + "name", "nvme")
data(nvme + "temp1_input", 80000)
data(nvme + "temp1_crit", 81000)
sample(160000)
assert get(21) == 0
data(nvme + "temp1_crit", 79000)
os.utime(nvme + "temp1_crit", (110, 110))
sample(162000)
assert get(21) == 2
Path(nvme + "temp1_crit").unlink()
sample(164000)
assert get(21) == NA
print("Linux metric fixtures passed")
data("proc/meminfo","MemTotal: 31457280 kB\nMemAvailable: 19503514 kB\nCached: 6501171 kB")
sample(166000)
assert get(1)==38 and get(13)==6501171
assert any("11.40 GiB" in line for line in rows(1))
assert any("6.20 GiB" in line for line in rows(1))
print("PASS memory accounting with separate cache")
frequency = 'sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq'
data(frequency, '2000000')
data('proc/cpuinfo', 'model name : Sample processor')
sample(167000)
assert rows(0)[0]=='Sample processor' and get(19)==2000
data(frequency, '2200000')
sample(168000)
assert rows(0)[0]=='Sample processor' and get(19)==2200
data('proc/cpuinfo', 'model name : New processor')
sample(169000,1)
assert rows(0)[0]=='New processor'
data('proc/cpuinfo', 'model name : Dual processor')
data('proc/stat', 'cpu 1200 0 0 5500\ncpu0 130 0 0 440\ncpu1 90 0 0 320')
sample(170000)
assert rows(0)[0]=='Dual processor' and get(17)==2
print("PASS CPU name, live clocks and topology changes")
data('proc/stat', 'cpu 1300 0 0 5700\ncpu0 140 0 0 450\ncpu2 100 0 0 320')
sample(171000)
assert get(17)==2 and get(30,1)==2 and get(18,1)==NA
data('proc/stat', 'cpu 1400 0 0 5800\ncpu0 140 0 0 490\ncpu2 120 0 0 320')
sample(172000)
assert get(18,1)==100 and get(30,1)==2
print("PASS non-contiguous processor identifiers")

with TemporaryDirectory() as prod_dir:
    os.chdir(prod_dir)
    src_code = (project / "metrics.c").read_text().replace('#define ROOT ""', '#define ROOT "."')
    subprocess.run([os.environ.get("CC", "cc"), "-shared", "-fPIC", "-Wall", "-Wextra",
                    "-Werror", "-I", str(project), "-x", "c", "-", "-o", "libprod.so"],
                   input=src_code, text=True, check=True)
    pm = CDLL("./libprod.so")
    pm.metric_staged.argtypes = (c_uint64, c_uint64)
    pm.metric_staged.restype = c_uint64
    pm.metric_text.argtypes = (c_uint64, c_uint64, c_void_p, c_size_t)
    pm.metric_text.restype = c_uint64

    def psample(t, reset=0):
        pm.metrics_collect(t, reset)
        pm.metrics_publish()
        pm.metrics_acquire()

    def pget(key, idx=0):
        return pm.metric_staged(key, idx)

    def prows(page):
        out = []
        b = create_string_buffer(256)
        for i in range(64):
            n = pm.metric_text(page, i, b, 256)
            if not n:
                break
            out.append(b.raw[:n].decode())
        return out

    fd_before = len(os.listdir("/proc/self/fd"))
    h0 = "sys/class/hwmon/hwmon0/"
    data(h0 + "name", "coretemp")
    for i in range(1, 18):
        data(h0 + f"temp{i}_input", 45000)
        data(h0 + f"temp{i}_crit", 90000)
    psample(0, 1)
    assert len(prows(5)) == 17
    data(h0 + "temp17_input", 96000)
    psample(2000)
    assert pget(21) == 2

    Path(h0).rename("retired")
    data(h0 + "name", "amdgpu")
    data(h0 + "device/power/runtime_status", "suspended")
    data(h0 + "temp1_input", 67000)
    data(h0 + "power1_average", "")
    data(h0 + "power1_input", 35000000)
    g0 = "sys/class/drm/card0/device/"
    data(g0 + "vendor", "0x1002")
    data(g0 + "power/runtime_status", "suspended")
    psample(4000, 1)
    data(h0 + "device/power/runtime_status", "active")
    data(g0 + "power/runtime_status", "active")
    data(g0 + "gpu_busy_percent", 75)
    psample(6000)
    assert pget(2) == 75 and pget(16) == 67
    assert any("35 W" in r for r in prows(2))

    Path(g0 + "gpu_busy_percent").chmod(0)
    psample(7000, 1)
    Path(g0 + "gpu_busy_percent").chmod(0o644)
    psample(8000)
    assert pget(2) == 75

    data("sys/block/sda/diskseq", 3)
    loops = "\n".join(f"7 {i} loop{i} 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0" for i in range(850))
    data("proc/diskstats", loops + "\n8 0 sda 10 0 100 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(10000, 1)
    data("proc/diskstats", loops + "\n8 0 sda 10 0 102 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(11000)
    assert pget(23) == 1024

    data("proc/stat", "cpu 10000 0 0 100000\n" + "\n".join(
        f"cpu{i} 123456789 20000 12345678 1234567890 1234567 0 1234567 0 0 0" for i in range(512)))
    psample(12000, 1)
    assert pget(17) == 512

    seq = Path("sys/block/sda/diskseq")
    seq.chmod(0)
    data("proc/diskstats", "8 0 sda 10 0 100 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(13000, 1)
    seq.chmod(0o644)
    psample(14000)
    data("proc/diskstats", "8 0 sda 10 0 102 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(15000)
    assert pget(23) == 1024

    for child in list(Path("sys/class/hwmon").iterdir()):
        shutil.rmtree(child)
    for child in list(Path("sys/class/drm").iterdir()):
        shutil.rmtree(child)
    h1 = "sys/class/hwmon/hwmon1/"
    data(h1 + "name", "k10temp")
    data(h1 + "temp1_input", 96000)
    c1 = Path(h1 + "temp1_crit")
    data(h1 + "temp1_crit", 90000)
    c1.chmod(0)
    psample(20000, 1)
    assert pget(21) == NA
    c1.chmod(0o444)
    psample(22000)
    assert pget(21) == 2

    c1.chmod(0o644)
    data(h1 + "temp1_crit", 120000)
    psample(24000)
    assert pget(21) == 0
    data(h1 + "temp2_input", 102000)
    data(h1 + "temp2_crit", 100000)
    psample(26000)
    assert pget(21) == 2

    h2 = "sys/class/hwmon/hwmon2/"
    data(h1 + "temp2_input", 40000)
    psample(28000)
    assert pget(21) == 0
    data(h2 + "name", "nvme")
    data(h2 + "temp1_input", 95000)
    data(h2 + "temp1_crit", 90000)
    os.utime("sys/class/hwmon", (1, 1))
    psample(30000)
    assert pget(21) == 2

    for child in list(Path("sys/class/hwmon").iterdir()):
        shutil.rmtree(child)
    data("sys/class/hwmon/hwmon0/name", "amdgpu")
    data("sys/class/hwmon/hwmon0/device/power/runtime_status", "active")
    data("sys/class/hwmon/hwmon0/temp1_input", 60000)
    data("sys/class/hwmon/hwmon1/name", "amdgpu")
    data("sys/class/hwmon/hwmon1/device/power/runtime_status", "active")
    data("sys/class/hwmon/hwmon1/temp1_input", 40000)
    psample(32000, 1)
    first_temp = pget(16)
    assert first_temp in (60, 40)
    primary = "hwmon0" if first_temp == 60 else "hwmon1"
    other_temp = 40 if first_temp == 60 else 60
    data(f"sys/class/hwmon/{primary}/device/power/runtime_status", "suspended")
    psample(34000)
    assert pget(16) == other_temp

    data("sys/class/drm/card0/device/vendor", "0x1002")
    data("sys/class/drm/card0/device/gpu_busy_percent", 10)
    data("sys/class/drm/card1/device/vendor", "0x1002")
    data("sys/class/drm/card1/device/gpu_busy_percent", 75)
    psample(36000, 1)
    first_gpu = pget(2)
    assert first_gpu in (10, 75)
    first_card = "card0" if first_gpu == 10 else "card1"
    other_gpu = 75 if first_gpu == 10 else 10
    Path(f"sys/class/drm/{first_card}/device/vendor").chmod(0)
    psample(37000, 1)
    assert pget(2) == other_gpu
    Path(f"sys/class/drm/{first_card}/device/vendor").chmod(0o444)
    os.utime("sys/class/drm", (1, 1))
    psample(38000)
    assert pget(2) == first_gpu
    shutil.rmtree(f"sys/class/drm/{first_card}")
    os.utime("sys/class/drm", (1, 1))
    psample(39000)
    assert pget(2) == other_gpu

    other_card = "card1" if first_card == "card0" else "card0"
    busy = Path(f"sys/class/drm/{other_card}/device/gpu_busy_percent")
    busy.chmod(0)
    psample(40000)
    assert pget(2) == NA
    busy.chmod(0o644)
    psample(41000)
    assert pget(2) == other_gpu

    fds_before_churn = len(os.listdir("/proc/self/fd"))
    data("sys/block/sdb/diskseq", 9)
    data("proc/diskstats", "8 16 sdb 10 0 100 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(42000)
    data("proc/diskstats", "")
    shutil.rmtree("sys/block/sdb")
    psample(43000)
    assert len(os.listdir("/proc/self/fd")) <= fds_before_churn

    data("sys/block/sda/diskseq", 123)
    huge = "\n".join(f"7 {i} loop{i} 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0" for i in range(85000))
    data("proc/diskstats", huge + "\n8 0 sda 10 0 100 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(44000, 1)
    data("proc/diskstats", huge + "\n8 0 sda 10 0 102 0 10 0 100 0 0 0 0 0 0 0 0 0 0")
    psample(45000)
    assert pget(23) == 1024

    freq_p = Path("sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq")
    data(str(freq_p), 2200000)
    data("proc/stat", "cpu 1 2 3 4\ncpu0 1 2 3 4")
    data("proc/diskstats", "8 0 sda 10 0 10 0 10 0 10 0 0 0 0 0 0 0 0 0 0")
    psample(46000, 1)
    data("proc/diskstats", "8 0 sda 10 0 11 0 10 0 11 0 0 0 0 0 0 0 0 0 0")
    psample(47000)
    assert pget(19) == 2200 and pget(23) == 512
    freq_p.chmod(0)
    seq.chmod(0)
    data("proc/diskstats", "8 0 sda 10 0 12 0 10 0 12 0 0 0 0 0 0 0 0 0 0")
    psample(48000)
    assert pget(19) == NA and pget(23) == NA
    freq_p.chmod(0o644)
    seq.chmod(0o644)
    data("proc/diskstats", "8 0 sda 10 0 13 0 10 0 13 0 0 0 0 0 0 0 0 0 0")
    psample(49000)
    assert pget(19) == 2200 and pget(23) == NA
    seq.rename("old-seq")
    data("sys/block/sda/diskseq", 999)
    data("proc/diskstats", "8 0 sda 10 0 14 0 10 0 14 0 0 0 0 0 0 0 0 0 0")
    psample(50000)
    assert pget(23) == NA
    data("proc/diskstats", "8 0 sda 10 0 15 0 10 0 15 0 0 0 0 0 0 0 0 0 0")
    psample(51000)
    assert pget(23) == 512

    mem_p = Path("proc/meminfo")
    psi_p = Path("proc/pressure/memory")
    data(str(mem_p), "MemTotal: 10000 kB\nMemAvailable: 100 kB\nCached: 10 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB")
    data(str(psi_p), "some avg10=20.00 avg60=0.00 avg300=0.00 total=1234")
    psample(52000, 1)
    assert pget(1) == 99 and pget(9) == 2000
    mem_p.chmod(0)
    psi_p.chmod(0)
    psample(53000)
    assert pget(1) == NA and pget(9) == NA
    mem_p.unlink()
    psi_p.unlink()
    psample(54000)
    assert pget(1) == NA and pget(9) == NA
    data(str(mem_p), "MemTotal: 10000 kB\nMemAvailable: 8000 kB\nCached: 10 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB")
    data(str(psi_p), "some avg10=0.00 avg60=0.00 avg300=0.00 total=1234")
    psample(55000)
    assert pget(1) == 20 and pget(9) == 0

    pm.metrics_shutdown()
    assert len(os.listdir("/proc/self/fd")) <= fd_before
    print("PASS production metric caches, recovery, scaling and shutdown")
