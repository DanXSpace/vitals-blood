# Blood native feasibility probe

This standalone experiment runs against Linux x86-64 and Blood 0.0.25.
It sits outside the release build. All first-party executable source in this
package is Blood. It uses the installed SDL3, Wayland, Cairo and libc APIs.

From this directory in a Wayland session, run

```sh
mkdir -p ../build
blood check && blood lint
BLOOD_CPU=generic blood build --release --opt 3 -o ../build/probe
SDL_VIDEO_DRIVER=wayland timeout 5 ../build/probe
```

A successful run exits 0. It prints distinct UI and worker thread IDs, a live
memory reading in KiB, Wayland 0, Cairo 0 and eventfd true. The SDL window
stays hidden. The timeout bounds a stalled compositor round trip.

| Exit | What the probe checks |
|---|---|
| 1–7 | SDL video, window and display, Wayland interface lookup, sync request, dispatcher registration and callback delivery |
| 10–14 | memfd creation, sizing, writable and read-only mappings, Cairo pixel comparison |
| 20–21 | Separate OS thread and plausible memory reading on the test host |
| 30–31 | Nonblocking eventfd creation and delivery via a C-compatible pollfd |

With SDL_VIDEO_DRIVER=dummy the expected exit is 3 because no Wayland display
is available. The memory check assumes positive available memory on this host.
The probe reads trusted kernel fields only. Production collection must preserve
zero, absent and malformed values separately.

## What remains

The callback is a display sync. The mapped image is checked independently.
A real replacement for host.c must present mapped buffers, handle release and
frame callbacks, and survive resize, hide/show and shutdown. The worker
collects one sample. It does not exercise the bounded snapshot queue, process
identity checks, long-lived scheduling or the integrated performance budget.

Start migration with memory and swap parsing against the existing fixture cases.
Keep the C implementation as a comparison until results agree, including
unavailable readings. Reuse the RC6 workload and thresholds for the integrated
build. Preserve the existing release candidate until that comparison passes.
