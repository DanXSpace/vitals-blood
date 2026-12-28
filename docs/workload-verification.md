# Workload verification

## Recorded pressure

The decision was whether sustained contention triggers the intended warning, short changes remain quiet, and recovery clears the warning without toggling. These are event checks, not timing benchmarks. Keep the cutoffs only if all three workloads produce the intended sequence. To repeat, run the following on Linux x86-64 with KVM, QEMU, a readable installed kernel, cpio, mkswap and a static C toolchain.

    bash tests/pressure/record.sh >build/new-guest.csv
    python3 tests/pressure/replay.py

The replay reads the checked-in guest.csv by default. The recorder boots a single-vCPU guest with 256 MiB, a private 512 MiB swap file, a read-only virtual disk limited to 50 reads per second and no network. It generates a 320 MiB anonymous working set, then repeated direct reads, then two competing CPU workers. Each phase has an unloaded interval. The workload runs as guest init. It never activates swap on the host. Only elapsed time, phase, CPU, PSI some avg10 and available-memory fraction leave the guest. PSI and availability use basis points.

The 311 one-second observations drove the compiled application. Times below are from guest boot, rounded to seconds. The separate quiet control contains 90 desktop samples.

| Workload | First visible result | Recovery |
|---|---|---|
| Memory | Critical at 16 s | Warning at 50 s, quiet at 91 s |
| Storage | I/O warning at 116 s | Quiet at 175 s |
| CPU | Warning at 246 s | Quiet at 273 s |

The 60-second CPU hold kept the shorter CPU activity during memory contention from raising a CPU warning. The 10-second memory and I/O holds, 15-second recovery, 1% memory PSI and 5% I/O and CPU PSI thresholds passed this replay. Averages decay after load stops, so recovery occurs after pressure falls below the cutoff. This is one controlled stress trace plus a quiet desktop control. It establishes useful separation on these workloads, with no estimate of population-wide false-positive rates.

## Second processor and process churn

Run make build and then bash tests/hardware/run.sh with the same KVM prerequisites plus Sway, Fontconfig, xkeyboard-config, SDL3 and json-c. This test creates a private initramfs with the actual release file and its local dynamic dependencies. A two-vCPU Nehalem guest with 1,280 MiB starts Sway at 1024 × 720 as an unprivileged user. It starts 1,000 additional sleeping processes inside the VM, verifies the mapped tile, samples its RSS and I/O, counts tasks independently with the production collector, releases the children and closes the tile. No host process is targeted. The extra collector's costs are separate from the application's idle CPU tests.

The previous build bfa15c5a stopped at a vxorps instruction at offset 0x7a8e. ELF metadata alone had indicated baseline x86-64. An explicit target triple still produced vector instructions. Setting BLOOD_CPU=generic in both release and presentation builds fixed the observed fault. The official Blood compiler itself requires x86-64-v3 on its build host. The portable candidate ran with 1,070 or more observed tasks, zero storage writes and normal closure. See docs/results/revision3/hardware.log. This is additional virtual hardware coverage. It cannot verify laptop battery behaviour, physical suspend or a second physical GPU.

### Virtual battery and suspend

The hardware script also needs Python 3 and iasl from acpica. A guest SSDT defines BAT0 with a 31,000 mWh charge and a 50,000 mWh last full capacity. The guest kernel exposes the battery through its ACPI driver. A build of the production collector reads sysfs and requires 62% and Discharging. The real application runs separately on the same guest.

After the tile maps, guest init requests suspend. The host test waits for QEMU's SUSPEND event on a private control socket, then wakes that virtual machine after three seconds. It requires WAKEUP, return from guest sleep, a still-mapped tile, a live application and normal shutdown. No host power state is changed. See docs/results/revision3/acpi.log for the first result. The delivery fixture separately asserts that rate calculations discard cross-sleep deltas. The hardware run cannot establish behaviour on a physical laptop.
