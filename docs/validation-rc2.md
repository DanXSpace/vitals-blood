# Vitals 1.0.0 candidate 2 verification

The local x86-64 binary has SHA-256 `e4cff68d922752ae2b4270b52e1c2ec32cb3974eef9412f14013227ded152eaa`. This candidate is unsigned, unpublished and unmerged. The targets in SPEC.md remain unchanged. The results below apply to this workstation. Logs are under docs/results/revision2. See validation-previous.md for the baseline and interrogate.md for reproduced defects.

## Measurements

AMD Ryzen 7 7800X3D, 16 logical CPUs, 30.94 GiB RAM, AMD graphics, NVMe, Linux 7.3.10-6-omarchy, Hyprland v0.57.2, 2560 × 1440 at 300 Hz, scale 1. Blood 0.0.25, release optimization 3, stripped. No configuration file. All resources, insights, grouped processes and 15-minute history enabled. Default sampling intervals remain 1 second for activity, 2 seconds for processes and thermals, 5 seconds for battery and 30 seconds for mounts. Hidden polling slows to 15 seconds.

| Gate | Result on this system |
|---|---|
| Visible idle under 0.5% of one CPU | 0.414% over 20 s in a 1261 × 688 Hyprland tile. All five 1261 × 1390 private trials passed. |
| Hidden idle under 0.1% | 0.0424% over 17 s after moving the tile off the active workspace. |
| RSS under 25 MiB | 17.78 MiB peak in the native trial including shared pages. Full history check pending. |
| Stripped file under 5 MiB | 477,704 bytes (0.456 MiB). Dynamic linking excludes shared libraries. |
| Eight hours without unbounded growth | Pending. Inspect the final record and post-warmup trend in build/endurance-e4cff68d.jsonl. |

Run `python3 tests/measure.py --runs 1 --seconds 20 --hidden-seconds 17 --warmup 3` on Hyprland. The harness checks tile visibility, sums schedstat across all threads, and uses elapsed time for the denominator. It records RSS and kernel high-water marks. Mapping time is separate from presentation.

For the paired test, save the stripped d9f9b4c executable as build/perf/base and run `python3 tests/idle.py --compare build/perf/base --seconds 8` in the candidate checkout. Each pair starts the baseline then the candidate on separate private software Sway displays. Each settles for three seconds before the measured interval. Observations from the real Hyprland session remain enabled. The original binary measured 0.539–0.581%, median 0.551%. The new build measured 0.435–0.486%, median 0.469%. That is a 14.9% median reduction. This short comparison has fixed run order and varying live process activity. The earlier intermediate build missed the target at a 0.557% median in a busier session. See paired.jsonl and final-paired.jsonl for both trials and decision.tsv for the experiments.

The renderer compares commands, reconstructs affected scanlines and skips drawing operations outside the copied spans. The operating system counts writes to anonymous Wayland memory buffers as write calls. Storage write bytes are measured separately. The sampler coalesces duplicate desktop notifications and caches the CPU model until topology changes or reset. Ownership is refreshed before presenting actions. An experiment caching kernel task ownership was rejected because the time difference was small and the assumption unnecessary.

## Native interaction and privacy

Run `PRESENT_PAIRS=3 src/tests/host-present.sh --app` on an unobscured workspace with wayland-protocols. Six three-second scrolling trials at 1261 × 688 achieved 300.00–300.33 changed presentations per second with 3.33 ms p95 spacing. The small excess over 300 reflects the measurement window boundary. Run `PRESENT_RESIZE=1 src/tests/host-present.sh --app` for width changes between 800 and 1040 at height 720. The test observed 891 distinct successive widths in three seconds (297/s), p95 spacing 3.33 ms. Both exceed the 120 FPS target. Resize incurred 2,322 discarded submissions including warmup. The test counts compositor feedback with actual changed output, excluding discarded submissions.

Run `tests/privacy.sh` with strace on PATH. No regular file writes, file creation, internet connections or additional executable launches appeared in eight seconds of private monitoring. Anonymous display buffers are excluded. The trace identifies the wrapper by digest. The native trial independently reported zero storage write bytes. Closing the window ends the app. No daemon is installed.

## Endurance

