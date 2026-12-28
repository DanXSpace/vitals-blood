---
status: accepted
---
# Account for application groups once across workspaces

Attribute each process to at most one application group and leave uncertain matches unassigned. If windows span workspaces and individual contributions are unknown, show shared usage once in aggregate totals and preserve the group's full value when filtering. Dividing totals by window count would invent precision.

## Consequences

A browser with windows on workspaces 1 and 3 and 4 GiB of shared usage appears under both filters. It contributes 4 GiB overall, with no implied 2 GiB allocation to either workspace.

Prefer proportional memory where practical and label summed resident memory explicitly when used as a fallback. Prototype C used summed resident memory and nearest window-owning ancestry, which can miss detached helpers or include unrelated descendants.
