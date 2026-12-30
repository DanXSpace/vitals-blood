# Blood performance measurements

## Phase 8 Omarchy bar

The 100-second run measured **0.034% CPU**, **2.88 MiB** added idle RSS including **1.02 MiB** for the sampler, **6.93 MiB** after closing and **9 ms** to the first popup frame.


Run `build/tools build`, then `build/tools widget ../omarchy-vitals 100` from the application checkout. The plugin path must point to the matching checkout with its test host. The command uses a private 1024 × 720 Sway session, software rendering and an empty Quickshell cache. It leaves the installed bar alone.

The [recorded run](results/phase8/widget.log) used these [binaries](results/phase8/SHA256SUMS). The regression check requires less than 0.05% of one logical CPU, 3 MiB idle RSS over the host baseline, 1.5 MiB sampler RSS, 8 MiB over baseline three seconds after closing the popup and 20 ms to its first frame swap. It also checks that the sampler produced output, wrote no storage data and stopped when the widget was removed.

CPU includes the entire test host and the sampler. Linux process clocks include retired threads. RSS adds both processes and subtracts the host-only reading, so differences in shared library residency and allocator reuse can move the result across the threshold. The measurement starts four seconds after the widget loads. Popup latency runs from toggle dispatch to the first Qt frame swap in an instrumented copy. It excludes compositor presentation and the arrival of process rows. Results depend on the hardware and desktop session.

