# Blood performance measurements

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

## What changed

The old renderer mapped and prefaulted an entire shared buffer on each redraw. A 2536 × 1390 tile could add 13.4 MiB to process RSS while painting. The renderer now lays out the frame once, compares it with the previous contents of the selected buffer and paints only the affected bands. Each mapping holds up to 2 MiB of rows plus page alignment. Full and incremental draws share the same global pixel coordinates.

Wayland still needs the complete backing files. At 3840 × 2160 each buffer can hold 31.6 MiB of pixels and the client uses up to two. Unmapping a band removes those pages from the client's RSS. The compositor and kernel can retain the pixels. The 25 MiB limit measures process RSS including shared mappings, so these measurements cannot establish a 25 MiB system-wide cost.

History capacity follows the configured time range and refresh rate. At defaults it retains at most 911 slots, including scheduling slack. Copying samples into the UI thread’s history lets the worker reclaim transient storage sooner. Process sampling parses counters in the reusable read buffer and copies only the name. Sensor discovery skips missing optional attributes. Before starting the worker, Vitals briefly duplicates an event descriptor at a higher number so Linux can grow the descriptor table once. This avoids repeated stalls when the first process scan opens hundreds of files. The duplicate closes immediately. If the operation fails or the file limit is low, scanning works without it. The default resource interval remains one second, with regular process scans every two seconds and hidden collection every 15 seconds.

## Reproduction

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

## Workload details

The release archive rebuilt to the same stripped executable byte for byte. The [test log](results/blood-native/test.log) records 15 passing unit tests plus integration checks. Pixel comparisons cover full and incremental draws at two scales, using small bands to force text and graphs across boundaries. History tests cover wraparound at 250 and 1000 ms, both endpoints and label alignment. Other checks cover process ownership, signals, pressure replay, local window attribution and navigation. [Smoke tests](results/blood-native/smoke.log) exercised dark, light, 1.25× and 2× layouts. [Both Arch payloads](results/blood-native/package.log) matched staging.

The [hardware run](results/blood-native/hardware.log) used a Nehalem-model KVM guest with a simulated 62% discharging ACPI battery. The guest suspended, resumed, then scanned 1,073 processes in 5 ms per scan. This measures process scanning in the guest. It excludes native rendering. A [separate session limited to 64 file descriptors](results/blood-native/low-fd.jsonl) operated with eight open descriptors and shut down normally.

The [reference run](results/blood-native/reference.jsonl) sampled each application for 20 seconds after three seconds of warm-up. The driver summed scheduler time for threads in the measured process group and recorded RSS at the endpoints. Mission Center 1.2.0 with its monitor process used 5.930% CPU and ended at 204,440 KiB. Vitals used 0.370% and ended at 17,724 KiB. btop 1.4.8 used 0.276% and ended at 12,436 KiB. The graphical programs used private 1024 × 720 Sway sessions without Hyprland integration. Mission Center used Cairo and a private D-Bus session. btop used a drained 125 × 38 pseudoterminal without a renderer. Differences in refresh policies, metrics, helper processes and rendering costs limit comparisons.
