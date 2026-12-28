# Vitals release review

The release must preserve exact task and window selection, report the evidence behind warnings, and meet the original CPU, memory and frame targets while all collectors remain enabled. The review covered the implementation since 556a185 through 1cf638c and the then-uncommitted scanline renderer, subsequently recorded as 072501e.

## Independent checks

The configured reviewers were Opus at high effort and Codex CLI. Opus produced three local probes but its shell required approval. The parent inspected the sources and ran each probe against the isolated checkout, adding an assertion that a disposable child started successfully. Codex CLI stopped before its final report after an automated content flag. The parent reran its four completed functional probes. A separate session-model reviewer exercised the compiled Blood UI. These were partial reviews. No claim of an independent clean sign-off is warranted.

| Area | Reproduction and observed failure | Required outcome |
|---|---|---|
| Pointer input, Codex CLI | `bash build/repro/click.sh` opened PID 1025 at y=993. At y=1025 it printed event 202500060 but no inspection. | Every visible process row can be clicked. |
| Suspend, Codex CLI | `bash build/repro/resume.sh` printed `sleep=1s first CPU=50 history=50`. | Discard the cross-sleep delta, resume rates after the next compatible observation. |
| Focus, Codex CLI | `python build/repro/focus.py` printed `1 Focus verified` for both hidden and unmapped final observations. | Only visible matching destinations count as verified. |
| Graph edges, both | `bash build/repro/plot.sh` found 16 leftover pixels. Opus `build/repro/plot` found 740 after the high value changed at 3.7×. | Incremental and full paints match at all supported scales. |
| Process churn, Opus | `build/repro/group` showed about 99% for the owner while `GROUP cpu=NA` repeated on each child start. | Keep a clearly marked lower bound when only part of a group is measurable. |
| Group membership, Opus | The same probe returned `changed=0` for toggle, enter and leave group events. | Refresh potentially affected window mappings. |
| Ownership, Opus | `build/repro/owner` offered terminate after five cached observations. Fresh inspection refused with “Process changed. Refresh.” | The UI must withdraw unavailable actions. Preserve the final identity check. No signal reached a replacement. |
| Dismissal, UI reviewer | `python build/probe.py` showed “Critical · 11s” again after an observation gap without recovery. | Keep the occurrence muted until observed recovery. |
| Evidence, UI reviewer | The probe paired 2.40% stalls from one sample with 48% available from a later sample. A CPU alert showed only the threshold for a 13% stall reading. | Show contemporaneous evidence and measured corroborating pressure. |
| Timeline, UI reviewer | The final valid graph pixel gave “-1s 1%” with latest 0%. | Both endpoints must be reachable. |

The temporary probe commands above describe the original runs in their respective review worktrees. The maintained regressions are the way to rerun the checks from source. Run `make test` and the standalone pixel test below. Use `make smoke` in a live Hyprland session for real focus and native input.

    mkdir -p build
    cc -O3 src/tests/host-pixels.c -lSDL3 -lcairo -lfontconfig -lwayland-client -lm -o build/check-pixels
    build/check-pixels

No completed functional finding was discarded. One graph defect was independently reproduced by both reviewers and counted once. The two evidence symptoms share the same missing supporting value. The performance results are assessed separately.

## Resolution

Commits 7965009, 52ac05e, 3c19940, 5cda91b, 9d4ac1e and 095ff3c address all ten reproduced findings. The combined tests passed with the further renderer change 692987a. The permanent checks live in tests/app.py, src/domain_tests.blood, tests/delivery.c, src/tests/proc.c, src/tests/proc-windows.py and src/tests/host-pixels.c. The last comparison now runs during make test. The extra rendering work and fixes have local regression coverage but have not received another complete independent review.

## Completed follow-up review of d8a5939

The goal was to preserve the selected task and focus target, provide the evidence behind warnings, reach every investigation from the keyboard and keep all release targets. Both configured reviewers completed independent runs in fresh worktrees. I reran their reported commands against the reviewed revision. The table gives the original command under build/repro, a short excerpt from its output, and what had to change. The reviewer probes were temporary. Maintained tests ship with the source.

| Reviewer | Probe | Observed failure | Required behaviour |
|---|---|---|---|
| Codex CLI | python3 check.py sort | highlight Browser, highlight Other, Snapshot / PID 55 | Keep PID 42 selected across the sort. |
| Codex CLI | bash proc.sh 2>&1 filtered to omitted | hidden omitted, 1 Focus verified | Require explicit mapped and visible state. |
| Both | python3 linux.py disk and python3 alerts.py | /home 3% free after /data reached 3% | Retain the qualifying mount through recovery. |
| Both | python3 linux.py thermal and python3 alerts.py | Critical · 5s followed by empty evidence | Retain the qualifying reading and hardware threshold. |
| Opus | python3 alerts.py, mask case | frame 90 None | Dismissing /data must allow a new /home warning after its hold. |
| Codex CLI | python3 linux.py dismiss | muted followed by Critical · 13s | A04 requires suppression on the same mount until recovery, even during escalation. |
| Codex CLI | python3 linux.py cpu | CPU 1, 100%, 3456 MHz | Keep Linux CPU 2 when CPU 1 is offline. |
| Codex CLI | python3 check.py narrow | 4.20% … | Name available memory even at 320 × 350. |
| Codex CLI | python3 check.py filter | state:sleping, No matching processes | Explain invalid filter syntax. |
| Opus | python3 keyboard.py | keyboard False for CPU, Memory, GPU, 5m and 15m | Expose the same detail pages and graph ranges as pointer controls. |

Opus reported four findings and Codex CLI reported eight. Zero were dropped from either reviewer. Two duplicate reproductions were combined across reviewers. Mount and temperature evidence share one history fix. Also reproduced during local verification were a lost graph position on Back and L expanding a group instead of moving to the next window.

The fixes are in the changes from d8a5939 through 45e5149. Run make test to exercise the application, delivery, collector and process-window regressions. The reviewer evidence audit confirmed the previous executable's hash and short measurements, with no completed endurance record. This review records the failures of d8a5939 and local verification of fixes. It does not certify the successor's performance.
