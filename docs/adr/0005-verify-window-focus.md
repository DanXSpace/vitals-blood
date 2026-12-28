---
status: accepted
---
# Bind focus to the inspected window

Inspection preserves the evidence the user selected, even when rankings or window locations change. Recheck process identity, window address and workspace before requesting focus through Hyprland, then confirm which window became active. Matching an application name or accepting a successful dispatch alone could lead the user to another instance.

## Consequences

Offer an explicit choice when a group has multiple windows. If the selected window moved or closed, ask the user to refresh instead of silently substituting a different window. Validation and dispatch are separate operations, so report an unverified outcome if the final check fails.
