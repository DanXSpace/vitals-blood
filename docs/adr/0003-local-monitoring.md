---
status: accepted
---
# Keep monitoring local and unprivileged

Run with the user's permissions and read Linux metrics directly, accepting incomplete visibility where access is restricted. Keep up to 15 minutes of monitoring history in memory while Vitals runs, with no monitoring database, background daemon or telemetry in v1. This limits exposure of potentially sensitive process and window information and keeps monitoring costs tied to the running application.

## Consequences

Closing Vitals ends collection and discards history. Unavailable measurements remain distinguishable from measured zeroes.
