# Vitals for Omarchy 1.0 verification

## Sixth candidate

Commit 545c889 produced the stripped 420,456-byte executable with SHA-256 `83e29c0f8d8237a1e3c59c7d300a4e01c644bedd8a9e624b66e8b4b731409a55`. This build is unsigned and local. It uses the generic x86-64 target for both the application and the presentation probes. The first five candidates are superseded. All original criteria in SPEC.md remain in effect.

The workstation has an AMD Ryzen 7 7800X3D, 16 logical CPUs, 30.94 GiB visible RAM, AMD graphics, NVMe, and kernel 7.3.10-6-omarchy. Hyprland v0.57.2 ran at 2560 x 1440, 300 Hz, and 100% scale. Blood 0.0.25 release optimization 3, no custom settings. All four resources, process groups, warnings, and 15-minute history were enabled. Activity updates every second, processes and thermals every two, battery every five, and mounts every thirty. Hidden sampling slows to fifteen seconds. Desktop events can trigger early scans.

| Measure | Target | Observed |
|---|---|---|
| Visible CPU | <0.5% of one CPU | Native 0.4652% over 40 seconds. Private eight-second samples 0.4235-0.4888%, median 0.4604%. Sustained five-minute private test 0.4459-0.4592%, average 0.4535%. |
| Hidden CPU | <0.1% | 0.0518% over 17 seconds on a verified hidden workspace |
| RSS | <25 MiB | 24.23 MiB native peak sampled RSS (24.09 MiB high-water mark), 23.59 MiB sustained private peak |
| Executable | <5 MiB | 0.401 MiB stripped, excluding shared libraries |
| Cold launch | <100 ms | 82.381, 72.569, 85.771 ms. Warm launches took 58.022, 64.451, 54.375 ms |
| Interaction | >=120 FPS | Scrolling 300.00-300.33 changed presentations/s, resizing 291.67 distinct widths/s |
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

The native visible tile was 1261 x 1390. Idle comparisons used a private 1261 x 1390 Sway tile with live Hyprland observations. Reported CPU sums all application thread schedstat counters divided by elapsed wall time. Against the RC5 baseline (`7cbd7504`), median CPU dropped from 0.5359% (range 0.5321-0.5554%, 0 of 5 under 0.5%) to 0.4604% (range 0.4235-0.4888%, 5 of 5 under 0.5%) with non-overlapping ranges and 5 of 5 paired wins. Paced worker profiling shows kernel procfs reads (~1,860 us/s) and AMD SMU plus ACPI firmware reads (~1,210 us/s) now bound the worker thread, while dual partial-mapped rendering keeps UI CPU at 0.090-0.116%.

Each launch was timed to the first compositor presentation of the populated application using an instrumented build on a 1261 x 1390 tile. The cold set covered 26 files (executable, loader, and link-time libraries) on Btrfs. All 26 files had zero resident pages before cold launches and 3,380 pages before warm launches. Fonts, system metadata, and the desktop remained warm. Scrolling and resizing use compositor timestamps and changed pixels or width over three seconds, excluding discarded submissions. The p95 presentation spacing was 3.33 ms.

The reference comparison ran each default workload for 20 seconds after three seconds settling with `setpriv --no-new-privs` so `btop` file capabilities did not hide its `/proc` counters. Mission Center 1.2.0 with Magpie used 5.947% CPU and 205,268 KiB final RSS. Vitals used 0.379% and 23,136 KiB. Both used 1024 x 720 software Sway without Hyprland attribution. btop 1.4.8 used 0.353% and 12,616 KiB on a drained 125 x 38 PTY. Feature sets and terminal overhead differ, so these are workload observations rather than a product ranking.

## Functional coverage and packaging

The scenario map in validation-previous.md, the completed review in interrogate.md, and the recorded pressure tests in workload-verification.md describe the acceptance checks. The compiled UI replayed 311 actual guest observations. The Nehalem KVM guest verified ACPI battery reporting (`Battery 62% Discharging`), sleep and wake, operation during a 1,075-task load (`VmHWM 18,900 KiB`, zero writes), and clean shutdown (`GUEST PASS`). The virtual machine supplements the physical desktop. No second physical machine was available. The app has no screen-reader accessibility tree and some unavailable counter states share one visual placeholder. Intel and NVIDIA GPU telemetry remain outside scope.

Both local packages passed installation, desktop launch, upgrade, relaunch, and removal on an empty Arch database with 105 verified runtime archives (`docs/results/revision6/packages.txt`). Rebuilding from the source release archive passed `make test` and reproduced the exact stripped binary (`83e29c0f`). Both generated AUR recipes validated cleanly via `packaging/aur.sh`. Public release URLs cannot be tested until approved publication. No AUR submission has taken place.

## Sustained private CPU and endurance

Five consecutive one-minute windows at default settings measured 0.4548%, 0.4514%, 0.4592%, 0.4459%, and 0.4564% of one logical CPU. The average was 0.4535%. All five intervals passed under the strict 0.5% limit. UI CPU ranged from 0.113% to 0.116% and worker CPU ranged from 0.333% to 0.343%. Peak RSS was 24,156 KiB (23.59 MiB) and no storage writes occurred.

The owner approved 92+ real minutes plus accelerated churn as an alternative to eight hours. The `83e29c0f` executable ran for 5,520.0 seconds (92 cycles, 93 samples) under private Sway, covering six complete 15-minute history windows. The harness sampled memory, file descriptors, and storage writes once a minute and exercised output changes, hide/show, and disposable processes every five cycles. Peak sampled RSS was 24,072 KiB (23.51 MiB). Median RSS fell from 22,460.0 KiB in hour 1 to 22,064 KiB in hour 2 (change after warmup -1,516 KiB). Median open files fell from 780.5 to 731 (range 725-822). The app closed cleanly with exit code 0 and zero storage writes.

In 69.5 seconds the accelerated churn run exercised ten batches of 50 temporary children and 100 resize and workspace cycles. The Vitals file table observed 24-100 matching stat and io files per batch during load and zero remaining files after each batch. Peak reported RSS was 23,384 KiB (22.84 MiB). The app exited with code 0 and zero storage writes. Both checks passed. A leak or timer fault emerging only after several hours remains possible.

Verify the archived evidence with the following command.

    d=docs/results/revision6
    python3 tests/check-endurance.py "$d/endurance.jsonl" --accelerated "$d/churn.jsonl"

For a fresh paired run use the following commands. The original eight-hour check remains the default when running both the endurance harness and checker without options.

    python3 tests/endurance.py --seconds 5520 > build/long.jsonl
    python3 tests/endurance.py --accelerated > build/churn.jsonl
    python3 tests/check-endurance.py build/long.jsonl --accelerated build/churn.jsonl
