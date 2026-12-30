# Vitals for Omarchy

Vitals is a keyboard-driven system monitor built with [Blood](https://buildwithblood.com/) for Wayland. Trace a CPU spike to an application, narrow the process list to a Hyprland workspace, and jump to the window that owns it.

![Vitals CPU view showing 60 seconds of activity, processor temperature, and usage and frequency for individual cores](docs/cpu.png)

## What you can investigate

- **Which app is busy?** Group related processes or inspect individual tasks. Sort by CPU, memory or disk I/O, then filter by workspace, user or process state.
- **Was that a spike or sustained load?** Compare up to 15 minutes of CPU, memory, GPU and storage history. Freeze the display to inspect a sample while collection continues.
- **Is the machine under pressure?** Check network traffic, storage, temperatures and battery readings. Inspect the evidence behind an Overview warning before acting.

Vitals follows your Omarchy palette and monospace font. It keeps history in memory and stops collecting when you close the window. It needs no daemon, account or upload.

> **Built in Blood** · See the [performance results](docs/performance.md) and [migration notes](docs/blood-migration.md) for measurements, dependencies and tests. The [RC6 results](docs/validation.md) describe the earlier implementation.

## Install on Omarchy or Arch Linux

For x86-64 Wayland desktops, download the **vitals-blood-bin** package and **SHA256SUMS** from the same [GitHub release](https://github.com/DanXSpace/vitals-blood/releases). If no build is listed yet, use the source instructions below. In the download directory, verify the package before installing it.

```sh
pkg=vitals-blood-bin-1.0.0-1-x86_64.pkg.tar.zst
awk -v pkg="$pkg" '$2 == pkg {print}' SHA256SUMS | sha256sum --check --strict - && sudo pacman -U "./$pkg"
vitals-blood --version
```

The binary package needs no Blood compiler. These local packages are unsigned. The checksum detects download errors. Use the same procedure with the new filename to upgrade, or remove with `sudo pacman -R vitals-blood-bin`. If you previously installed a copy in `~/.local/bin`, check `type -a vitals-blood` for an older binary taking precedence.


## Build and run on Omarchy

Use a normal user account in a Wayland session. Install [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) and put `blood` on your `PATH`. The official compiler requires an x86-64-v3 build machine. The resulting executable targets baseline x86-64.

On Arch, the build tools are Git, Clang, Coreutils and Binutils. Runtime dependencies are `glibc`, `sdl3`, `cairo`, `fontconfig` (2.17 or newer), `wayland`, `json-c`, `libxkbcommon` and a TrueType font. Use a kernel with pidfd support.

```sh
git clone https://github.com/DanXSpace/vitals-blood.git
cd vitals-blood
cd tools
blood run -- build
../build/vitals-blood
```

For a desktop entry and package-managed upgrades, follow the [local Arch packaging guide](packaging/README.md). Choose either `vitals-blood` or `vitals-blood-bin`. The local binary build requires glibc 2.42 or newer. Neither package changes your keybindings.

## Omarchy bar plugin

The optional [Vitals plugin](https://github.com/DanXSpace/omarchy-vitals) puts CPU, RAM, GPU and temperature readings in Omarchy’s bar. Install the Blood application with `--bar` support first and make sure the shell can find `vitals-blood` on PATH. After building from source, run these commands from the application repository root.

```sh
install -Dm755 build/vitals-blood ~/.local/bin/vitals-blood
install -Dm755 build/vitals-blood-bar ~/.local/bin/vitals-blood-bar
omarchy plugin add https://github.com/DanXSpace/omarchy-vitals.git --enable
```

Left-click for the live dashboard, middle-click to toggle the compact window, or right-click for the full view. Use `omarchy-shell danxspace.vitals toggle` for a keyboard binding. The sampler is shared across screens and exits when the last widget goes away. Disable it with `omarchy plugin disable danxspace.vitals`.

![Vitals bar and expanded dashboard with sample history and example process names](docs/omarchy.png)

*Dashboard demonstration with example process names and graph history.*

The optional `vitals-blood-bar` helper uses the same Blood collectors without loading the desktop graphics libraries. The widget falls back to `vitals-blood --bar` on older installations. With adaptive sampling enabled, the helper waits ten seconds between quiet readings and four seconds during activity or pending alerts. Opening the dashboard requests an immediate process scan and 1.5-second updates. Set `adaptive_sampling = false` to keep the four-second idle interval.

While a compact or full window launched by the plugin supplies fresh activity readings, the plugin stops the separate sampler. The window also supplies the five largest processes on request. The sampler restarts after the window closes or if readings stall. Independently launched windows do not share data.

### Blood stream protocol

`vitals-blood --bar` runs without a window. It writes local, newline-delimited JSON to stdout until stdin closes. Send `+` to request the top five processes by resident memory and switch from four-second to 1.5-second sampling. Send `-` to stop process scans and return to the bar cadence. The widget handles this automatically. The sampler reads your alert settings at launch and leaves notification delivery to the desktop application.

- A version 1 sample has `v`, `at` (Linux boot time in milliseconds), `values`, `estimated` (GPU awake estimate) and `alerts`. Null means unavailable. The eleven values are CPU, memory and GPU percentages, CPU and highest GPU temperatures in °C, received, sent, read and written bytes per second, then CPU and highest reported GPU power in milliwatts.
- The five alert levels cover CPU, memory, I/O, disk space and temperature in that order. Values are 0 for clear, 1 for warning or 2 for critical.
- A separate version 1 `top` frame holds up to five rows of process name, PID and RSS in KiB. It excludes kernel threads, synthetic groups, command arguments and window titles.
- `--full` overrides the saved compact preference for one desktop launch. `--compact` opens the small monitor.

## Trace a slowdown

1. Press `6` to see CPU history and per-core activity. Use the arrow keys to inspect the graph. Press `Space` to freeze or resume the display.
2. Press `Esc`, then `2` to open Processes. Press `/`, type `workspace:3 cpu:>10`, and press `Enter` to find tasks using more than 10% of a core on workspace 3.
3. Press `G` to switch between applications and individual processes. Select a row with `J` or `K` and press `Enter` to inspect it. If several windows match, select one with `H` or `L` and press `F` to focus it.

### Investigate a slowdown

Press `A` to open Analysis. From a resource graph, move to the spike first and press `Space` to freeze it. Analysis carries the cursor across. Switch views with `1`–`6` or `Tab`. Press `Esc` to return.

| View | What to look for |
|---|---|
| `1` Timeline | Press `S` to cycle CPU, memory, combined disk I/O, GPU, download and upload. Hover or use left and right to compare a point with the average of available seconds in the preceding minute. The average needs ten seconds of readings. |
| `2` Apps | Compare CPU per logical core, resident memory and disk I/O. Use `J` and `K` to scroll, `Enter` to pin or release the first row, or click any row. Press `S` to change the ranking while keeping the pinned app visible. |
| `3` Growth | An orange `!` marks sustained RSS growth. Check the gain, time span and current footprint. A cache or shared pages can also grow, so this is a reason to investigate a possible leak. |
| `4` Login | Rank your processes started in the first two minutes of the logind session by CPU time. Opening Vitals during login captures observed CPU time and peak sampled RSS. Opening later shows surviving processes with lifetime CPU time and RSS at launch of Vitals. |
| `5` Units | Compare systemd services and Docker or Podman containers by cgroup memory, CPU and task count. Use `J` and `K` to scroll. The view checks up to 1,024 cgroup v2 directories, recognizes standard runtime names and needs no container socket. Parent services can include child workloads. |
| `6` Why | Read the evidence for likely bottlenecks and suggested actions at the cursor. Use left and right to change time, `J` and `K` to scroll and `1` to compare the timeline. |

The timeline keeps the name, PID and reading of the top CPU, RSS increase and disk I/O contributors from each scan. It uses the closest scan within 2.5 seconds, even if the process has since exited. These are candidates for investigation. For GPU and TCP history, open Resources on a process during the workload. Why and the expanded timeline show the closest watched PID within 1.5 seconds. These readings cover only that PID, including the leader alone for grouped applications. Vitals retains no socket addresses. Group totals exclude duplicate child rows. Summed RSS can count shared pages more than once.

Growth tracking covers up to 4,096 non-kernel applications and standalone processes. By default, the flag requires a gain of at least 16 MiB over at least one minute, with repeated increases of at least 512 KiB at roughly ten-second checkpoints. A single checkpoint accounting for more than three quarters of the gain suppresses the flag. A gap over five seconds, changed identity or changed group size starts a fresh baseline. The login list retains up to 128 entries for this run. It needs a readable logind session and leader. Short-lived processes between samples may be missed.

### Explain a slowdown

Press `A` then `6`, or click **Why?** on an Overview alert when space permits. To inspect a past slowdown, pause with `Space` on the graph, then select a point. The report follows that sample. It applies your current thresholds immediately, so it can explain a spike before the alert delay expires or show recovery while a warning is still visible.

- **CPU contention** requires high CPU use and at least 5% CPU stalls. **Memory pressure** uses the configured memory stall threshold. The report shows the nearest scan leader and the strongest sustained RSS increase, when available. A growing cache can look like a leak.
- **Likely swap thrashing** requires memory pressure and at least 128 pages per second moving in each direction for five seconds or more. Swap capacity alone never triggers it.
- **Likely disk saturation** requires I/O stalls at your threshold and at least one tracked disk active for 90% of the interval. Other I/O stalls appear as delays. Disk busy time alone cannot establish device saturation.
- **CPU thermal throttling** requires a recent increase in a Linux core or package throttle counter. Some systems expose only temperature limits. Those appear separately. **High GPU activity** requires at least 95% measured use and excludes Intel awake-time estimates.

All checks run locally. Vitals offers suggestions and leaves process and system settings unchanged.

### Inspect a process or application

In **Processes**, select a row, press `Enter`, then `V`. Press `Space` to freeze and resume, or `Esc` to return to the inspector. On a small tile, use `J` and `K` to scroll.

- **History** tracks CPU, memory and disk I/O while Resources is open. Use `0`, `[` and `]` for one, five and fifteen minutes, subject to the configured history length. Each plot scales independently. Grouped rows show application totals. The live counters above them describe the leader PID. Use `E` from the group inspector to inspect a member.
- **TCP** shows download and upload rates for connections visible at both samples. The fraction counts matched connections out of the current total. Vitals matches socket inodes and cookies using `ss` from the optional Arch package `iproute2`. UDP, other network namespaces and connections that close between samples are outside this view. Shared sockets can appear under multiple processes.
- **GPU** reports the busiest DRM engine across visible clients and their combined VRAM, preferring resident memory when available. Drivers vary in what they expose through Linux fdinfo. Shared clients can appear under multiple processes. The inspector examines up to 2,048 file descriptors. A dash indicates an unavailable value or a missing baseline.
- **Cgroup** reports CPU, memory and task count for the entire cgroup containing the PID. This can include other processes. CPU is expressed relative to a single logical core.

### Check drives and sensors

In **Storage** (`4`), use `B` or `N` to select a drive. Vitals runs the optional `smartctl` reader from `smartmontools` on the selected device and reports supported counters including health, endurance used, spare capacity, media errors, power-on hours and ATA sector counts. It requests standby protection, never elevates privileges and does not start self-tests. An access error or unavailable result says nothing about drive health.

In **Sensors** (`5`), look for motherboard temperatures, voltages, fan RPM, reported fan targets and alarms. For the first system battery, Vitals shows power, full capacity relative to design capacity, cycle count and estimated runtime where supported. The time estimate uses the current discharge rate and can change quickly with load.


### Keep a small monitor open

Press `C` or start `build/vitals-blood --compact` for a 360 × 224 window with the configured panels and a minute of history. Press `C` again or click **Expand** to restore the full view. Hyprland pins the floating monitor across workspaces and restores the previous floating and pinned flags on expansion. Other compositors decide placement. To start compact by default, turn on **Compact mode** in General and press `S`.

### Follow a process

On Processes (`2`), press `V` for a system-wide process tree. Use `H` to fold a branch or move to its parent and `L` to expand it. Sorting orders siblings. Filters hide nonmatching rows, so a matching child can appear as a root. Press `V` again to restore the previous list.

On wider tiles, the CPU and memory columns show the last minute of activity for visible rows. Each graph scales to its own peak. Vitals keeps up to 128 recent process or group histories, so a newly visible task can start with an empty graph.

Press `Enter` to follow a selection through ranking changes. The inspector updates CPU, memory, disk I/O, thread count and elapsed runtime. Groups show the leader’s runtime. For a single process, press `U` to see up to 512 readable threads sorted by cumulative CPU time. Scroll with `J` and `K`. Press `Space` to freeze or resume and `Esc` to return. Process actions stay tied to the original selection. If the PID is reused, the inspector stops following it.

### Find a busy disk or network interface

Press `3` for Network or `4` for Storage. Use `N` and `B` or click Next and Prev to cycle between totals and individual devices. Network and Storage remember separate selections. Hover or use the arrow keys to inspect both directions at the same time. Each graph has its own scale and peak. Press `9` for the storage capacity graph.

Activity history uses sample timestamps, including changes in refresh rate. Individual device histories keep up to one reading per second. Up to 32 interfaces and 32 physical disks have individual histories. Totals include all eligible devices. Device replacement starts a new history.

### Inspect GPUs and cooling

Press `8` to see GPU activity and VRAM history. Press `N` or `B` to change cards and scroll with `J` or `K` for power, fans, clocks, memory and PCIe details. The two graphs use a fixed 0–100% scale. Overview shows the highest reported activity among up to 32 GPUs. Device histories follow the PCI address when available.

| Driver | Available readings depend on hardware and permissions |
|---|---|
| AMDGPU | Activity, used and free VRAM, CPU-visible VRAM, GTT, memory activity, temperatures, clocks, power and fan RPM. Where the driver exports [PCIe packet counts](https://docs.kernel.org/next/gpu/amdgpu/driver-misc.html#pcie-bw), RX and TX are upper bounds based on maximum payload size. |
| Intel i915 and Xe | Graphics clock, hardware sensors and average power from energy counters. When direct activity is missing, **GT awake** estimates time outside the graphics tile’s idle state. Overview uses it only if no card reports utilization. |
| NVIDIA | Vitals loads the driver’s optional [NVML library](https://docs.nvidia.com/deploy/nvml-api/620/api/group__nvmlDeviceQueries.html) to read activity, memory, fan percentage, temperature, clocks, power and PCIe throughput. No command-line helper is needed. |

PCIe link speed and width describe the connection. They do not measure traffic. Integrated GPUs may have no dedicated VRAM. A dash means no sample is available. Vitals skips cards reported as suspended.

Press `6` for CPU temperatures and `5` for the full sensor list, including motherboard temperatures, voltages and fan speeds. Vitals keeps the kernel’s sensor labels. If your CPU reports only package or chiplet temperatures, those readings stay separate from the logical CPU rows.

## Keyboard reference

| Keys | Action |
| --- | --- |
| `,` | Open Settings |
| `A` · `C` | Analysis or compact mode |
| `A` then `6` | Explain current or historical pressure |
| `1` · `2` · `3` · `4` · `5` | Overview, Processes, Network, Storage, Sensors |
| `6` · `7` · `8` · `9` | CPU, memory, GPU, storage details |
| `0` · `[` · `]` | Show 60 seconds, up to 5 minutes or the configured longer range |
| `I` · `D` | Inspect or dismiss the leading Overview warning |
| `W` · `G` | Choose a workspace or toggle process grouping |
| `V` · `H` · `L` | Toggle the process tree, fold or expand a branch |
| `Enter` · `U` | Inspect the selection, then open the thread list for an individual process |
| `V` in the inspector | Open live resources and application history |
| `B` · `N` | Previous or next GPU, network interface or disk |
| `S` · `R` | Cycle the sort column or reverse its order |
| `L` · `H` · `E` | Expand, collapse, or open members from group inspection |
| `?` · `Q` | Show help or quit outside text entry |

Search combines terms separated by spaces, such as `firefox user:alex mem:>1GiB state:sleeping`. Names ignore ASCII case. Use `pid:42` or `ppid:1` for an exact match, `threads:>4` for thread count, `kernel:yes` or `kernel:no` for kernel tasks, and `io:>1MiB` for disk I/O per second. Numeric limits accept whole percentages or KiB, MiB and GiB. Press `Esc` to clear the query. Use individual processes for PID and parent searches. Kernel tasks must be enabled in Settings to appear in searches.

For an individual process, `P` suspends or resumes, `T` requests termination and `X` requests a force kill. Confirm separately with `Y` or cancel with `Esc`. **Force killing can lose unsaved work.** Vitals never signals an entire group or escalates automatically.

Outside confirmation, `Y` copies the PID, `A` copies the command and `O` opens the executable directory. Clipboard managers may retain sensitive command arguments.

## Readings and privacy

System CPU spans all logical processors. A process using two cores reads 200%. Memory used equals total less available. P denotes proportional memory. An asterisk marks summed resident memory, which can count shared pages more than once. Small groups get a bounded attempt at proportional readings. A ≥ prefix marks a lower bound when some group members lack a compatible CPU sample. Workspace totals exclude groups shared between workspaces. Filtering shows their full usage. Mapping relies on window ownership and same-user ancestry, so detached workers may remain unassigned. Missing or unprimed readings show a dash. A history gap can mean sleep or a hidden tile.

Vitals reads per-core clock speeds and temperatures without alert limits when you open CPU details or Sensors, and once when you pause. CPU and GPU temperatures and sensors with alert limits stay active on Overview.

CPU details (`6`) show power from readable Linux package energy counters or a supported CPU hardware monitor. Energy readings need two samples. A dash means the reading isn’t available. The battery status includes wattage when the system battery reports power or both voltage and current. Charging and discharging use the reported status. Vitals runs without elevated privileges.

On Overview, Vitals normally samples activity every second and scans processes and sensors every two seconds. During quiet periods these intervals stretch to two and four seconds. CPU usage of 15% or more, GPU usage of 30% or more, memory stalls of at least 1%, or I/O stalls of at least 5% bring back the faster cadence at the next sample. A desktop event can trigger an earlier scan. Battery and mount checks run on the first sample due after five and thirty seconds respectively.

Hidden windows sample once a minute and refresh when shown. Enabling desktop notifications keeps regular sampling active even while hidden. Without Hyprland, core metrics work and desktop attribution is unavailable.

## Customise Vitals

Press `,` or click **Settings**. Use `Tab` or `1`–`5` to change sections, up and down to select a row, and left and right to change it. Changes apply immediately. **Done** or `Esc` keeps them for this session. Press `S` to save defaults for future launches. Searches and process history stay in memory.

- **General** adjusts refresh in 250 ms steps, history length, font size, temperature units, animations, grouping, sorting and kernel task visibility. Sort by CPU, memory, disk I/O, name, PID, threads, runtime or user. Changing the refresh rate preserves existing samples. Reducing history discards older samples.
- **Panels** lets you toggle a resource with `Enter` and move it with the arrows. Keep at least one visible. Network shows receive speed and opens the Network tab. You can also hide insights, the wide Overview workspace sidebar and process sparklines.
- **Colours** lets you cycle swatches or press `Enter`, type six RGB hex digits and press `Enter` again. Use `Backspace` outside the editor to restore the theme colour. Temperature display supports Celsius, Fahrenheit and Kelvin. Alert thresholds keep their original units.
- **Presets** offers four layout slots. Select a slot with the arrow keys and press `W` to store the current panel arrangement. Repeat `W` to confirm replacing a saved layout. Press `Enter` to load it, then `S` if you want it as your default. Presets leave timing, colours and process preferences alone.
- **Alerts** adjusts CPU utilization, memory and I/O stall thresholds, free disk space, RSS growth and delay. CPU alerts also require at least 5% CPU stalls. Automatic delay uses 60 seconds for CPU, 10 seconds for memory, I/O and storage, and 2 seconds for sensor limits. A custom delay applies to those five rules. Growth always needs at least a minute.

Desktop notifications are off by default. Enable them under **Settings → Alerts** with `Enter`. They require `libnotify.so.4` and a desktop notification service. Vitals sends only the alert category and severity. It suppresses duplicate warnings during an incident and rate-limits repeat warnings for two minutes. A critical escalation can notify immediately. With notifications enabled, sampling continues at the normal cadence while hidden. Notification evaluation waits while the display is paused or a process inspection is open. Closing Vitals stops collection.

### Configuration files

The app only writes preferences on explicit save. Layout files are named `layout-1.toml` through `layout-4.toml` beside the main config. Saving uses a temporary file and an atomic rename. If the destination is a symlink, edit its target by hand.

Create `$XDG_CONFIG_HOME/vitals-blood/config.toml` or `~/.config/vitals-blood/config.toml`. Restart after editing by hand. Use the flat subset below, one value per line. Invalid values fall back individually. Font size accepts 11–26, refresh 250–10000 ms and history 1–15 minutes. Small tiles cap scaling to keep actions visible.

```toml
theme = "omarchy"
font_size = 14
refresh_interval_ms = 1000
adaptive_sampling = true
history_minutes = 15
animations = true
compact = false
desktop_notifications = false
cpu_limit = 90
memory_stall = 1
io_stall = 5
disk_free_limit = 10
growth_mib = 16
alert_seconds = 0
resources = ["cpu", "memory", "gpu", "storage"]
show_insights = true
group_by_application = true
sort_by = "cpu"
reverse_sort = false
show_kernel = true
show_workspaces = true
show_sparklines = true
temperature_unit = "celsius"
graph_cpu = "auto"
graph_memory = "auto"
graph_gpu = "auto"
graph_storage = "auto"
graph_write = "auto"
graph_network = "auto"
graph_upload = "auto"
```

Set `adaptive_sampling = false` for a fixed one-second activity interval. Choosing any refresh interval other than 1000 ms also disables adaptive sampling. For example, `refresh_interval_ms = 2000` samples activity every two seconds and keeps the regular two-second process scan.

## Verification and limits

From `tools/`, run `blood run -- test` for unit and integration tests. Use `blood run -- smoke` for the private Sway checks and `blood run -- present` for compositor presentation feedback. The [tool guide](tools/README.md) lists commands and dependencies. Hardware coverage depends on readable procfs, sysfs and hwmon data. Cairo controls currently lack a screen-reader accessibility tree. No X11 backend.

## Inside Vitals

The [application](src/main.blood), [sampling worker](src/sampler.blood), [Linux collectors](src/metrics.blood), [process controls](src/processes.blood), [Hyprland integration](src/hyprland.blood) and [Wayland renderer](src/wayland.blood) are written in Blood. Blood calls installed system libraries through its foreign function interface. The [build, test and packaging tools](tools/main.blood) are also Blood. Arch packaging generates the Bash-format recipes required by makepkg in the release directory.

Released under the [MIT licence](LICENSE).
