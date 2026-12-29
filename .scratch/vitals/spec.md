# Vitals v1.0 — Know your machine.

Status: ready-for-agent

**Product specification · 28 December 2026**  
**Audience** — Omarchy users, especially developers working across multiple Hyprland workspaces.  
**Scope** — An open-source, native graphical monitor for Linux x86-64 on Wayland. Vitals is the working name.

## Problem Statement

When my desktop slows down, I can see a long list of busy processes, yet I still need to work out whether anything is waiting, which application to investigate and where its window is. A browser might own dozens of processes across three workspaces. Counting it three times misrepresents the problem. Focusing the first window with the right name can take me to the wrong task.

I need a fast way to follow the evidence from a system-wide symptom to a specific window. I also need to know when the evidence runs out. The monitor itself should leave enough resources for the work I am investigating.

## Solution

Open Vitals in a normal Hyprland tile. Four live summaries show CPU, memory, GPU and storage. Below them, a ranked application list sits alongside workspace filters. An insight appears only when measurements warrant attention.

For example, sustained memory pressure exposes the duration, available memory and largest candidate applications. Select a browser to inspect the measurements that put it on the list. If its windows span two workspaces, the inspection shows one shared total and a choice of destinations. Choose a window and press F. Vitals verifies the destination, requests focus and checks which window became active. If that window has closed, Vitals keeps the evidence visible and offers a refresh.

The core outcome is a trustworthy decision. The user can identify a candidate, inspect the evidence and reach the intended window, or understand why no reliable destination exists. The entire investigation works offline under the user's normal permissions.

## User Stories

### Understand the machine

1. As an Omarchy user, I want Vitals to open as a normal tile, so that my existing window controls work.
2. As a user, I want the four resource summaries to stay visible as I inspect details, so that I can compare related changes.
3. As a developer, I want to compare total CPU utilisation with individual logical CPUs, so that I can spot a single busy thread.
4. As a developer, I want frequency, temperature, load averages and CPU pressure together, so that I can interpret sustained CPU activity.
5. As a user, I want available memory, cache, swap and memory pressure distinguished, so that I can tell when memory is genuinely scarce.
6. As a user of AMD, NVIDIA or Intel graphics, I want to select each GPU and inspect available activity, VRAM, temperatures, power, fans, clocks and PCIe readings.
7. As a user, I want per-interface network rates and totals, so that I can identify the active connection.
8. As a user, I want mounted filesystem capacity separate from physical disk activity, so that I can distinguish low space from contention.
9. As a developer, I want eligible process disk activity alongside system I/O pressure, so that I can investigate slow builds.
10. As a laptop user, I want charge level and charging state when a system battery exists, so that I can monitor it without desktop users seeing irrelevant peripherals.
11. As a user with unsupported hardware, I want unavailable readings visibly distinguished from zero, so that I can trust the remaining measurements.

### Investigate a slowdown

12. As a user, I want an insight only after a meaningful condition persists, so that brief peaks do not interrupt my work.
13. As a user, I want each insight to show the observation, duration and relevant threshold, so that I understand why it appeared.
14. As a developer, I want high utilisation distinguished from pressure, so that a productive build is not automatically labelled a fault.
15. As a user, I want to inspect ranked candidate applications directly from an insight, so that I can explore a plausible explanation.
16. As a user, I want to dismiss an insight without immediately seeing it again, so that I can continue monitoring other resources.
17. As a user, I want 60-second, five-minute and 15-minute views, so that I can compare a spike with the preceding trend.
18. As a keyboard or mouse user, I want to inspect a historical sample and its time, so that I can read exact values.
19. As a user, I want to pause the display while collection continues, so that I can examine a moment without losing subsequent evidence.
20. As a returning user, I want visible gaps after sleep or missing samples, so that I do not mistake a discontinuity for a spike.

### Connect activity to applications and windows