The helper omits the GUI libraries and collects only aggregate CPU usage. On AMD GPUs with the [Linux v1.3 metrics layout](https://github.com/torvalds/linux/blob/master/drivers/gpu/drm/amd/include/kgd_pp_interface.h), one snapshot supplies activity, temperatures and power. Other layouts and missing values use individual attributes. The dashboard scans process stat files and retains at most five rows. The widget uses an existing plugin-launched window when it supplies fresh readings.

Quiet updates now take up to ten seconds, so a new spike may appear later than with the original four-second cadence. Opening the dashboard requests details immediately. Disabling adaptive sampling restores the original idle cadence. The Phase 6 and Phase 8 measurements include different sampling policies.

## Phase 6 Omarchy bar at 6693b71

Vitals now includes a headless Blood sampler. The separate `omarchy-vitals` plugin at `3bdb919` uses Quickshell to share a single sampler across monitors. The widget requests a process scan only while the dashboard is open. The application repository has no QML or shell implementation dependency for standalone use.

The [idle measurements](results/phase6/idle.tsv) cover a minimal Quickshell bar running in private Sway at 1024 × 720 with software rendering on the Phase 5 host. The test used the plugin’s `tests/Host.qml` and the release binary from the [display checks](results/phase6/smoke.log). The host-only reading preceded widget loading. After four seconds of warm-up, combined Quickshell and sampler CPU time grew by 94.4 ms over 100 seconds, or **0.094% of one logical CPU**. This includes the test host. The sampler wrote zero bytes to storage.

Combined RSS at the end of idle was **4.72 MiB above the host-only baseline**, including 2.28 MiB for the sampler. The 5 MiB goal applies to idle before opening the dashboard. Loading popup components and Qt libraries increased the minimal host’s RSS. Three seconds after closing, combined RSS was still 15.66 MiB above baseline. Removing the last widget stopped the sampler. Shell memory also varies with the other components already loaded.

The [popup test](results/phase6/frames.log) recorded the time in milliseconds at left-click dispatch and at the first Qt frame swap of the popup window. The first open took 29 ms and subsequent opens took 4–6 ms. This measures submission of the first frame. Compositor presentation, completing the shell animation and receiving the first process list can take longer.

The [Blood suite](results/phase6/test.log) covers missing readings, warning levels, JSON escaping and the five-process limit. The plugin’s Qt tests exercise invalid data, markup and metric selection. Private Sway checks exercised two widgets sharing one helper, removal, compact mode and full-window launches. The plugin manager installed, updated, disabled and re-enabled the widget on Hyprland. Both [package checks](results/phase6/package.log) passed.

## Phase 5 performance at ebb8b19

The [performance check](results/phase5/performance.jsonl) passed on a Ryzen 7 7800X3D with 16 logical CPUs, Omarchy Linux 7.3.10-6, Blood 0.0.25 (generic x86-64, release, opt 3, stripped), Sway 1.12 and Hyprland 0.57.2. The desktop was 2560 × 1440 at 300 Hz and scale 1. Run `build/tools build` followed by `build/tools performance` on a quiet desktop. The default Overview has adaptive sampling on and notifications off. CPU is summed thread runtime as a percentage of one logical core.

| Check | Result | Limit |
|---|---:|---:|
| 1024 × 720 private Sway, RSS at end of three 30 s windows | 6.48, 6.57, 6.65 MiB | <8 MiB |
| Same windows, CPU | 0.195%, 0.196%, 0.188% | <0.25% |
| Hyprland, visible 1261 × 1390 for 30 s | 0.213% | <0.25% |
| Hyprland, hidden for 66 s including a background sample | 0.015% | <0.02% |
| Cold launch to first presentation | 34.6, 38.0, 37.4 ms | <40 ms |
| Changed frames during three seconds of scrolling | 900 in all six trials | ≥897 |

The 8 MiB goal applies to steady-state RSS at the benchmark size. The private window reached a 15.40 MiB high-water mark during startup. The larger visible tile peaked at 8.27 MiB in post-warm-up samples. A [4K run](results/phase5/memory.jsonl) at 250 ms intervals filled the 15-minute history and reached 8.16 MiB sampled RSS. Memory depends on task count, fonts, icons, devices and window size.

[Launch and scrolling results](results/phase5/presentation.log) use the instrumented application with Wayland presentation feedback. The runner verifies that the private executable and linked libraries have no cached pages before each cold launch. System fonts and the compositor can still be warm. The paired warm launches took 20.3–21.2 ms. The first trial had one discarded submission and no unresolved feedback. The [resize probe](results/phase5/resize.log) presented 893 changed frames in three seconds.

### Comparison with btop 1.4.8

Each [three-minute measurement](results/phase5/comparison.jsonl) used a separate 1024 × 720 window in private Sway, after three seconds of warm-up. Run `build/tools btop 180`. Foot is recorded separately and excluded here. Vitals slows activity sampling from one second to two and process scans from two seconds to four on a quiet Overview. The fixed runs disable this behavior. The two programs collect different metrics.

| Application | Activity interval | CPU | Ending RSS |
|---|---|---:|---:|
| Vitals, default | Adaptive | 0.193% | 6.96 MiB |
| btop, default | 2 s | 0.305% | 12.21 MiB |
| Vitals | 2 s | 0.287% | 6.86 MiB |
| btop | 1 s | 0.562% | 12.25 MiB |
| Vitals | 1 s | 0.378% | 6.86 MiB |

The fixed two-second CPU result is sensitive to workload. In a [30-second run](results/phase5/btop.jsonl), Vitals used 0.296% and btop used 0.289%. The longer run favored Vitals. Neither establishes a consistent lead at that interval.

### Implementation and validation

The first system and process reads can run concurrently with window and font setup. Vitals waits for both before drawing. During warm-up, it temporarily limits speculative mapping of adjacent code pages, then restores normal readahead after 12 seconds. A missing pagemap disables page reclamation. Vitals reuses the process baseline as a PID index and caches account names until the password file changes. Each scan still checks live ownership for user processes. On consecutive commits from one buffer, Wayland receives the changed pixel bounds. Buffer switches retain full damage.

The [suite](results/phase5/test.log) included 39 unit tests, process ownership changes under two descriptor limits, UI scenarios and hardware fixtures. [Display checks](results/phase5/smoke.log) also [passed on one logical CPU](results/phase5/single.log). The [hardware VM](results/phase5/hardware.log) resumed from sleep and scanned 1,072 processes. The [privacy trace](results/phase5/privacy.log) and [both package checks](results/phase5/package.log) passed. The [churn test](results/phase5/churn.jsonl) verified that all tracked process files closed after each of ten batches totaling 500 children and 100 resize and hide/show cycles.

The [endurance log](results/phase5/endurance.jsonl) covers 5 h 30 min of monitoring. Across 330 observations the highest sampled RSS was 7.70 MiB, with zero storage writes and 609–786 descriptors as the process population changed. RSS was 7.31 MiB after warm-up and 7.57 MiB at the last observation. This exceeds the 92-minute observation window in the [acceptance criteria](../SPEC.md) alongside the separate churn test on the same executable. We ended the planned eight-hour test early. Vitals closed normally with exit status 0.

## Phase 4 session analysis at 05fc41a

The [test suite](results/phase4/test.log) exercised the analysis controls at 360 and 1040 pixels, PID reuse, changes to group membership, single allocations, pauses and alert suppression. A separate Blood process allocated 768 KiB every two seconds. In a private Sway and D-Bus session with a 16 MiB threshold, the growth view flagged it and a Quickshell service received [one notification](results/phase4/notification.log). The test lasted 72 seconds, with the notification service running only inside the test session. A [Hyprland check](results/phase4/compact.log) opened Vitals with `--compact`, expanded it with C and toggled compact mode again. The compositor confirmed floating, pinning and restoration.

The [hardware VM](results/phase4/hardware.log) ran 1,000 extra tasks, the [churn check](results/phase4/churn.jsonl) completed 100 cycles with 500 children and the [privacy check](results/phase4/privacy.log) measured zero writes over eight seconds. These short runs do not establish endurance. Performance measurements below used default settings, with desktop notifications disabled. Enabling them keeps regular sampling active while hidden and loads libnotify when the first alert fires.

The [desktop run](results/phase4/native.jsonl) measured 0.405% of one logical core while visible at 1261 × 1390 and 0.039% while hidden, with a peak sampled RSS of 12.50 MiB. Three [cold launches](results/phase4/presentation.log) took 50.5–52.0 ms. Warm launches took 36.5–37.9 ms. Scrolling reached 300 FPS and [resizing](results/phase4/resize.log) reached 299 FPS.

| Application | Activity interval | CPU, one logical core | Ending RSS |
|---|---:|---:|---:|
| Vitals (default) | 1 s | 0.400% | 10.07 MiB |
| btop | 1 s | 0.600% | 12.19 MiB |
| Vitals | 2 s | 0.314% | 9.77 MiB |
| btop (default) | 2 s | 0.346% | 12.27 MiB |

Run `build/tools btop 30` to repeat the [comparison](results/phase4/btop.jsonl). Each of four 1024 × 720 Sway windows ran for 30 seconds after warm-up. The btop figures exclude Foot. Other validation workloads overlapped parts of this comparison. Vitals used less CPU at matched intervals in this run. The two-second gap is small. With the default intervals btop used less CPU. Vitals used less memory at both intervals, although the one-second result missed the 10 MiB stretch goal and CPU exceeded the 0.30% stretch goal.

The [initial idle run](results/phase4/overlap.jsonl) exceeded the 0.5% CPU target in one 30-second window at 0.591% during process churn. After the other tests finished, [three isolated samples](results/phase4/idle.jsonl) from `build/tools idle 30 3` averaged 0.450% with a maximum of 0.457%. All three recorded zero writes.

## Phase 3 hardware support at 9c0c4c1

The [desktop test](results/phase3/native.jsonl) measured 0.403% of one logical core for 30 seconds visible at 1261 × 1390 and 0.041% for 32 seconds hidden. Peak sampled RSS was 12.27 MiB. Three [30-second idle windows](results/phase3/idle.jsonl) averaged 0.455%. These meet the 0.5% visible and 0.1% hidden CPU limits. Visible CPU exceeds the 0.30% stretch goal.

This host has one AMD card. The [live trace](results/phase3/gpu-trace.log) shows one-second activity reads continuing while a separate thread checks for PCIe counters. This card exposes link speed and width but no packet counter. Intel Xe and i915, NVIDIA, multiple adapters, PCIe estimates and labeled per-core temperatures were checked with [fixtures](results/phase3/test.log). The NVIDIA tests load a Blood shared library with the NVML calling conventions. Physical Intel and NVIDIA performance remains unmeasured.

The [VM](results/phase3/hardware.log) ran 1,000 additional tasks. The [churn test](results/phase3/churn.jsonl) completed 100 cycles with 500 children. The [privacy run](results/phase3/privacy.log) recorded no writes in eight seconds. These are short checks. Earlier endurance and 4K results apply to other builds.

[Scrolling](results/phase3/presentation.log) reached 300 FPS and [resizing](results/phase3/resize.log) reached 297 FPS. Three cold launches took 118–214 ms, missing the 100 ms target. A [repeat](results/phase3/repeat.log) on the same build measured 49–52 ms for four cold launches. Warm launches spanned 35–60 ms across both runs. The cause of the variation is unknown.

| Application | Activity interval | CPU, one logical core | Ending RSS |
|---|---:|---:|---:|
| Vitals (default) | 1 s | 0.387% | 9.57 MiB |
| btop | 1 s | 0.569% | 12.19 MiB |
| Vitals | 2 s | 0.311% | 9.58 MiB |
| btop (default) | 2 s | 0.337% | 12.23 MiB |

Run `build/tools btop 30` to repeat the [comparison](results/phase3/btop.jsonl). Each of four private Sway windows ran at 1024 × 720 for 30 seconds after warm-up. CPU includes all application threads and excludes Foot. Other tests overlapped parts of the comparison. Vitals used less RSS at both intervals. Its CPU was lower at one second. At two seconds the small CPU difference reversed in an [interrupted 60-second run](results/phase3/partial-btop.jsonl), so the lead there is inconclusive. With the default intervals, btop used less CPU.

## Phase 2 customisation at 620b5b3

In a single [desktop run](results/phase2/native.jsonl) at 1261 × 1390, Vitals used 0.374% of one logical core while visible and 0.034% while hidden. Peak sampled RSS was 12.16 MiB. Three separate [30-second visible samples](results/phase2/idle.jsonl) averaged 0.407% CPU. This meets the 0.5% visible target and misses the 0.30% stretch goal.

The [live refresh trace](results/phase2/refresh.log) shows the same sampler opening `/proc/stat` at one second, then 250 ms, then two seconds. Closing without saving left the temporary configuration directory without a settings file. The [test suite](results/phase2/test.log) also checks explicit saving, restarting, overwriting a preset and refusing to replace symlinks.

| Application | Activity interval | CPU, one logical core | Ending RSS |
|---|---:|---:|---:|
| Vitals (default) | 1 s | 0.376% | 9.39 MiB |
| btop | 1 s | 0.607% | 12.23 MiB |
| Vitals | 2 s | 0.268% | 9.38 MiB |
| btop (default) | 2 s | 0.305% | 12.25 MiB |

Run `build/tools btop 60` to repeat the [comparison](results/phase2/btop.jsonl). Each application ran for one minute per interval in a 1024 × 720 private Sway window. Foot is excluded. Some validation runs overlapped these samples. Vitals used less CPU and memory at matched intervals. With both defaults, btop used less CPU.

Across the [first run](results/phase2/presentation.log) and [repeat](results/phase2/repeat.log), six cold starts took 49.1–52.6 ms. One warm start took 101.1 ms and the other five took 34.9–40.2 ms. Scrolling reached 300 FPS and [resizing](results/phase2/resize.log) reached 297 FPS. The 4K measurements below apply to earlier builds.

## Phase 1 monitoring features at 19fca74

At matched activity intervals Vitals used **43.6% less CPU at one second** and **15.3% less at two seconds** in this run. With both defaults, Vitals used 19.9% less RSS and 0.028 percentage points more CPU. Its one-second CPU use was above the 0.30% stretch goal.

| Application | Activity interval | CPU, one logical core | Ending RSS | Kernel high-water mark |
|---|---:|---:|---:|---:|
| Vitals (default) | 1 s | 0.328% | 9.78 MiB | 10.76 MiB |
| btop | 1 s | 0.581% | 12.29 MiB | 12.29 MiB |
| Vitals | 2 s | 0.253% | 9.66 MiB | 11.08 MiB |
| btop (default) | 2 s | 0.299% | 12.20 MiB | 12.20 MiB |

Run `build/tools btop 180` to repeat the [comparison](results/phase1/btop.jsonl). Four consecutive 1024 × 720 private Sway windows ran for three minutes each after a three-second warm-up. CPU includes all threads of each application. Foot 1.28.0 is measured separately and excluded from btop 1.4.8’s results. RSS includes shared pages. The desktop, 4K and validation runs overlapped parts of this comparison. Differences of a few hundredths of a percentage point can vary with host load.

### Cost of the new views

The [panel measurements](results/phase1/panels.jsonl) cover one minute per view in one 1024 × 720 private Sway session. Starting from Overview, press `2`, `V`, `Enter`, then `U`. Use `Esc` twice, then `3` and `N`, then `4` and `N`. Allow three seconds for each view to settle. The probe used the same per-thread CPU and RSS counters as the comparison. Each view was checked in a screenshot. The thread sample used PID 1 with one visible thread, and the selected Ethernet interface was idle.

| View | CPU, one logical core | Ending RSS |
|---|---:|---:|
| Processes with sparklines | 0.368% | 10.75 MiB |
| Expanded tree | 0.361% | 11.02 MiB |
| Live inspector | 0.271% | 11.13 MiB |
| Thread list | 0.264% | 11.15 MiB |
| Individual network interface | 0.308% | 11.22 MiB |
| Individual NVMe drive | 0.317% | 11.26 MiB |

All six views recorded zero storage writes. Vitals keeps one minute of CPU and memory history for up to 128 recently displayed process or group identities. Individual devices use timestamped slots, with up to 32 disks and 32 interfaces tracked in addition to totals.

### Validation

- [Five one-minute desktop samples](results/phase1/idle.jsonl) averaged 0.397% CPU. The highest was 0.416%. [Native Hyprland](results/phase1/native.jsonl) used 0.344% visible and 0.030% hidden, with peak sampled RSS of 12,556 KiB.
- The [16-minute 4K run](results/phase1/memory.jsonl) at 250 ms reached 11,044 KiB (10.79 MiB) at 15 minutes and stayed there through minute 16. It recorded no storage writes.
- [Three cold starts](results/phase1/presentation.log) took 50.241–52.396 ms. Scrolling reached 300 FPS and [resizing](results/phase1/resize.log) reached 297 FPS.
- [24 unit tests and integration checks](results/phase1/test.log), [scale and theme changes](results/phase1/smoke.log), [privacy tracing](results/phase1/privacy.log), [500 children and 100 window cycles](results/phase1/churn.jsonl) and [both Arch packages](results/phase1/package.log) passed. The [virtual machine](results/phase1/hardware.log) showed 5.0 W on its ACPI battery and resumed from sleep. The host restricted CPU energy reads, so CPU wattage was checked using fixture counters, including wraparound and hardware monitor fallback.
- The 920,024-byte stripped executable has SHA-256 `d13e1e69399625e2dfea0429a85899435256bc9b35ec05b62f1554b02dbf308d`. The longer endurance test below covers an earlier build.

## Previous build at f6c9a94

At the same activity interval, Vitals used **40.9% less CPU at one second** and **16.5% less at two seconds** in this run. With both defaults, Vitals refreshed twice as often and used 0.020 percentage points more of one core. Its ending RSS was 24.9% lower. The previous build measured 0.386% CPU at one second.

| Application | Activity interval | CPU, one logical core | Ending RSS | Kernel high-water mark |
|---|---:|---:|---:|---:|
| Vitals (default) | 1 s | 0.335% | 9.19 MiB | 10.42 MiB |
| btop | 1 s | 0.566% | 12.28 MiB | 12.28 MiB |
| Vitals | 2 s | 0.263% | 9.27 MiB | 10.51 MiB |
| btop (default) | 2 s | 0.315% | 12.23 MiB | 12.23 MiB |

Run `build/tools btop 180` to repeat the [four-window comparison](results/cpu/btop.jsonl). Each app ran in its own 1024 × 720 private Sway window for three minutes after three seconds of warm-up. The driver measures CPU time across threads. Foot 1.28.0 is accounted for separately and excluded from btop 1.4.8's figures. RSS includes shared mappings. The two programs do different work even at matched activity intervals. Other desktop and verification tasks overlapped parts of this run, so small differences can vary with host load.

Vitals keeps its one-second default. To match btop's two-second default, set `refresh_interval_ms = 2000` in [the configuration file](../README.md#optional-settings) and restart. The process scan still runs every two seconds. The [sampler](../src/sampler.blood) fetches per-core clocks and auxiliary temperatures without limits on demand for CPU details, Sensors and pause. Overview keeps collecting CPU and GPU temperatures and checking for thermal limits. The [process collector](../src/processes.blood) sizes its maps from the last scan.

### Checks on that binary

- [Five one-minute desktop samples](results/cpu/idle.jsonl) averaged 0.405% CPU, with a maximum of 0.458% and a peak of 11,388 KiB RSS. [Native Hyprland](results/cpu/native.jsonl) measured 0.336% visible and 0.036% hidden, with peak sampled RSS of 11,856 KiB.
- [Scrolling](results/cpu/presentation.log) reached 300 FPS and [resizing](results/cpu/resize.log) reached 296 FPS. Three cold starts took 49.979–51.142 ms.
- [19 unit tests and integration checks](results/cpu/test.log), [scaling and themes](results/cpu/smoke.log), [privacy tracing](results/cpu/privacy.log), [process churn](results/cpu/churn.jsonl), [guest suspend and resume](results/cpu/hardware.log) and [both Arch packages](results/cpu/package.log) passed. In private Sway, returning to CPU details via Sensors while paused produced a pixel-identical CPU view.

The 854,488-byte binary has SHA-256 `8e5cb009b2e9ddefae97c4a4406d35d4e0184e78cbcdff717750f56016605f68`. Longer 4K and endurance measurements below cover earlier builds.

## Previous build at ace03f9

In the [three-minute comparison](results/compact/btop.jsonl), Vitals ended at 9,644 KiB RSS and default btop at 12,496 KiB. Vitals used **22.8% less resident memory** in this test. At default settings btop used less CPU. Foot's costs are excluded from the btop figures.

| Application | Ending RSS | Kernel high-water mark | CPU, one logical core |
|---|---:|---:|---:|
| Vitals | 9.42 MiB | 10.81 MiB | 0.386% |
| btop, default 2 s | 12.20 MiB | 12.20 MiB | 0.285% |
| btop, 1 s | 12.17 MiB | 12.17 MiB | 0.562% |

Process RSS includes shared mappings. [Separate smaps_rollup snapshots](results/compact/anonymous.log) about 134 seconds into each window showed 2,948 KiB private dirty memory for Vitals versus 1,916 KiB for default btop. Neither had swapped pages. The measured RSS advantage does not establish a system-wide RAM saving of that size. Linux can keep file pages in cache, and other processes can use them. Wayland buffer storage can also outlive a mapping.

Vitals now asks Linux to release clean, file-backed system library pages after desktop initialization, font matching and the first successful paint. The loader retains the mappings, so later interactions can fault pages back in. This happens only during startup. The [Linux implementation](../src/startup.blood) skips writable segments, private copies, swapped pages and segments where it cannot verify page state. If the kernel restricts access to the process's own pagemap, the library optimization is skipped. The [sampler](../src/sampler.blood) now stores the twelve chart and alert values inline at full precision, retaining evidence labels and keeping current details in the live metrics.

### Checks on that binary

- [Five one-minute desktop samples](results/compact/idle.jsonl) averaged 0.447% of one logical CPU, with a maximum of 0.452% and peak RSS of 11,400 KiB.
- [Full 4K history](results/compact/memory.jsonl) peaked at 10,884 KiB (10.63 MiB) over 16 minutes at 250 ms, with no storage writes. This private Sway run used a different font and no Hyprland attribution.
- [Native Hyprland](results/compact/native.jsonl) peaked at 12,180 KiB (11.89 MiB) through a workspace move from 1261 × 1390 to 2536 × 1390. CPU was 0.397% visible and 0.038% hidden.
- [Scrolling](results/compact/presentation.log) reached 299–300 FPS, and [resizing](results/compact/resize.log) reached 298 FPS. Three cold starts took 51.917–55.928 ms. The private cold probe uses library copies outside the system library paths, so it skips the page advice for those copies.
- [All 18 unit tests and integration checks](results/compact/test.log), [scale and theme checks](results/compact/smoke.log), [syscall tracing](results/compact/privacy.log), [500 children and 100 window cycles](results/compact/churn.jsonl) and [both local Arch packages](results/compact/package.log) passed. The 92-minute run lower on this page belongs to an earlier binary.

The 842,200-byte stripped executable has SHA-256 `c806f80ae653591234c352cb109354eb7356a4d2da8659d21cd477a86c872753`. Run `build/tools btop 180` with btop 1.4.8 and Foot 1.28.0. The driver uses three consecutive 1024 × 720 private Sway windows, each with a three-second warm-up, a fresh configuration and 180 seconds of measurement. Vitals uses one-second resource updates and two-second process scans. The 4K and desktop tests overlapped part of the comparison. The hardware, compiler and other commands are in the reproduction section below. This build used three presentation pairs.

## Previous build at cf362ce

### Lower memory use and comparison with btop

This build keeps the selected font face and releases the index of installed fonts once matching finishes. It uses Fontconfig 2.17 or newer. Changing the configured font reloads the face. A live test changed JetBrains Mono to Adwaita Mono without restarting. The renderer now maps 512 KiB of scanlines at a time, plus page alignment. These are process RSS measurements including shared mappings. Wayland backing files and compositor memory are discussed below.

| Test | Earlier build | Current build |
|---|---:|---:|
| [Native Hyprland peak](results/lean/native.jsonl) including the wider hidden tile | 19,476 KiB | 16,144 KiB |
| [1261 × 1390 visible peak](results/lean/idle.jsonl) over five minutes | 19,308 KiB | 15,508 KiB |
| [4K peak after 16 minutes at 250 ms](results/lean/memory.jsonl) | 20,972 KiB | 17,796 KiB |
| Visible CPU, five one-minute windows | 0.434% mean | 0.450% mean |
| Native CPU, visible then hidden | 0.389% / 0.036% | 0.416% / 0.045% |
| [Scroll](results/lean/presentation.log) and [resize](results/lean/resize.log) | 300 / 299 FPS | 300 / 292 FPS |

The same machine and procedures were used for both builds. All five current CPU windows were under 0.5%. CPU and frame rates vary with desktop activity. Three cold launches took 50.494–52.938 ms. [All 16 unit tests and integration checks](results/lean/test.log), [layout and scaling](results/lean/smoke.log), [syscall tracing](results/lean/privacy.log), [500 children and 100 window cycles](results/lean/churn.jsonl) and [local Arch packages](results/lean/package.log) passed. The 92-minute endurance result below belongs to the earlier executable.

The current stripped binary is 838,104 bytes with SHA-256 `cba550138938e6de5583df906b06a82c68698be23b232decde8c2d9d4734700a`. Reproduce with the commands below, using three pairs for the presentation probe.

### btop comparison

Run `build/tools btop 180` with btop 1.4.8 and Foot 1.28.0. The [comparison log](results/lean/btop.jsonl) covers three consecutive 180-second windows in a private 1024 × 720 Sway session after three seconds of warm-up each. Each application used a fresh configuration. Vitals sampled resources every second and processes every two seconds without Hyprland integration. btop ran in a new Foot terminal for each interval. The 4K test ran concurrently, and the visible CPU test overlapped part of the comparison.

| Process | CPU, one logical core | Ending RSS |
|---|---:|---:|
| Vitals | 0.385% | 15.63 MiB |
| btop, default 2 s | 0.308% | 12.20 MiB |
| Foot hosting default btop | 0.235% | 23.96 MiB |
| btop, 1 s | 0.561% | 12.23 MiB |
| Foot hosting 1 s btop | 0.415% | 24.18 MiB |

The CPU values include each process’s threads. A dedicated terminal adds rendering work, while an existing one can share costs with other uses. Adding RSS across processes can double-count shared pages. Neither application's figures include the compositor.

## Earlier build at 138b846

The [original Blood port](blood-migration.md) exceeded both the CPU and resident-memory limits. The revised build reduced the peak on the native workspace change from 30,992 to 19,476 KiB. One early cold launch exceeded 100 ms. All ten cold launches in the larger repeat were below 54 ms.

| Check | Target | Measurement |
|---|---|---|
| [Visible CPU](results/blood-native/idle.jsonl), 1261 × 1390 | <0.5% of one CPU | Five 60-second windows averaged 0.434%, maximum 0.443%. Final RSS 17,724 KiB, high-water mark 19,308 KiB |
| [Native Hyprland](results/blood-native/native.jsonl) | <0.5% visible, <0.1% hidden | 0.389% over 60 s visible, 0.036% over 32 s hidden. Tile widened from 1261 × 1390 to 2536 × 1390. Peak 19,476 KiB |
| [4K history](results/blood-native/memory.jsonl), 3840 × 2160 | <25 MiB RSS | 16 minutes at 250 ms with 15 minutes of history. Final RSS 19,924 KiB, high-water mark 20,972 KiB (20.48 MiB) |
| [Endurance](results/blood-native/endurance.jsonl) and [validation](results/blood-native/validate.log) | ≥92 min with separate churn run | 5,520.001 seconds, alternating 800 × 600 and 1024 × 720 with hide/show cycles. Final RSS 18,836 KiB, up 64 KiB after warm-up. High-water mark 20,072 KiB, zero storage writes, clean shutdown |
| [Cold and warm launches](results/blood-native/presentation.log) | Cold <100 ms | Ten pairs took 48.399–53.630 ms cold and 33.252–37.103 ms warm. [Initial three pairs](results/blood-native/presentation-initial.log) included one 132.314 ms cold launch. Overall 12 of 13 cold launches passed |
| [Scroll](results/blood-native/presentation.log) and [resize](results/blood-native/resize.log) | ≥120 FPS | 300 changed frames/s scrolling and 299 changed widths/s resizing. Median spacing 3.333 ms, p95 at most 3.335 ms. Resize discarded 1,162 submissions with no feedback outstanding |
| [Process churn](results/blood-native/churn.jsonl) | 500 children, 100 window cycles | 39 seconds, 19,176 KiB high-water mark, 100 matching handles per batch and zero retained after every batch |
| [Monitoring](results/blood-native/privacy.log) | No storage writes or daemon | Eight-second syscall trace passed. The process closed cleanly and monitoring stopped. Long runs also checked write_bytes |
| Stripped binary | <5 MiB | 0.795 MiB |

### What changed

The old renderer mapped and prefaulted an entire shared buffer on each redraw. A 2536 × 1390 tile could add 13.4 MiB to process RSS while painting. The renderer now lays out the frame once, compares it with the previous contents of the selected buffer and paints only the affected bands. Each mapping holds up to 2 MiB of rows plus page alignment. Full and incremental draws share the same global pixel coordinates.

Wayland still needs the complete backing files. At 3840 × 2160 each buffer can hold 31.6 MiB of pixels and the client uses up to two. Unmapping a band removes those pages from the client's RSS. The compositor and kernel can retain the pixels. The 25 MiB limit measures process RSS including shared mappings, so these measurements cannot establish a 25 MiB system-wide cost.

History capacity follows the configured time range and refresh rate. At defaults it retains at most 911 slots, including scheduling slack. Copying samples into the UI thread’s history lets the worker reclaim transient storage sooner. Process sampling parses counters in the reusable read buffer and copies only the name. Sensor discovery skips missing optional attributes. Before starting the worker, Vitals briefly duplicates an event descriptor at a higher number so Linux can grow the descriptor table once. This avoids repeated stalls when the first process scan opens hundreds of files. The duplicate closes immediately. If the operation fails or the file limit is low, scanning works without it. The default resource interval remains one second, with regular process scans every two seconds and hidden collection every 15 seconds.

### Reproduction

Tested 2026-12-29 on a Ryzen 7 7800X3D with 16 logical CPUs, 30.94 GiB RAM, AMD graphics and NVMe storage. Linux 7.3.10-6-omarchy, Hyprland 0.57.2 at 2560 × 1440, 300 Hz and scale 1, plus private headless Sway 1.12 with Pixman at scale 1. The desktop remained in use. The endurance monitor ran alongside the other tests.

Blood 0.0.25 built the generic x86-64 release with optimization level 3 and strip. The executable is 834,008 bytes, SHA-256 `243b6a449f27fba88eb2e86496a94ef27796e923d24790978b6f9552221dfb19`. The installed files total 835,850 bytes excluding filesystem overhead and system packages. Direct dynamic dependencies include SDL3, Cairo, Wayland client, Fontconfig, json-c, libm and libc. See the [tool guide](../tools/README.md) for prerequisites.

Run from the repository root after compiling the Blood driver. Keep the executable unchanged for all measurements.

```text
build/tools build
build/tools test
build/tools smoke
build/tools privacy 8
build/tools idle 60 5
build/tools native 60 32 1 2
build/tools memory 960
build/tools endurance 5520 > endurance.jsonl
build/tools churn > churn.jsonl
build/tools validate endurance.jsonl churn.jsonl
PRESENT_COLD=1 PRESENT_PAIRS=10 build/tools present
PRESENT_RESIZE=1 build/tools present
build/tools hardware
build/tools reference /path/to/extracted/mission-center/usr 20
```

CPU percentages sum thread scheduler runtimes over wall time, with 100% representing one logical CPU. The idle test uses the default dashboard in a private Sway tile with access to live Hyprland window information. The native test verifies workspace visibility and tile dimensions every two seconds. Private endurance and memory sessions omit Hyprland attribution. RSS comes from smaps_rollup and high-water marks from VmHWM in procfs. Both are in KiB. Kernel accounting granularity can affect short-lived peaks.

The presentation test builds a separate instrumented copy. It times from just before launch to the first compositor presentation and counts changed pixel samples over three seconds using Wayland presentation feedback. For cold runs it syncs and evicts a private executable and copies of linked libraries, verifying zero resident pages with fincore. Warm runs read them back. System fonts, the compositor and other caches may already be warm. Resize drives the tile faster than the display can present submissions.

### Workload details

The release archive rebuilt to the same stripped executable byte for byte. The [test log](results/blood-native/test.log) records 15 passing unit tests plus integration checks. Pixel comparisons cover full and incremental draws at two scales, using small bands to force text and graphs across boundaries. History tests cover wraparound at 250 and 1000 ms, both endpoints and label alignment. Other checks cover process ownership, signals, pressure replay, local window attribution and navigation. [Smoke tests](results/blood-native/smoke.log) exercised dark, light, 1.25× and 2× layouts. [Both Arch payloads](results/blood-native/package.log) matched staging.

The [hardware run](results/blood-native/hardware.log) used a Nehalem-model KVM guest with a simulated 62% discharging ACPI battery. The guest suspended, resumed, then scanned 1,073 processes in 5 ms per scan. This measures process scanning in the guest. It excludes native rendering. A [separate session limited to 64 file descriptors](results/blood-native/low-fd.jsonl) operated with eight open descriptors and shut down normally.

The [reference run](results/blood-native/reference.jsonl) sampled each application for 20 seconds after three seconds of warm-up. The driver summed scheduler time for threads in the measured process group and recorded RSS at the endpoints. Mission Center 1.2.0 with its monitor process used 5.930% CPU and ended at 204,440 KiB. Vitals used 0.370% and ended at 17,724 KiB. btop 1.4.8 used 0.276% and ended at 12,436 KiB. The graphical programs used private 1024 × 720 Sway sessions without Hyprland integration. Mission Center used Cairo and a private D-Bus session. btop used a drained 125 × 38 pseudoterminal without a renderer. Differences in refresh policies, metrics, helper processes and rendering costs limit comparisons.
