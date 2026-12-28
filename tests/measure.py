#!/usr/bin/env python3
"""Measure an existing release binary on the current Hyprland desktop.

Leave the test tile visible and untouched. Output is JSON Lines on stdout.
Launch-to-map is a proxy, not a cold-start or first-usable-frame measurement.
Use src/tests/host-present.sh --app for compositor presentation timestamps.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import statistics
import subprocess
import time

MIB = 1024 * 1024


def emit(kind, **fields):
    print(json.dumps({"event": kind, **fields}, sort_keys=True), flush=True)


def hypr(command):
    return json.loads(subprocess.check_output(["hyprctl", "-j", command], timeout=3))


def window(proc):
    if proc.poll() is not None:
        raise RuntimeError(f"Unexpected exit {proc.returncode}")
    return next((c for c in hypr("clients") if c["pid"] == proc.pid and c["mapped"]), None)


def await_window(proc, workspace=None):
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        c = window(proc)
        if c and (workspace is None or c["workspace"]["id"] == workspace):
            return c
        time.sleep(0.003)
    raise RuntimeError("Expected Wayland tile did not appear")


def dispatch(proc, address, op, extra=""):
    c = window(proc)
    if not c or c["address"] != address or not re.fullmatch(r"0x[0-9a-fA-F]+", address):
        raise RuntimeError("The original Vitals window is no longer available")
    command = f'hl.dsp.window.{op}({{ window = "address:{address}"{extra} }})'
    reply = subprocess.check_output(["hyprctl", "dispatch", command], timeout=3)
    if reply.strip() != b"ok":
        raise RuntimeError(f"Hyprland rejected {op}")


def check_tile(proc, address, workspace, visible):
    c = window(proc)
    if not c or c["address"] != address or c["workspace"]["id"] != workspace:
        raise RuntimeError("Tile moved or disappeared during the measurement")
    monitors = hypr("monitors")
    on_screen = any(
        m["activeWorkspace"]["id"] == workspace and not m["specialWorkspace"].get("id")
        for m in monitors
    )
    if on_screen != visible or c["pinned"] or c["floating"] or c["xwayland"]:
        raise RuntimeError("Need an ordinary, unpinned native Wayland tile on the expected workspace")
    return c["size"]


def field(path, name):
    for line in path.read_text().splitlines():
        if line.startswith(name + ":"):
            return int(line.split()[1])
    raise RuntimeError(f"Missing {name} in {path}")


def observe(pid):
    root = Path("/proc") / str(pid)
    tasks = sorted((root / "task").iterdir())
    per_thread = {task.name: int((task / "schedstat").read_text().split()[0]) for task in tasks}
    return {
        "t_ns": time.monotonic_ns(),
        "threads": [int(t.name) for t in tasks],
        "cpu_ns": sum(per_thread.values()),
        "per_thread_ns": per_thread,
        "rss_kib": field(root / "smaps_rollup", "Rss"),
        "high_water_kib": field(root / "status", "VmHWM"),
        "write_bytes": field(root / "io", "write_bytes"),
    }


def phase(proc, address, workspace, seconds, every, visible):
    size = check_tile(proc, address, workspace, visible)
    name = "visible" if visible else "hidden"
    first = observe(proc.pid)
    start = first["t_ns"] / 1e9
    peak = first["rss_kib"]
    emit("sample", phase=name, size=size, **first)
    due = min(seconds, every)
    while True:
        time.sleep(max(0, start + due - time.monotonic()))
        sample = observe(proc.pid)
        if first["threads"] != sample["threads"]:
            raise RuntimeError("Thread set changed. CPU delta is inconclusive")
        if check_tile(proc, address, workspace, visible) != size:
            raise RuntimeError("Tile size changed during the measurement")
        peak = max(peak, sample["rss_kib"])
        emit("sample", phase=name, size=size, **sample)
        if due >= seconds:
            break
        due = min(seconds, due + every)
    cpu = 100 * (sample["cpu_ns"] - first["cpu_ns"]) / (sample["t_ns"] - first["t_ns"])
    if cpu <= 0:
        raise RuntimeError("No measured CPU time. Check schedstat and sampling interval")
    elapsed = sample["t_ns"] - first["t_ns"]
    split = {tid: 100 * (used - first["per_thread_ns"][tid]) / elapsed
             for tid, used in sample["per_thread_ns"].items()}
    emit("phase", phase=name, duration_s=elapsed / 1e9, per_thread_cpu_pct=split,
         cpu_pct=cpu, peak_sampled_rss_kib=peak, write_bytes=sample["write_bytes"])
    return cpu, peak / 1024, sample["write_bytes"], sample["high_water_kib"] / 1024


def run(args, iteration):
    started = time.monotonic_ns()
    proc = subprocess.Popen([args.binary], stdout=subprocess.DEVNULL)
    try:
        tile = await_window(proc)
        mapped = (time.monotonic_ns() - started) / 1e6
        address = tile["address"]
        emit("mapped", run=iteration, map_ms=mapped)
        time.sleep(args.warmup)
        visible, rss_v, writes_v, hwm_v = phase(
            proc, address, tile["workspace"]["id"], args.seconds, args.interval, True)
        used = {w["id"] for w in hypr("workspaces")}
        dest = next(i for i in range(50, 150) if i not in used)
        dispatch(proc, address, "move", f', workspace = "{dest}", follow = false')
        await_window(proc, dest)
        time.sleep(args.warmup)
        hidden, rss_h, writes_h, hwm_h = phase(
            proc, address, dest, args.hidden_seconds, args.interval, False)
        dispatch(proc, address, "close")
        if proc.wait(timeout=5) != 0:
            raise RuntimeError(f"Exit status {proc.returncode} after closing")
        return dict(map_ms=mapped, visible_cpu_pct=visible, hidden_cpu_pct=hidden,
                    peak_sampled_rss_mib=max(rss_v, rss_h), high_water_mib=max(hwm_v,hwm_h),
                    write_bytes=max(writes_v, writes_h))
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=Path("build/vitals-blood"))
    parser.add_argument("--runs", type=int, default=1)
    parser.add_argument("--seconds", type=float, default=15, help="visible duration per run")
    parser.add_argument("--hidden-seconds", type=float, default=12)
    parser.add_argument("--warmup", type=float, default=3, help="settling time before each phase")
    parser.add_argument("--interval", type=float, default=2, help="RSS sample spacing")
    parser.add_argument("--endurance", action="store_true",
                        help="8 hours visible, with one sample per minute, then normal hidden phase")
    args = parser.parse_args()
    if args.endurance:
        args.seconds, args.interval = 8 * 3600, 60
    if min(args.seconds, args.hidden_seconds, args.interval) <= 0 or args.runs < 1 or args.warmup < 0:
        parser.error("durations and runs must be positive and warmup non-negative")
    args.binary = args.binary.resolve(strict=True)
    digest = hashlib.sha256(args.binary.read_bytes()).hexdigest()
    size = args.binary.stat().st_size
    config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config")) / "vitals-blood/config.toml"
    emit("environment", sha256=digest, size_bytes=size, has_config=config.exists(),
         kernel=platform.release(), cpu_count=os.cpu_count(), load=os.getloadavg(),
         hyprland=hypr("version").get("tag"), runs=args.runs,
         outputs=[[m["width"], m["height"], m["refreshRate"], m["scale"]] for m in hypr("monitors")])
    samples = []
    for i in range(args.runs):
        if hashlib.sha256(args.binary.read_bytes()).hexdigest() != digest:
            raise RuntimeError("Binary changed during measurement")
        result = run(args, i + 1)
        emit("run", run=i + 1, **result)
        samples.append(result)
    limits = {"visible_cpu_pct": 0.5, "hidden_cpu_pct": 0.1, "peak_sampled_rss_mib": 25, "high_water_mib": 25}
    over = []
    for name in samples[0]:
        values = [s[name] for s in samples]
        emit("summary", metric=name, median=statistics.median(values), low=min(values), high=max(values))
        if name in limits and max(values) >= limits[name]:
            over.append(name)
        if name == "write_bytes" and max(values):
            over.append(name)
    if size >= 5 * MIB:
        over.append("size_bytes")
    emit("checked", failed=over)
    return int(bool(over))


if __name__ == "__main__":
    raise SystemExit(main())
