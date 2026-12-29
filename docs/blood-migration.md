# Blood application port

The application is built entirely from the Blood package in `src/`. There are no project C sources, headers, or C build inputs in that package. From `tools/`, run `blood run -- build`, or build directly from the package directory with `BLOOD_CPU=generic blood build --release --opt 3`. The supported ABI is Linux x86-64 with Blood 0.0.25.

## What changed

- The [worker](../src/sampler.blood) samples on a Blood task. It publishes the latest metrics and process list under a mutex, retaining up to 3,602 pending history points. The UI transfers these into its own bounded history when it resumes. Event descriptors wake either side without busy polling.
- [Linux metrics](../src/metrics.blood) and [process scanning](../src/processes.blood) use procfs and sysfs directly. Process actions recheck ownership and start time and use pidfds for signals. [Hyprland](../src/hyprland.blood) communicates over local sockets.
- [Process trees](../src/model.blood) use an iterative walk over sorted siblings. The [live inspector](../src/trends.blood) reads fresh counters for the original PID, start time, owner and grouping while preserving the action target. The [thread list](../src/threads.blood) runs on the sampling worker only while requested.
- The [settings screen](../src/settings.blood) updates the running application. Refresh changes wake the sampling worker through the existing control descriptor. [Preference saves](../src/preferences.blood) replace a regular file only on request and keep layout presets separate from sampling and filter choices.
- [GPU discovery](../src/graphics.blood) matches DRM devices to hardware monitors by PCI address. [NVIDIA bindings](../src/nvidia.blood) resolve the optional driver library in the sampling task. The [test driver](../tests/nvml/mock.blood) builds as a separate Blood shared library and is loaded only by the metrics fixture. A separate task handles potentially blocking AMD PCIe reads while the GPU view is open.
- [Session analysis](../src/analysis.blood) records bounded scan leaders on the worker, tracks RSS by identity and ranks login processes. The [analysis views](../src/analysis_view.blood) share the existing timeline. Optional [notifications](../src/notifications.blood) use libnotify on the auxiliary task. The normal path loads no notification library.
- [Device histories](../src/devices.blood) use per-second slots keyed by interface index, disk sequence and name, or GPU identity. The worker coalesces pending device readings into at most 901 frames. The display retains up to 60 seconds for each tracked process, separate from the configured system history.
- [Wayland](../src/wayland.blood) tracks compositor releases for two shared buffers. [Painting](../src/paint.blood) compares drawing commands with the previous frame in each buffer. Blood calls SDL3, Cairo, fontconfig, Wayland, json-c and system libraries through the [package bindings](../src/package.blood). Changes to event layouts, struct offsets and callbacks need ABI review.
- The [Blood tool package](../tools/README.md) creates fixtures, starts disposable processes and virtual machines, checks results and stages Arch packages. The presentation probe defines Wayland protocol metadata in Blood. Arch package generation writes the required PKGBUILD files into the output directory. The test battery is an ACPI firmware description in ASL.
- GitHub language statistics depend on [Linguist support](https://github.com/github-linguist/linguist/blob/main/lib/linguist/languages.yml) for Blood. There are no language overrides in this repository.

## Reproducing the checks

Run the following from `tools/`. The [tool guide](../tools/README.md) covers external programs and longer tests.

```text
blood run -- build
blood run -- test
blood run -- smoke
blood run -- privacy
blood run -- churn
blood run -- idle 60 5
blood run -- hardware
blood run -- package
```

The [earlier validation report](validation.md) covers the pre-port candidate. Its release results do not transfer to this build.

## Before performance tuning on 2026-12-29

For the updated build, see the [performance results](performance.md). The measurements below cover the original port.

The stripped executable had SHA-256 `516667d5bcd2cdd77579889a7d7c50fe99811edcb91558403a06efe7205f09c6`. A clean build from the source archive matched it byte for byte. Both local Arch package payloads matched the staging directory.

- All 13 Blood unit tests passed, including pixel equality between incremental and full redraws. Integration tests passed for metrics, process ownership changes, stale targets, window attribution, navigation and pressure replay.
- Layout, smoke and syscall tracing passed. Accelerated testing completed 100 window cycles with 500 child processes and clean shutdown. The longer endurance qualification remains open.
- A KVM guest reported the simulated 62% discharging battery, suspended, resumed and scanned 1,074 processes. The Blood VM driver recorded all 311 samples across seven phases. Replay used the existing 311-sample trace.
- On native Hyprland, one private cold/warm pair reached first presentation in 82.9 and 73.0 ms. Scrolling showed 300 changed frames per second. The resize probe showed 298 changed widths per second with 1,342 discarded submissions.

**The original port missed two limits.** In a 1261 × 1390 headless Sway tile, successive one-minute CPU samples were 0.489%, 0.487%, 0.516%, 0.499% and 0.543% of one core. The mean was 0.507%. Two samples missed the 0.5% limit. Final RSS was 19,240 KiB and the high-water mark reached 25,656 KiB, 56 KiB above 25 MiB. The process recorded zero storage writes. Other verification jobs overlapped this run. Repeat under isolated conditions before release.

## Tooling migration checks

The Blood driver built the same executable as the earlier Make target. Local verification included a clean archive rebuild, Arch package comparison, disposable installation and upgrade, fresh-root desktop launches, and a full VM recording. The new log validator accepted the historical revision 5 endurance, churn and external shutdown records with their matching executable. This checks the validator only.

A short Hyprland run of the unchanged application measured 0.498% visible CPU over 15 seconds and 0.052% hidden CPU over 16 seconds. The compositor widened the tile from 1261 × 1390 to 2536 × 1390 on the hidden workspace. The memory high-water mark rose from 24,144 to 30,992 KiB, exceeding the 25 MiB limit. The native performance check correctly failed. This build had no full endurance qualification.
