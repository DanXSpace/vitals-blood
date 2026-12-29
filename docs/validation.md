# Vitals for Omarchy 1.0 verification

## Sixth candidate

Commit c5644d5 produced the stripped 416,280-byte executable with SHA-256 `0b68c94a7553e2968324d5e25c5c0032b634c1d9ad58dcfe78320e71bf276c2d`. This build is unsigned and local. It uses the generic x86-64 target for both the application and the presentation probes. The first five candidates are superseded. All original criteria in SPEC.md remain in effect.

The workstation has an AMD Ryzen 7 7800X3D, 16 logical CPUs, 30.94 GiB visible RAM, AMD graphics, NVMe, and kernel 7.3.10-6-omarchy. Hyprland v0.57.2 ran at 2560 x 1440, 300 Hz, and 100% scale. Blood 0.0.25 built with release optimization 3 and no custom settings. All four resources, process groups, warnings, and 15-minute history were enabled. Activity updates every second, processes and thermals every two, battery every five, and mounts every thirty. Hidden sampling slows to fifteen seconds. Desktop events can trigger early scans.

| Measure | Target | Observed |
|---|---|---|
| Visible CPU | <0.5% of one CPU | Native 0.3920% over 40 seconds. Private eight-second samples 0.3721-0.4662%, median 0.4511%. Sustained five-minute private test 0.4069-0.4425%, average 0.4199%. |
| Hidden CPU | <0.1% | 0.0452% over 17 seconds on a verified hidden workspace |
| RSS | <25 MiB | 19.63 MiB native peak sampled RSS (19.63 MiB high-water mark), 18.99 MiB sustained private peak |
| Executable | <5 MiB | 0.397 MiB stripped, excluding shared libraries |
| Cold launch | <100 ms | 43.431, 37.808, 37.301 ms. Warm launches took 24.334, 24.373, 20.789 ms |
| Interaction | >=120 FPS | Scrolling 300.00 changed presentations/s, resizing 294.67 distinct widths/s |
| Monitoring writes and daemon | Zero | Native, private, and endurance tests reported zero storage writes, trace showed zero internet sockets or writes, app exited with its tile |

Run the following from the project root after make build. For the paired test, save the stripped RC5 binary as build/cpu-opt/rc5-baseline before rebuilding. Prerequisites and measurement limitations are in validation-rc2.md and workload-verification.md. Logs are in docs/results/revision6.

    make test
    make smoke
    python3 tests/layout.py
    tests/privacy.sh
    python3 tests/measure.py --runs 1 --seconds 40 --hidden-seconds 17 --warmup 3
    python3 tests/idle.py --compare build/cpu-opt/rc5-baseline --seconds 8
    python3 tests/idle.py --seconds 60 --samples 5
    PRESENT_COLD=1 PRESENT_PAIRS=3 src/tests/host-present.sh --app
    PRESENT_RESIZE=1 src/tests/host-present.sh --app
    setpriv --no-new-privs python3 tests/reference.py build/mission/usr
    bash tests/hardware/run.sh

The native visible tile was 1261 x 1390. Idle comparisons used a private 1261 x 1390 Sway tile with live Hyprland observations. Reported CPU sums all application thread schedstat counters divided by elapsed wall time. In the quiet paired run against RC5 (`7cbd7504`), median CPU was 0.4511% (range 0.3721-0.4662%, 5 of 5 under 0.5%) against 0.4512% (range 0.4284-0.4645%) for RC5. On the earlier busy-desktop comparison RC5 measured 0.5359% (0 of 5 under 0.5%). Over five consecutive one-minute windows on the current binary, UI CPU stayed between 0.0975% and 0.1095% and worker CPU stayed between 0.3056% and 0.3334%.

