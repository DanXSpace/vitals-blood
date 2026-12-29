---
status: accepted
---
# Build a native Wayland application in Blood

Keep monitoring logic, interaction state and layout in Blood, with direct Blood bindings for SDL3 window management and input, Cairo drawing and Wayland shared buffers. Prototype B's minimal first-party Blood UI window used about 85 MiB RSS, while the fallback stayed just under 25 MiB in a smaller tile. The different window sizes limit the comparison, and the memory target still needs validation across sizes.

## Consequences

Pin the Blood compiler and review upgrades against reproducible measurements. Keep Linux, Hyprland and Omarchy integrations behind separate adapters so the monitoring engine can operate without a desktop session.
