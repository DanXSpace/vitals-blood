---
status: accepted
---
# Separate sampling from rendering in one process

Use one background sampling worker and a UI thread with bounded snapshot delivery. When rendering falls behind, the UI consumes the latest complete snapshot and skips superseded updates, keeping input responsive without an expanding queue. The prototypes sampled synchronously and did not validate this concurrency model.

## Consequences

The sampling worker retains pending samples until the UI drains them into rolling history so skipped redraws do not discard collected samples. Render on demand and calculate rates from elapsed observation time, preserving gaps across suspension.