Run `python3 -u tests/endurance.py >build/endurance-e4cff68d.jsonl` on a fresh path for a new run. Never overwrite a running test's output. The current trial uses a digest-matched copy under a transient user unit with a timeout. The test samples RSS, storage writes and file descriptors every minute, alternating 800 × 600 and 1024 × 720, switching workspaces and starting disposable children every fifth cycle. It uses a private Sway session without desktop event reconciliation. Run `python3 tests/check-endurance.py build/endurance-e4cff68d.jsonl` to reject incomplete logs, identity mismatches or exceeded limits. Inspect hourly medians after history fills for unbounded growth. Descriptor counts also depend on system process count. No partial test is accepted.

## Acceptance and limitations

Run `make test`, `make smoke` inside Hyprland and `python3 tests/layout.py` with Sway, grim and Pillow. The scenario mapping in validation-previous.md describes the original fixtures. New evidence follows.

* A01–05. Scripted load and pressure checks, paired trigger evidence, dismissal through gaps and observed recovery passed. Running tests/record-pressure.py captured 90 seconds of normal desktop activity without identities. The Blood severity function passed all 270 quiet checks. Sustained severe workload calibration on real machines is still open.
* A06–10. Short sleep rebaseline, process ownership changes, group event reconciliation, marked partial CPU totals and 1,000 simulated process rows passed. The churn probe retained the measured owner contribution in all four samples. Physical suspend and independent laptop and battery checks remain open.
* A11–15. Live focus switched between test windows and rejected the closed destination. Tests cover hidden and unmapped destinations, tall pointer input and timeline endpoints. All 48 render comparisons and ten graph scale cases matched a complete redraw. Dark, light, fractional and high-DPI output checks passed. There is no accessibility tree. Some unavailable counter states share one visual placeholder.
* A16. Malformed preferences, isolated trace and normal exit passed. No user shortcuts were modified.

## Startup and reference workloads

For a reproducible cold application test use `PRESENT_COLD=1 PRESENT_PAIRS=3 src/tests/host-present.sh --app` on a disk-backed checkout with fincore, ldd and glibc. The instrumented application, loader and link-time dependencies were copied to 26 private files on Btrfs. Each odd launch used fsync and POSIX_FADV_DONTNEED with zero resident pages verified by fincore. Before even launches all 3,394 pages were resident. The clock starts immediately before invoking the copied loader with a private library path. It ends at compositor presentation of the first populated frame. Rate values still require two observations. Font caches, dynamically loaded plugins, the compositor and system metadata were allowed to stay warm. This tests a cold application on a running desktop, not a cold boot. No global cache settings were changed.

| Launch to presented frame | Run 1 | Run 2 | Run 3 |
|---|---:|---:|---:|
| Application cold, target under 100 ms | 67.980 ms | 87.750 ms | 80.689 ms |
| Warm | 75.243 ms | 71.049 ms | 50.997 ms |

Run `python3 tests/reference.py build/mission/usr` with the extracted Arch Mission Center 1.2.0 package and btop 1.4.8. Single 20-second samples after three seconds of settling produced the following values. GUI applications used 1024 × 720 software Sway. Mission Center includes Magpie, with a private D-Bus and unavailable accessibility registry. RSS can count shared pages twice. Vitals had no Hyprland mapping in this test. btop used a 125 × 38 drained PTY with no terminal rendering. The workloads differ in features and overhead, so these results do not establish a ranking.

| Workload | CPU, one core | Final RSS in KiB |
|---|---:|---:|
| Mission Center and helper | 6.823% | 206,784 |
| Vitals | 0.379% | 17,904 |
| btop | 0.291% | 12,280 |

## A17 and release status

Both local Arch packages passed installation, desktop launch, upgrade to a disposable second package revision, relaunch and removal. Run packaging/test.sh project and packaging/lifecycle.sh followed by the builds and packaging/clean-root.sh in packaging/README.md. The empty Arch database resolved 105 runtime archives against local repository hashes. The desktop entry ran via GIO under private Sway. The fresh root used host repository metadata and the host compiler for builds. Unmapped FTP and games group IDs produced rootless ownership warnings. This verifies the local recipes without modifying the running OS. The installed package occupies 468.29 KiB excluding dependencies. Runtime dependencies include glibc 2.42 or later, SDL3, Cairo, Fontconfig, Wayland, json-c, libxkbcommon and a TrueType font provider.

The complete eight-hour record, additional supported hardware, severe workload calibration and distribution checks are still open. No remote is configured. Public naming, Blood compiler distribution, release URLs, public evidence and AUR resolution remain unverified. The review was partial. No merge or publication has been authorized.