21. As a browser user, I want related processes grouped together, so that I can see their combined activity.
22. As a developer, I want an expandable process tree and a raw process view, so that I can inspect individual workers and unassigned processes.
23. As a user, I want the CPU denominator and memory accounting method visible, so that I can interpret percentages above 100 and shared pages.
24. As a developer, I want to combine a name with user, CPU, memory, workspace and state filters, so that I can narrow a large list quickly.
25. As a user, I want sorting and live updates to preserve the selected identity, so that I do not act on a replacement row.
26. As a Hyprland user, I want to filter by workspace and see resource totals, so that I can investigate one part of my desktop.
27. As a user with windows on multiple workspaces, I want shared usage labelled and counted once, so that totals remain credible.
28. As a user, I want to distinguish an application without a visible window from an unassigned process, so that I understand what remains active.
29. As a user, I want inspection to preserve the evidence I selected, so that I can read it while live rankings change.
30. As a user, I want application icons, window titles and workspace identifiers when available, so that I can distinguish similar destinations.
31. As a user, I want to choose an exact focus target and verify success, so that I arrive at the intended window.
32. As a user, I want clear feedback if a target disappears or moves, so that I can refresh without focusing a substitute.

### Control a process safely

33. As a developer, I want to copy a process ID or explicitly copy its command line, so that I can use it in another tool.
34. As a developer, I want to open an executable's location, so that I can identify its installation.
35. As a user, I want to suspend and resume an eligible process, so that I can temporarily stop a workload.
36. As a user, I want to confirm graceful termination of an identified process, so that I can avoid closing the wrong work.
37. As a user, I want a separate force-kill action with a data-loss warning, so that a slow exit never silently turns into a forced one.
38. As a user, I want stale, protected and unauthorised actions blocked with an explanation, so that Vitals does not endanger my session.

### Fit the desktop and preserve privacy

39. As an Omarchy user, I want live theme changes and my configured monospace font, so that Vitals fits the desktop.
40. As a user with narrow tiles, I want a compact layout that preserves essential readings and actions, so that I can work beside another application.
41. As a keyboard user, I want every workflow available through visible shortcuts and focus indicators, so that I can work without a pointer.
42. As a mouse user, I want clickable summaries, rows, tabs and graph inspection, so that the same workflows are available without memorising keys.
43. As a user with accessibility needs, I want adjustable text, scaling, reduced motion and non-colour cues, so that the interface remains legible.
44. As a user, I want useful defaults and optional configuration with clear recovery from errors, so that setup is unnecessary.
45. As a privacy-conscious user, I want local processing without accounts, telemetry or persistent history, so that sensitive activity stays on my machine.
46. As a user, I want lower overhead on a hidden workspace and all collection to stop on quit, so that the monitor stays out of my way.
47. As a Linux user outside Omarchy, I want ordinary monitoring to survive missing desktop integrations, so that I can still diagnose the machine.
48. As an Arch user, I want reproducible installation, checksums and clean removal, so that trying Vitals leaves my existing bindings intact.
49. As a contributor, I want repeatable benchmarks and explicit hardware coverage, so that I can assess regressions and support claims.

## Implementation Decisions

### Product and architecture

| Decision | Production contract |
|---|---|
| ADR-0001 · Native Wayland | Blood owns monitoring, interaction state and layout. Blood calls SDL3, Cairo and Wayland directly through native bindings. Pin the compiler and lock dependencies. Prototype B used Blood 0.0.25. Review upgrades separately. |
| ADR-0002 · Snapshot delivery | One executable contains a UI thread and a sampling worker. Deliver complete snapshots through bounded communication. Slow rendering may skip superseded snapshots. The worker retains pending history independently of rendering. |
| ADR-0003 · Local monitoring | Read Linux metrics directly under current-user permissions. No background service, elevation or monitoring-related disk writes. Keep at most 15 minutes of history in memory. Discard it on exit. |
| ADR-0004 · Attribution | Count each process in at most one application group. Preserve uncertain matches as unassigned. Keep shared usage distinct from workspace-exclusive totals. |
| ADR-0005 · Focus | Preserve the inspected identity, revalidate its exact destination before dispatch and confirm the active window afterwards. |
| ADR-0006 · Insights | Use local deterministic rules with evidence, duration and recovery. Separate the pressure measurement from the ranking of possible contributors. |

