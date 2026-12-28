# Vitals for Omarchy 1.0 verification

## Portable candidate 3

Commit 4b6fdf5 produced SHA-256 `e6251fce59ff685caa59afcef58c08ec9e38b6607010f25ad3a6772f05f7f985`. The default release and instrumented presentation builds set BLOOD_CPU=generic. The earlier host-optimized candidates could crash on older processors. See workload-verification.md for the failure and direct verification on virtual Nehalem. Results are in docs/results/revision3.

**The repeatable visible CPU check failed.** The score below is the sum of all application thread CPU time divided by wall time on one logical processor. The default sampling rates and enabled features match validation-rc2.md. Run make test and make build with Blood 0.0.25. The physical workstation was a Ryzen 7 7800X3D with 16 logical CPUs, 30.94 GiB RAM, NVMe, AMD graphics, kernel 7.3.10-6-omarchy and Hyprland 0.57.2 at 2560 × 1440, 300 Hz, scale 1.

| Criterion | Observations |
|---|---|
| Visible idle under 0.5% | One 40-second 732 × 1390 native tile measured 0.49965%. Five 8-second 1261 × 1390 private tiles ranged from 0.488% to 0.564%, median 0.544%. |
| Hidden idle under 0.1% | 0.0482% over 17 seconds in a verified hidden workspace. |
| RSS under 25 MiB | 17.625 MiB native high-water mark. See endurance record for long-term usage. |
| Stripped executable under 5 MiB | 408,072 bytes, excluding runtime shared libraries. |
| Cold under 100 ms | 78.920, 90.811 and 97.673 ms. Warm runs measured 65.026, 98.886 and 57.419 ms. |
| Sustained 120 FPS | Six scroll runs at 296–300 changed presentations per second. Resize reached 292.67 distinct widths per second. p95 spacing was 3.33 ms. |
| Zero monitoring writes and no daemon | Zero storage bytes. Trace saw no regular file opens for writing, network access or additional exec. Normal shutdown confirmed. |
| Eight hours without unbounded growth | Pending complete digest-matched record. |

Run the following from the repository. Save the stripped d9f9b4c binary as build/perf/base for the comparison. See validation-rc2.md for the private disk cache eviction method and compositor feedback. The 26 private files had zero resident pages at every cold launch. Warm trials had 3,376 pages. Resize discarded 2,305 submissions including warmup. Only changed presentations count.

    python3 tests/measure.py --runs 1 --seconds 40 --hidden-seconds 17 --warmup 3
    PRESENT_COLD=1 PRESENT_PAIRS=3 src/tests/host-present.sh --app
    PRESENT_RESIZE=1 src/tests/host-present.sh --app
    make smoke
    python3 tests/layout.py
    tests/privacy.sh
    python3 tests/reference.py build/mission/usr
    python3 tests/idle.py --compare build/perf/base --seconds 8

Baseline and candidate alternated on private Sway displays with live Hyprland observations. The old median was 0.722% (0.493–1.162%). The observed median fell by 24.7%, but the baseline's spread exceeds the difference. This does not establish a general speedup. The private test requires every candidate run to stay under budget. Earlier testing on the superseded bfa15c5a binary also encountered a workspace change, interrupting its presentation and CPU series. Its completed native visible sample was 0.618%.

The reference workload ran each application for 20 seconds after a three-second warmup. Mission Center 1.2.0 with its helper measured 6.333% and 207,376 KiB final RSS. Vitals measured 0.432% and 18,076 KiB. Both used 1024 × 720 private software Sway without desktop attribution. btop 1.4.8 measured 0.333% and 12,332 KiB under a drained PTY without a terminal renderer. These measurements describe different workloads and are unsuitable for ranking applications.

The A01–A17 scenario map in validation-previous.md is supplemented by interrogate.md and workload-verification.md. The official public repository is https://github.com/DanXSpace/vitals-blood. The main branch began with the introduction and licence only. The generated AUR recipes reference future release assets. The local package tests do not establish public download availability. No AUR submission, stable tag or merge has been made.

## Fourth candidate and follow-up

Commit 10d0b8b produced `ab821b5f986a5b5f84f0d154695c560ffff1760b87506317f2a1a51b3f236847`. Clearing only updated spans saved 6.9% of mean raster CPU on 48 matched frames. It did not establish a whole-app win. With real desktop activity the five-pair full application comparison measured 0.555% median before and 0.629% after. The fourth candidate performed over 6,600 read calls in three trials compared with one such trial on the previous candidate. The change in workload makes the cause uncertain. The native idle trial was interrupted by a workspace change. Both results are retained in docs/results/revision4. The visible CPU criterion remained open.

A synthetic Hyprland event between two samples exposed a persistent timing offset. The regular activity and process cycles then published at different times. Five matched 9.3-second trials of the next scheduler revision injected an event 350–750 ms after launch. Returning the next process scan to the one-second default schedule kept all ten samples and six scans while reducing worker wakeups from 14 to 10 in each pair. The immediate event response and other configured intervals remain unchanged. The timing fixture uses the actual worker, poll and clock with substitute collectors. It does not measure whole-app CPU.
