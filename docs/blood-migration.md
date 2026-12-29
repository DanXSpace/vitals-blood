# Blood application port

The application is built entirely from the Blood package in `src/`. There are no project C sources, headers, or C build inputs in that package. Run `make build`, or build directly from the package directory with `BLOOD_CPU=generic blood build --release --opt 3`. The supported ABI is Linux x86-64 with Blood 0.0.25.

## What changed

- The [worker](../src/sampler.blood) samples on a Blood task. It publishes the latest metrics and process list under a mutex, retaining up to 3,602 pending history points. The UI transfers these into its own bounded history when it resumes. Event descriptors wake either side without busy polling.
- [Linux metrics](../src/metrics.blood) and [process scanning](../src/processes.blood) use procfs and sysfs directly. Process actions recheck ownership and start time and use pidfds for signals. [Hyprland](../src/hyprland.blood) communicates over local sockets.
- [Wayland](../src/wayland.blood) tracks compositor releases for two shared buffers. [Painting](../src/paint.blood) compares drawing commands with the previous frame in each buffer. Blood calls SDL3, Cairo, fontconfig, Wayland, json-c and system libraries through the [package bindings](../src/package.blood). Changes to event layouts, struct offsets and callbacks need ABI review.
- Python integration drivers create fixtures, launch disposable processes and check output. Shell scripts build Arch packages and stage test VMs. The optional presentation benchmark uses wayland-scanner to generate protocol metadata in a temporary directory. These tools are outside the application. GitHub language statistics depend on [Linguist support](https://github.com/github-linguist/linguist/blob/main/lib/linguist/languages.yml) for Blood.

## Reproducing the checks

Run `make test` for unit tests, rendering comparisons, fixture-based integration tests, process actions and pressure replay. Use `make smoke` for layout and a short live run. The following checks need extra local tools including Sway, strace, Arch packaging utilities and KVM for the guest.

```sh
bash tests/privacy.sh
python3 tests/endurance.py --accelerated
python3 tests/idle.py --seconds 60 --samples 5
bash tests/hardware/run.sh
bash packaging/test.sh project
```

The [earlier validation report](validation.md) covers the pre-port candidate. Its release results do not transfer to this build.

## Local results on 2026-12-29

The stripped executable had SHA-256 `516667d5bcd2cdd77579889a7d7c50fe99811edcb91558403a06efe7205f09c6`. A clean build from the source archive matched it byte for byte. Both local Arch package payloads matched the staging directory.

- All 13 Blood unit tests passed, including pixel equality between incremental and full redraws. Integration tests passed for metrics, process ownership changes, stale targets, window attribution, navigation and pressure replay.
- Layout, smoke and syscall tracing passed. Accelerated testing completed 100 window cycles with 500 child processes and clean shutdown. The longer endurance qualification remains open.
- A KVM guest reported the simulated 62% discharging battery, suspended, resumed and scanned 1,074 processes. A shortened pressure recording exercised all seven phases. Replay used the existing 311-sample trace.
- On native Hyprland, one private cold/warm pair reached first presentation in 82.9 and 73.0 ms. Scrolling showed 300 changed frames per second. The resize probe showed 298 changed widths per second with 1,342 discarded submissions.

**The performance checks are still open.** In a 1261 × 1390 headless Sway tile, successive one-minute CPU samples were 0.489%, 0.487%, 0.516%, 0.499% and 0.543% of one core. The mean was 0.507%. Two samples missed the 0.5% limit. Final RSS was 19,240 KiB and the high-water mark reached 25,656 KiB, 56 KiB above 25 MiB. The process recorded zero storage writes. Other verification jobs overlapped this run. Repeat under isolated conditions before release.