Keep the monitoring engine independent of the desktop. Collectors supply timestamped observations and availability. The worker calculates rates, groups processes, maintains history and evaluates insights. The application controls selection, filtering, inspection and actions. The presentation layer renders the latest state on demand. Isolate Linux, GPU vendor, Hyprland and Omarchy integrations behind adapters. Avoid repeatedly launching command-line utilities to sample data.

### Measurement contract

| Subject | Required evidence | Default interval |
|---|---|---|
| CPU | Total and logical CPU utilisation, frequencies, temperature, load averages and pressure | 1 s for activity |
| Memory | Total, available, used, cached, swap and pressure | 1 s |
| GPUs | Per-device activity, VRAM, temperatures, power, fan speed, clocks and PCIe data where exposed. Label Intel awake time and AMD traffic estimates separately. | 1 s default for activity |
| Network | System and per-interface receive and transmit rates and totals | 1 s |
| Storage | Per-device read and write rates, I/O pressure and process I/O where readable | 1 s for devices |
| Processes | Identity, parentage, user, state, CPU, memory and available I/O | 2 s |
| Sensors | CPU package and core, GPU, motherboard and NVMe temperatures, fan speeds and voltages where available | 2 s |
| Filesystems | Capacity, used and available space by mount | 30 s |
| Desktop | Window, focus and workspace changes with reconciliation after reconnect | Event-driven |
| Battery | System battery level and charging state, ignoring peripheral batteries | Low-frequency sampling |

The table gives the regular cadence. At the default refresh setting a quiet Overview may use two seconds for activity and four seconds for process and sensor scans. Offer a fixed-rate option. Keep the regular cadence on detail pages and when desktop notifications are enabled. Other hidden windows may sleep for a minute, with an immediate refresh on return.

Use elapsed observation time for rates. Wait for two compatible samples before displaying a rate. Rebaseline after counter resets, device replacement or resume. Preserve missing, inaccessible and stale states separately from measured zero. Isolate failures, retry collectors and rediscover hardware without restarting the application. Hidden windows sample less often and avoid unnecessary rendering. Suspend collection during system sleep.

Compute used memory as total less available. Show cache separately. Prefer proportional memory where practical and label summed resident memory explicitly when used. System CPU utilisation spans all logical CPUs. Application CPU usage treats one busy logical CPU as 100%. Record units and measurement scope wherever ambiguity would affect an investigation.

Use fixed-capacity time-bounded history, reusable buffers, visible-row rendering, bounded icon and glyph caches and lazy process details. At one-second cadence a 15-minute range contains 900 sample intervals. Preserve the configured time span across changes in cadence. Do not retain continuous history for every process.

### Investigation and action rules

Use the following initial diagnostic rules for validation. A warning must include evidence, duration, severity and an appropriate inspection action. Apply recovery periods to avoid repeated toggling. Dismissal suppresses the current occurrence until recovery. Never turn a missing reading into a warning.

| Condition | Initial trigger | Severity |
|---|---|---|
| CPU contention | Above 90% system CPU utilisation for 60 seconds with corroborating CPU pressure | Warning |
| Memory contention | Sustained elevated memory pressure | Warning |
| Low available memory | Below 5% available with sustained pressure | Critical |
| Low filesystem space | Below 10% available, escalating below 5% | Warning then critical |
| I/O contention | Sustained elevated I/O pressure | Warning |
| Temperature | Hardware-provided warning or critical threshold | Corresponding severity |

For a single condition, display the highest applicable severity. Calibrate pressure cutoffs, persistence and recovery windows against recorded workloads before accepting the insights milestone. Where hardware thresholds are absent, display readings without inventing a critical limit.

Default to application groups ordered by descending CPU usage. A group represents one running instance. Names alone cannot establish membership. Use process ancestry as evidence and preserve uncertainty for detached helpers or unrelated descendants. A workspace filter includes a shared group's full labelled value. Never add overlapping filter results to produce a system total.

Inspection preserves the selected snapshot while live collection continues. Keep process identity tied to its lifetime, even across sorting or PID reuse. For multiple windows show a choice with workspace and distinguishing information. Disable focus when no reliable target exists. Recheck process identity, exact window and workspace immediately before dispatch. A changed destination requires refresh. A mismatched or missing final observation means focus is unverified.

