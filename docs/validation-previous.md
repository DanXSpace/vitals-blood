# Vitals 1.0.0 candidate verification

This local build is under review. A release requires owner approval, a complete endurance record, consistent performance on the intended hardware and the open checks below. Evidence is in `docs/results`. All numbers refer to the executable with SHA-256 `7ef09e6ac247a38e6fe9b128ac0e018d047e8075089b5eb671bcabb0b00ca7b2` or its instrumented presentation build.

## Machine and procedure

AMD Ryzen 7 7800X3D, 16 logical CPUs, 30.94 GiB visible RAM, AMD amdgpu, NVMe, Omarchy kernel 7.3.10-6-omarchy. Hyprland v0.57.2, 2560 × 1440, 300 Hz, scale 1. Blood 0.0.25 release optimization 3 and strip. Dynamic libraries include SDL 3.4.22, Cairo 1.18.6, Fontconfig 2.18.4, Wayland 1.26.0, json-c 0.19 and glibc 2.44. ELF metadata reports baseline x86-64 and a highest required glibc symbol version of 2.42.

The normal configuration includes all four resources, insights, grouped processes and 15-minute history. Activity samples every second, processes and hardware sensors every two, mounts every thirty, battery every five. The idle window uses event waits. System resource changes still cause redraws. Hidden sampling slows to fifteen seconds.

### Launch and interaction

Run `PRESENT_PAIRS=3 src/tests/host-present.sh --app` on an unobscured workspace with wayland-protocols installed. A temporary instrumented copy requests compositor feedback. Timing starts immediately before process launch and ends at the first compositor presentation after the first complete snapshot. Rates still need their second sample. The probe fsyncs its own executable and requests cache eviction with POSIX_FADV_DONTNEED before odd launches. It explicitly reads the executable before even launches. Shared libraries, fonts, filesystem caches and the compositor remain warm. This is a limited cold-start approximation. Full cold startup below 100 ms remains unverified.

| Observation | Result | Target |
|---|---|---|
| Executable eviction requested | 53.805, 61.552, 79.413 ms | <100 ms cold |
| Preloaded executable | 57.905, 55.170, 61.031 ms | Report separately |
| Scrolling 1261 × 1390 | 299–300 changed frames/s over six 3 s windows, p95 spacing 3.33 ms | ≥120 FPS |
| Resize 800–1040 × 720 | 865 successive width changes in 3 s, 288.33/s, p95 spacing 3.33 ms | ≥120 FPS |
| Stripped file | 469,512 bytes, about 0.448 MiB | <5 MiB |

Run `PRESENT_RESIZE=1 src/tests/host-present.sh --app` for the independent resize workload. Only the test tile is floated and resized. The probe counts advancing presentation timestamps, sampled pixel changes and actual widths. Resize can submit many more frames than the display accepts. The compositor discarded 2,179 submissions over the full resize run, including warmup. All feedback resolved. No discarded frames count toward the target. Timing is specific to this display.

### CPU and memory

`tests/measure.py` sums per-thread Linux schedstat execution time, divided by elapsed time for one logical CPU. RSS includes shared mappings and is sampled with kernel high-water measurements. The probe verifies an ordinary tile, moves only its own window to an unused workspace without following, and checks that it is hidden. Launch-to-map polling differs from presentation. Restart measurements if the workspace changes. The background endurance test uses its own private compositor.

A 20 s visible trial while other desktop checks were running measured 0.7214%, above the <0.5% goal. Hidden CPU was 0.0386% over 17 s against <0.1%. RSS reached 18.09 MiB. The next trial stopped when visibility changed. Both are retained in measure.jsonl. The previous renderer build had five completed trials under both CPU limits. Those measurements do not qualify the current binary.

The follow-up Hyprland run in idle.jsonl ended when the active workspace changed. The private test `python3 tests/idle.py` holds the view at 1261 × 1390 on a software Sway output with read-only observations from the running Hyprland session. After three seconds of settling, three successive 20-second samples used 0.927%, 0.951% and 0.673% of one CPU. The 60-second average was 0.850%. This exceeds the target. Changing the spare buffer lifetime alone did not resolve it. A smaller 1024 × 720 session without mapping passed in one trial. The larger test includes live desktop activity and uses another compositor, so the difference cannot be attributed solely to window size.

