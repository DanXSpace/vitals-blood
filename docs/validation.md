# Vitals for Omarchy 1.0 verification

## Fifth candidate

Commit 4a310a7 produced the stripped 408,072-byte executable with SHA-256 `7cbd75040ba4db4bb370494b6455162ded8a2aa0cbe708f4dfa03644cfff243e`. This build is unsigned and local. It uses the generic x86-64 target for both the application and the presentation probes. The first four candidates are superseded. The original criteria in SPEC.md remain in effect.

The workstation has an AMD Ryzen 7 7800X3D, 16 logical CPUs, 30.94 GiB visible RAM, AMD graphics, NVMe and kernel 7.3.10-6-omarchy. Hyprland v0.57.2 ran at 2560 × 1440, 300 Hz and 100% scale. Blood 0.0.25 release optimization 3, no custom settings. All four resources, process groups, warnings and 15-minute history were enabled. Activity updates every second, processes and thermals every two, battery every five and mounts every thirty. Hidden sampling slows to fifteen seconds. Desktop events can trigger early scans.

| Measure | Target | Observed |
|---|---|---|
| Visible CPU | <0.5% of one CPU | Native 0.4535% over 40 seconds. Private eight-second samples 0.485–0.725%, median 0.513%. Repeated private test failed. |
| Hidden CPU | <0.1% | 0.0432% over 17 seconds on a verified hidden workspace |
| RSS | <25 MiB | 17.82 MiB native high-water mark including shared pages |
| Executable | <5 MiB | 0.389 MiB stripped, excluding shared libraries |
| Cold launch | <100 ms | 67.303, 71.050, 74.205 ms. Warm launches took 58.213, 52.153, 63.639 ms |
| Interaction | ≥120 FPS | Scrolling 299.67–300.33 changed presentations/s, resizing 293 distinct widths/s |
| Monitoring writes and daemon | Zero | Native and private tests reported zero storage writes, trace showed no internet connections, app exited with its tile |

Run the following from the project root after make build. For the paired test, save the stripped 10d0b8b binary as build/candidate/rc4 before rebuilding. Prerequisites and measurement limitations are in validation-rc2.md and workload-verification.md. Logs are in docs/results/revision5.

    make test
    make smoke
    python3 tests/layout.py
    tests/privacy.sh
    python3 tests/measure.py --runs 1 --seconds 40 --hidden-seconds 17 --warmup 3
    python3 tests/idle.py --compare build/candidate/rc4 --seconds 8
    python3 tests/idle.py --seconds 60 --samples 5
    PRESENT_COLD=1 PRESENT_PAIRS=3 src/tests/host-present.sh --app
    PRESENT_RESIZE=1 src/tests/host-present.sh --app
    python3 tests/reference.py build/mission/usr
    bash tests/hardware/run.sh

The native visible tile was 732 × 1390. Idle comparisons used a private 1261 × 1390 Sway tile with live Hyprland observations. Reported CPU sums all application thread schedstat counters divided by elapsed wall time. The previous median was 0.584% across five baseline runs, compared with 0.513% across five candidate runs. This is a 12.2% observed reduction. The ranges overlap. Activity varied substantially during the runs and the difference cannot be attributed solely to the code. The worker fixture separately confirms fewer wakeups for identical events. See validation-rc3-4.md.

Each launch was timed to the first compositor presentation of the populated application using an instrumented build. The cold set covered the executable, loader and link-time libraries on Btrfs. All 26 files had zero resident pages before cold launches and 3,376 pages before warm launches. Fonts, system metadata and the desktop remained warm. Scrolling and resizing use compositor timestamps and changed pixels or width over three seconds, excluding discarded submissions. The p95 presentation spacing was 3.33 ms.

The reference comparison ran each default workload for 20 seconds after three seconds settling. Mission Center 1.2.0 with Magpie used 6.453% CPU and 205,568 KiB final RSS. Vitals used 0.456% and 18,008 KiB. Both used 1024 × 720 software Sway without Hyprland attribution. btop 1.4.8 used 0.325% and 12,268 KiB on a drained 125 × 38 PTY. Feature sets and terminal overhead differ, so these are workload observations rather than a product ranking.

## Functional coverage and packaging

The scenario map in validation-previous.md, the completed review in interrogate.md and the recorded pressure tests in workload-verification.md describe the acceptance checks. The compiled UI replayed 311 actual guest observations. The Nehalem VM verified ACPI battery reporting, sleep and wake, operation during a 1,000-task load and clean shutdown. The virtual machine supplements the physical desktop. No second physical machine was available. The app has no screen-reader accessibility tree and some unavailable counter states share one visual placeholder. Intel and NVIDIA GPU telemetry remain outside scope.

Both local packages passed installation, desktop launch, upgrade, relaunch and removal on an empty Arch database with 105 verified runtime archives. Rebuilding from source reproduced the exact stripped binary. Both generated AUR recipes also built byte-identical executables using local archives. The official compiler's checksum is pinned in packaging/aur.sh. Public release URLs cannot be tested until approved publication. No AUR submission has taken place. The owner approved merging this candidate while retaining the CPU target for stable release.

## Sustained private CPU and endurance

Five consecutive one-minute windows at default settings measured 0.470%, 0.447%, 0.571%, 0.588% and 0.542% of one logical CPU. The average was 0.524%. Three of five intervals exceeded the strict 0.5% limit. Worker CPU alone ranged from 0.327% to 0.424%. No storage writes were observed. The single-binary idle command now returns failure whenever an interval reaches the limit, as the paired command already did.

The owner approved an alternative to eight hours for this check. The same executable ran for 5,850.34 seconds under private Sway, covering six complete 15-minute history windows. The harness sampled memory, file descriptors and storage writes once a minute and exercised output changes, hide/show and disposable processes every five cycles. The peak sampled RSS was 18,632 KiB. Median RSS fell from 18,282 KiB in the first hour to 17,188 KiB in the remainder. Median open files rose from 673.5 to 688.5 as the live process set varied. The original log retains its planned 28,800 seconds. After a window close request the kernel reported wait status zero for the matching PID before the controller stopped. The separate exit record preserves this observation.

In 59.45 seconds the second run exercised ten batches of 50 temporary children and 100 resize and workspace cycles. File-open events alone can come from other monitors. After allowing a process sampling interval, the Vitals file table directly showed 8–100 matching stat and io files per batch. The bounded cache can read and immediately close a file on collision. Zero matching files remained after each batch. Peak reported RSS was 18,284 KiB. The app exited normally and neither test recorded storage writes. Both checks passed. A leak or timer fault emerging only after several hours remains possible.

Verify the archived evidence with the following command.

    d=docs/results/revision5
    python3 tests/check-endurance.py "$d/endurance.jsonl" --accelerated "$d/churn.jsonl" --exit-record "$d/exit.json"

For a fresh paired run use the following commands. The original eight-hour check remains the default when running both the endurance harness and checker without options.

    python3 tests/endurance.py --seconds 5520 > build/long.jsonl
    python3 tests/endurance.py --accelerated > build/churn.jsonl
    python3 tests/check-endurance.py build/long.jsonl --accelerated build/churn.jsonl