Process controls act on one explicitly selected process. Recheck identity and permission at action time and use stable Linux process handles where available. Protect Vitals and critical session components. Require confirmation for SIGTERM and separate explicit confirmation with a data-loss warning for SIGKILL. Never escalate automatically. Label suspend and resume clearly and report failures. Command lines are copied only by explicit action. Do not log command arguments or window titles by default.

### Session analysis and notifications

Keep recent scan leaders available by sample time even when an application exits. Compare measurements against the preceding minute and identify likely contributors without asserting causality. Allow pinning one application for live comparisons. Distinguish sustained growth from one-off allocations. Separate observed login costs from lifetime counters of surviving processes. Keep these records in memory only.

Offer configurable pressure thresholds and opt-in desktop notifications. Send only generic issue categories and severity. Deduplicate sustained incidents, allow critical escalations and keep monitoring usable without a notification service.

### Desktop interaction

Use Prototype A's terminal-inspired layout, the workspace filters from its second design and the expanded CPU visualisation from its third. Keep horizontal tabs, a large central area and a compact status bar with network activity, temperatures and uptime. Selecting a resource replaces the central area while preserving summaries. Escape restores the previous context.

| Input | Behaviour |
|---|---|
| A | Timeline attribution, application comparison, sustained growth and login costs |
| C | Toggle compact monitoring and restore the previous layout |
| 1–5 | Overview, Processes, Network, Storage and Sensors, in order |
| J/K or Up/Down | Navigate rows while preserving selection by identity |
| H/L or Left/Right | Collapse or expand groups, or choose a destination during inspection |
| Enter, F | Inspect selection, then focus the selected window when eligible |
| Slash, S | Search, change sorting |
| Space | Freeze or resume the displayed timeline while sampling continues |
| Escape, question mark, Q | Back or dismiss, shortcut help, quit |

Respect text entry when shortcuts conflict. Support plain text and combined filters for application name, user, CPU, memory, workspace and state. Make matching, units and invalid filters visible. Provide equivalent mouse controls, hover and keyboard inspection of graphs, a 60-second default range, five- and 15-minute ranges, and immediate return to live data.

Use four summaries at wide and medium widths, a two-by-two layout when narrow and a single column at very narrow widths. Preserve actions and essential table columns. Use aligned monospace numbers, thin lines, subtle area fills, labelled resource colours, restrained transitions, visible focus, high contrast, configurable font size, HiDPI and fractional scaling. Respect reduced motion. Verify screen-reader behaviour and document any unsupported functionality.

Follow the active Omarchy palette and font live. Provide a fallback theme and keep core monitoring usable without Hyprland. Offer optional file-based settings for appearance, sampling, history, dashboard order, insight visibility, grouping and sorting. Recover valid preferences individually and explain invalid settings. No automatic session-state writes. Leave normal window placement to the compositor. Compact mode can float, resize and pin Vitals’ own window on Hyprland. Restore its original flags when expanding.

### Distribution and privacy

Ship an MIT-licensed Linux x86-64 executable, desktop entry and icon, documented source build, checksummed GitHub releases and Arch source and binary AUR packages. Document CPU requirements and runtime libraries. Let the package manager handle updates. Leave desktop configuration and the existing btop shortcut untouched. Any replacement binding is opt-in.

No accounts, advertising, analytics, remote inference, automatic network requests, crash uploads or automatic clipboard access. Explicit user actions such as copying a command line remain local.

## Testing Decisions

### Primary test boundary

Drive one application-level interface with controlled time, simulated Linux observations, Hyprland events and user actions. Observe the resulting user-visible state, requested external actions and their reported outcomes. Exercise collection, sampling, grouping, diagnosis, inspection and controls through this same boundary. Assert what the user can see or do. Avoid coupling tests to internal call order, widget trees or queue implementations.

Use recorded, sanitised Linux and hardware fixtures for repeatable inputs. Use real Wayland sessions for rendering, input, accessibility, exact window focus and performance checks. Confine destructive action tests to disposable child processes. The project has no production test suite yet. The three prototypes provide prior scenarios and measurements, with no production code dependency.

### Acceptance scenarios