Cost probes compiled at -O3 on this machine measured 3.72–4.95 ms per warm process scan across approximately 520 processes, and 0.81–2.05 ms per activity sample or 2.32–3.03 ms with thermals. At default cadence these reads alone consume much of the 5 ms/s budget. Reproduce with src/tests/proc-bench.c linked with processes.c, SDL3 and json-c, and src/tests/metrics-bench.c linked with metrics.c. Probe times exclude rendering. The upper bounds were measured independently.

### Comparisons

Run `python3 tests/reference.py build/mission/usr` with an extracted, checksum-verified Arch Mission Center package, bubblewrap, dbus, Sway and btop. Mission Center 1.2.0 and its Magpie helper ran with isolated D-Bus and disabled external networking. The private session lacked a working document portal and accessibility registry. RSS sums can double-count shared pages. The GUI programs used 1024 × 720 headless Sway with software rendering. btop 1.4.8 used a drained 125 × 38 PTY without a terminal renderer. Each ran once for 20 seconds after three seconds settling. Background workload varied. These runs describe different defaults and do not establish a ranking.

| Workload | CPU, one core | Final RSS |
|---|---:|---:|
| Vitals, no Hyprland mapping | 0.453% | 17,860 KiB |
| Mission Center with helper | 5.976% | 204,748 KiB |
| btop | 0.382% | 12,436 KiB |

### Endurance and privacy

Run `python3 -u tests/endurance.py` under a user account with Sway. The 28,800-second test samples RSS, write bytes and descriptor counts once a minute, alternating 800 × 600 and 1024 × 720 outputs, hiding and restoring the window and starting short-lived children every five cycles. The final record must report normal completion, zero write bytes and peak sampled RSS below 25 MiB. Inspect the time series after history fills for sustained growth, allowing for the changing number of live processes. The private compositor exercises the core monitor without Hyprland event reconciliation. The current run writes to `build/endurance-7ef09e6a.jsonl`. The earlier run was stopped after a theme correction changed the binary.

`tests/privacy.sh` runs an eight-second isolated trace with strace. It recorded one exec, no file opens for writing, no regular-file writes and no internet sockets. Graphics buffers use anonymous memfds. Disk write counters stayed at zero. The test harness writes its own measurements. The application exits with the window, with no monitoring service installed. A clipboard action is available only after explicit input. The privacy trace records the digest of its launcher script.

## Functional coverage

Run `make test` for automated checks, `make smoke` inside Hyprland, and `python3 tests/layout.py` with Sway, grim and Pillow. Local rendered test images may show process names, so they stay under ignored build paths. All signal tests use disposable children.

| Scenarios | Evidence and remaining limits |
|---|---|
| A01–02 | Linux counters show 6% for a 1/16 busy fraction. Application fixture shows 200% of one core. The 30 GiB fixture reports 11.40 GiB used with 6.20 GiB cache. |
| A03–05 | Busy without stalls stays quiet. Sustained 97% CPU with 7% pressure warns after 60 seconds. Memory critical, I/O pressure, missing limits, filesystem threshold edges, dismissal, escalation and recovery have deterministic tests. Pressure thresholds still need recorded workload calibration. |
| A06–08 | Counter reset, rebaseline, process lifetime, hardware removal, peripheral batteries, missing data, frozen snapshots and continued collection tested. Actual suspend and battery-powered hardware need verification. Several inaccessible and missing counters share a dash in the UI. |
| A09–10 | Mock clients cover shared groups and multiple destinations. Entry-point tests exercise combined search, workspace changes, 1,000 simulated rows, ancestor ordering and selection loss. The stress test does not create 1,000 live processes. |
| A11–14 | Live two-window focus and closed-window rejection. Fixtures cover final workspace mismatch, protected processes, reused PIDs, failed enumeration, unavailable buffers and exhausted descriptors. Child tests exercise stop, resume, termination and force kill. |
| A15 | Six simulated tile sizes plus live light/dark replacement, 125% and 200% scaling, font size 19 and motion disabled. Large text is capped for small views. No screen-reader tree. |
| A16 | Partial malformed settings, offline startup and trace above. Unavailable controls and clipboard paths reviewed. |
| A17 | Staging and local package transactions use both recipes. A separate clean image, desktop launcher integration and live AUR resolution remain unverified. |

## Distribution

Run `packaging/test.sh project` and `packaging/lifecycle.sh`. Package roots use the host's installed dependency records and runtime libraries. Both install the executable, desktop entry, icon and MIT licence. Local recipes require adjacent archives. The candidate remains unsigned and unpublished. No remote is configured. The public name, additional hardware evidence, compiler dependency and public release locations remain open.