Each launch was timed to the first compositor presentation of the populated application using an instrumented build on a 1261 x 1390 tile. The cold set covered 26 files (executable, loader, and link-time libraries) on Btrfs. All 26 files had zero resident pages before cold launches and 3,379 pages before warm launches. Fonts, system metadata, and the desktop remained warm. Scrolling and resizing use compositor timestamps and changed pixels or width over three seconds, excluding discarded submissions. The p95 presentation spacing was 3.33 ms.

The reference comparison ran each default workload for 20 seconds after three seconds settling with `setpriv --no-new-privs` so `btop` file capabilities did not hide its `/proc` counters. Mission Center 1.2.0 with Magpie used 5.655% CPU and 204,956 KiB final RSS. Vitals used 0.372% and 19,732 KiB. Both used 1024 x 720 software Sway without Hyprland attribution. btop 1.4.8 used 0.296% and 12,540 KiB on a drained 125 x 38 PTY. Feature sets and terminal overhead differ, so these are workload observations rather than a product ranking.

## Functional coverage and packaging

The scenario map in validation-previous.md, the completed reviews in interrogate.md, and the recorded pressure tests in workload-verification.md describe the acceptance checks. The compiled UI replayed 311 actual guest observations. The Nehalem KVM guest verified ACPI battery reporting (`Battery 62% Discharging`), sleep and wake, operation during a 1,074-task load (`VmHWM 15,332 KiB`, zero writes), and clean shutdown (`GUEST PASS`). The virtual machine supplements the physical desktop. No second physical machine was available. The app has no screen-reader accessibility tree and some unavailable counter states share one visual placeholder. Intel and NVIDIA GPU telemetry remain outside scope.

Both local packages passed installation, desktop launch, upgrade, relaunch, and removal on an empty Arch database with 105 verified runtime archives (`docs/results/revision6/packages.txt`). Rebuilding from the source release archive passed `make test` and reproduced the exact stripped binary (`0b68c94a`). Both generated AUR recipes validated cleanly via `packaging/aur.sh`. Public release URLs cannot be tested until approved publication. No AUR submission has taken place.

## Sustained private CPU and endurance

Five consecutive one-minute windows at default settings measured 0.4069%, 0.4197%, 0.4150%, 0.4151%, and 0.4425% of one logical CPU. The average was 0.4199%. All five intervals passed under the strict 0.5% limit. UI CPU ranged from 0.0975% to 0.1095% and worker CPU ranged from 0.3056% to 0.3334%. Peak RSS was 19,448 KiB (18.99 MiB) and no storage writes occurred.

The owner approved 92+ real minutes plus accelerated churn as an alternative to eight hours. The `0b68c94a` executable ran for 5,520.0 seconds (92 cycles, 93 samples) under private Sway, covering six complete 15-minute history windows. The harness sampled memory, file descriptors, and storage writes once a minute and exercised output changes, hide/show, and disposable processes every five cycles. Peak sampled RSS was 20,040 KiB (19.57 MiB). Median RSS fell from 19,992.0 KiB in hour 1 to 19,968 KiB in hour 2 (change after warmup -4 KiB). Median open files fell from 642.0 to 636 (range 634-665). The app closed cleanly with exit code 0 and zero storage writes.

In 69.51 seconds the accelerated churn run exercised ten batches of 50 temporary children and 100 resize and workspace cycles. The Vitals file table observed 22-100 matching stat and io files per batch during load and zero remaining files after each batch. Peak reported RSS was 19,848 KiB (19.38 MiB). The app exited with code 0 and zero storage writes. Both checks passed. A leak or timer fault emerging only after several hours remains possible.

Verify the archived evidence with the following command.

    d=docs/results/revision6
    python3 tests/check-endurance.py "$d/endurance.jsonl" --accelerated "$d/churn.jsonl"

For a fresh paired run use the following commands. The original eight-hour check remains the default when running both the endurance harness and checker without options.

    python3 tests/endurance.py --seconds 5520 > build/long.jsonl
    python3 tests/endurance.py --accelerated > build/churn.jsonl
    python3 tests/check-endurance.py build/long.jsonl --accelerated build/churn.jsonl