| ID | Exercise | Observable result |
|---|---|---|
| A01 | Run one fully busy logical CPU on an otherwise idle 16-thread fixture. Then occupy two with one application. | The first system reading is about 6.25%. The second application reading is about 200%, with its denominator visible. |
| A02 | Supply 30 GiB total, 18.6 GiB available and 6.2 GiB cached. | Used memory is 11.4 GiB. Cache is visible separately. No pressure warning follows from those numbers alone. |
| A03 | Hold CPU above 90% without stalls, then replay 60 seconds of high utilisation with sustained pressure. | Only the corroborated condition gives a warning. It shows the measurements and offers candidate inspection. |
| A04 | Cross both free-space thresholds, dismiss the insight, recover and cross again. | One critical insight replaces the warning. Dismissal persists for that occurrence. A later occurrence can alert again. |
| A05 | Replay memory pressure below 5% available, I/O contention and a missing temperature threshold. | Low memory escalates to critical. I/O shows supporting evidence. An unknown thermal threshold produces no fabricated alert. |
| A06 | Start with one counter sample, reset the counter, sleep and resume. | Rates remain unavailable until valid deltas exist. History preserves the gap without negative or inflated rates. |
| A07 | Pause the display during activity and then return to live. Stall the UI while sampling continues. | The paused evidence stays stable. Live mode returns to the latest complete snapshot. Collected history survives skipped redraws. |
| A08 | Remove GPU, sensors, battery and Hyprland independently, then restore them. Deny one metric permission. | Unaffected monitoring continues. Readings recover without a restart. Peripheral batteries do not create a laptop view. No elevation prompt appears. |
| A09 | Give a browser 4 GiB of shared usage and windows on workspaces 1 and 3. Add a detached process and another browser instance. | Both filters show the shared 4 GiB. The aggregate counts it once. Uncertain activity stays unassigned and distinct instances remain separate. |
| A10 | Search a changing list of 1,000 processes with combined filters, then reorder the results. | Keyboard and pointer selection stay on the same identity. An exited identity cannot silently become a new selection for an action. |
| A11 | Choose one of two similarly named windows on another workspace and request focus. | Success requires confirmation of the exact selected window. A workspace change or a successful request alone is insufficient. |
| A12 | Close or move the selected window before focus. Separately simulate a dispatch followed by a different active window. | The first case prompts refresh without substitution. The second reports unverified focus. A background-only group has no focus action. |
| A13 | Reuse a PID after inspection, deny permission, select a protected process and cancel confirmation. | No signal reaches a replacement or protected process. Failures and cancellations do not escalate. |
| A14 | Suspend and resume a disposable child, then request termination while it ignores SIGTERM. | The child resumes correctly. Force kill requires an independent decision and confirmation. |
| A15 | Resize through wide, medium, narrow and very narrow tiles while switching light and dark themes. Repeat with keyboard only, large text and reduced motion. | Navigation, selection and essential readings remain usable. No information depends on colour alone. Record screen-reader coverage and scaling limitations. |
| A16 | Start offline with malformed preferences and monitor filesystem, clipboard and network activity through quit. | Valid settings survive. Invalid values receive explanations and defaults. No automatic clipboard access, network requests, monitoring writes, retained history or daemon remain. |
| A17 | Install, launch, upgrade and remove each supported package on a clean system. | Checksums match, dependencies resolve, the desktop entry works and existing Omarchy bindings and configuration remain unchanged. |

### Performance acceptance

Measure from the first runnable milestone. Treat every target as a release criterion. Any relaxation requires a recorded decision with the user's approval.

| Measure | v1.0 target | Verification |
|---|---|---|
| Cold startup | Under 100 ms | Measure launch to first visible usable frame with a documented cold-cache procedure. Report warm runs separately. |
| Visible idle CPU | Under 0.5% of one logical CPU | Sum process thread CPU time over elapsed steady-state time at default sampling. |
| Hidden idle CPU | Under 0.1% of one logical CPU | Repeat after switching away from the tile's workspace and verify visibility behaviour. |
| Resident memory | Under 25 MiB | Measure process RSS including shared mappings. Report steady state and peaks across representative tile sizes and populated history. |
| Stripped executable | Under 5 MiB | Measure the release executable after stripping. Report installed size and shared dependencies separately. |
| Interaction | Sustain 120 FPS on suitable hardware | Measure presented frames and frame spacing during scrolling and resizing on a capable display. Check that static views stop unnecessary redraws. |
| Monitoring writes and background service | Zero writes and no daemon | Trace normal monitoring and inspect remaining processes after exit. |
| Endurance | No unbounded growth | Observe an eight-hour run including process churn, history rollover, resizing and hide/show cycles. The owner also accepts at least 92 real minutes plus a separate 500-child, 100-cycle accelerated run on the same executable. Both must pass the memory and write limits and close cleanly. Check for retained process files after every batch. |

