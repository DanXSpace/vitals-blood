# Vitals implementation record

Goal for stable release — satisfy all 17 application scenarios, eight performance targets and distribution requirements in SPEC.md. The owner approved merging the current candidate with the CPU miss documented. Stable publication remains pending.

| Step | Evidence |
|---|---|
| 0.0 Feasibility | Recorded the three prototypes, glossary and six architecture decisions before implementation. |
| 0.1 Core | Native Wayland tile and Blood application. Standalone delivery tests exercise frozen display, bounded history and shutdown. |
| 0.2 Processes | PID plus start time, raw and grouped views, bounded process handles, combined filters and ancestry tests. |
| 0.3 Desktop | Live Omarchy colour and font lookup, verified focus and stale destination rejection on Hyprland. |
| 0.4 Hardware | Real AMD GPU, CPU, memory, I/O, network and sensors. Battery and hotplug exercised through fixtures. |
| 0.5 Controls | Disposable process tests, independent signal confirmations and action guards. |
| 0.6 Insights | Pressure and recovery replay tests. Calibration still needs representative pressure recordings. |
| 0.7 Usability | Six application sizes and private compositor tests with partial palettes and multiple scales. No accessibility tree. |
| 0.8 Performance | See docs/validation.md. All eight SPEC.md targets, sustained visible CPU (0.454% average, 5 of 5 under 0.5%), and both approved endurance checks passed on RC6. |
| 0.9 Packaging | Source and binary local Arch recipes. Release archives, MIT licence, checksums and usage notes. |
| 1.0 Stable | Pending release approval and public tagging. Hardware coverage is documented in docs/validation.md. |

## Decisions from review

**Sequence Work into Verifiable Units** guided the small local commits. **Separate Before Serializing Shared State** kept the sampler, process adapter and native renderer isolated until their interfaces passed tests. Only publication and acquisition share a mutex. Worker shutdown precedes data disposal. Double stop and a deliberately stalled display have regression coverage.

**Test Behavior, Not Implementation** guided the entry-point event fixtures. Independent review showed that a disappearing selection could fall back to row zero, and exhausted Wayland buffers could leave actionable controls from a stale frame. The selection now requires explicit reselection and process controls wait for a frame callback. This callback signals compositor readiness. It cannot prove that the user read the warning. Repeated key events cannot confirm termination.

Failed process enumeration invalidates the previous view. Under file descriptor pressure the collector retires the cache and retries. Final focus checks include workspace as well as PID and address. Diagnosis replays samples collected while the UI was frozen. A dismissed occurrence stays suppressed during ordinary inspection. The replay window is bounded by configured history.

**Prove It Works** and **Explain the Number** guided the performance checks. Frame callback counts alone were discarded as evidence. The harness records presentation timestamps and sampled pixels. A resize request that left the presented width unchanged exposed a flawed workload. The revised harness counts successive presented widths and targets only the disposable probe. A real fractional-scale image exposed insufficient contrast with partial light themes. Colour correction now runs when the palette changes.

**Foundational Thinking** led to measuring first usable presentation and the CPU cost of both threads. **Model the Domain** separated a process lifetime from a numeric PID and a shared group from an exclusive workspace total. **Fix Root Causes** led to replaying missed samples rather than extending the alert timer. The release candidate keeps all original thresholds.

## Second release candidate

The earlier idle workload met the original visible and hidden CPU targets on this desktop. **Attack the Premise** led to measuring sampler time separately before attributing the miss to drawing. **Build the Lever** produced the paired display benchmark. **Explain the Number** keeps the rejected UID shortcut and the intermediate misses in the evidence. **Prove It Works** guided byte comparisons, native presentation feedback and clean package launches. See docs/validation.md for the qualifying scope.

The review exposed ten reproducible problems, including stale ownership, group CPU loss, stale graph pixels and mixed alert evidence. All ten now have local fixes. The independent review was interrupted and does not grant approval. The new binary needed separate endurance verification. Remaining release decisions include hardware validation, distribution and owner approval. No release tag or merge.

## Vitals for Omarchy release review

Both configured reviewers completed the follow-up review. The findings and local fixes are recorded in docs/interrogate.md. Three of five one-minute visible CPU measurements on the large private display exceeded 0.5% after the final scheduling change. The native Hyprland measurement passed. The release gate remains closed. See docs/validation.md for the exact executable digest, all comparisons, additional virtual machine coverage and the physical hardware limitation.

The owner approved the public name Vitals for Omarchy and a public repository. DanXSpace/vitals-blood was initialized with the project introduction and MIT licence. The public implementation uses one consolidated commit. Earlier commit IDs in benchmark and review notes refer to local development history.

The owner approved 92 minutes plus accelerated churn as an alternative to eight hours. RC5 passed both checks after 97.5 minutes and 500 temporary processes. The original CPU target remains unchanged.

## Sixth release candidate

A focused CPU optimization pass reduced visible idle CPU below 0.5% without changing default sampling cadences or dropping features. Persistent procfs, cpufreq, DRM, and hwmon descriptors, AF_UNIX `SIOCGIFINDEX` lookups, cached kernel-thread stat checks, Hyprland window change filtering, eventfd UI wakeups, incremental history acquisition, and bounded dual partial-mmap rendering lowered paired median CPU from 0.5359% (RC5) to 0.4604% (5 of 5 wins, non-overlapping ranges). Five consecutive one-minute windows averaged 0.4535% (range 0.4459% to 0.4592%) at 23.59 MiB peak RSS. All functional, native Hyprland, cold launch, 300 FPS presentation, KVM Nehalem, clean-root packaging, exact from-source reproduction, 92-minute endurance (peak 24,072 KiB, zero writes), and 500-child churn checks passed on binary `83e29c0f`. See `docs/validation.md` and `docs/results/revision6/`.