Publish the benchmark procedure, hardware, compositor, display scale, window sizes, compiler, enabled features, workloads, sampling intervals, raw results and limitations. Include 1,000-process stress, cold and warm launches and comparable btop and Mission Center runs. Identify differences in features and avoid ranking unlike workloads.

## Out of Scope

- Windows, macOS, a separate terminal interface, a floating overlay as the primary UI and automatic replacement of btop.
- Advanced battery analytics, power profiling, CPU throttling detection and process context-switch analysis.
- Persistent history, an always-on daemon, a bar widget and background recording after exit.
- Docker-specific grouping or management, per-application bandwidth accounting, SMART diagnostics, file discovery and space reclamation.
- Whole-group termination, priority changes, service management, automatic remediation and privileged helpers.
- Drag-and-drop dashboard editing, Flatpak and AppImage packaging.
- Cloud services, AI diagnosis, telemetry and automatic upload of user data.

## Further Notes

### Evidence and remaining uncertainty

- **Prototype A** established the terminal-inspired layout, workspace filtering and CPU detail direction using simulated data.
- **Prototype B** established native Wayland feasibility. At 768 × 1390, the short test recorded 0.2158% visible CPU, 0.0124% hidden CPU and up to 24.71 MiB sampled RSS. The stripped executable was 174,616 bytes. The first callback at 20.02 ms and the separate stress run at 298.4 callbacks per second leave cold startup and presented FPS unverified. Hiding the window explicitly did not validate workspace occlusion.
- **Prototype C** verified a controlled focus switch from workspace 2 to 8, stale-target rejection and a separate live process match. The pressure scenario was simulated. Its synchronous sampling, frozen collection during inspection, ancestry heuristic and summed resident memory were prototype shortcuts. Production behaviour follows the accepted decisions above.
- **Release questions** include the public name and package identifiers, calibrated pressure thresholds, protected session components, verified hardware coverage and screen-reader support. The working name overlaps existing Linux monitoring software. Resolve naming before public publication.

### Delivery sequence

Each milestone should produce a runnable, independently verifiable increment. The sequence describes scope and does not assign implementation tickets.

| Milestone | Outcome |
|---|---|
| 0.0 · Feasibility | Preserve prototype findings and establish reproducible baseline measurements. |
| 0.1 · Core | Native live CPU and memory dashboard, bounded snapshots and history. |
| 0.2 · Processes | Grouping, raw processes, stable selection, filtering and sorting. |
| 0.3 · Omarchy | Live theming, workspace attribution and verified focus. |
| 0.4 · Hardware | AMD GPU, network, storage, sensors and basic battery support. |
| 0.5 · Controls | Safe process actions and complete keyboard interaction. |
| 0.6 · Insights | Calibrated rules, recovery, evidence and candidate investigation. |
| 0.7 · Usability | Responsive layouts, accessibility and optional configuration. |
| 0.8 · Performance | Profile complete workloads, address budget misses and complete endurance testing. |
| 0.9 · Beta | Package, document and verify on additional hardware. |
| 1.0 · Stable | Pass the functional, performance and quality gates and publish the approved release. |

### Review and release

The sampling worker, snapshot delivery and shutdown involve concurrency. Apply high-effort review and include `/interrogate` when implementing these changes. Review identity checks and signal handling with special attention to races. The user approves before any merge.

For v1.0, require passing automated checks, reference-tool comparisons, verified supported hardware, reproducible public performance results, clean installation and removal, user documentation, the MIT licence, release artefacts and no known critical defects. Clearly document unsupported platforms and limitations.
