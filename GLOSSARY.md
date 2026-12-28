# Vitals

Vitals helps Omarchy users investigate slowdowns by connecting resource pressure to application activity and the workspaces where applications have windows.

## Language

### Resource measurements

**Utilisation**  
The share of a resource's capacity in use over a measurement interval. High utilisation can coexist with little pressure.  
_Avoid_ Load, saturation

**Pressure**  
The share of time that tasks spend stalled while waiting for CPU, memory or I/O resources. System-wide pressure alone cannot identify the responsible application.  
_Avoid_ Usage, utilisation

**System CPU utilisation**  
The fraction of total processing capacity in use across all logical CPUs. A fully occupied logical CPU on an otherwise idle 16-thread machine accounts for about 6.25% of total capacity.  
_Avoid_ CPU per core

**Application CPU usage**  
Processing time consumed by an application group relative to the capacity of one logical CPU. Two fully occupied logical CPUs amount to 200%.  
_Avoid_ Share of system CPU

**Available memory**  
An estimate of how much memory applications can obtain without swapping, including reclaimable memory.  
_Avoid_ Free memory

**Proportional memory**  
Resident memory attributed to a process by counting private pages in full and dividing shared pages among the processes that map them.  
_Avoid_ Private memory

**Summed resident memory**  
The sum of the resident memory of individual processes in an application group. Several processes can count the same shared pages, so this figure can exceed the group's physical footprint.  
_Avoid_ Unique memory, proportional memory

### Observation and diagnosis

**Sample**  
A measurement of one metric for a particular subject at a particular time. An unavailable measurement is missing evidence, whereas zero is a measured value.  
_Avoid_ Snapshot

**Snapshot**  
A collection of related samples and their application and workspace associations for one observation of the system.  
_Avoid_ Sample, history

**History**  
A time-ordered series of samples for the same metric and subject. Gaps mark intervals without observations.  
_Avoid_ Activity log

**Insight**  
An explanation of an observed condition supported by measurements and their duration. An insight can identify applications worth investigating without claiming they caused the condition.  
_Avoid_ Root cause, prediction

**Candidate application**  
An application whose measured activity makes it worth inspecting during a pressure event. A candidate may be affected by the same contention it appears to contribute to.  
_Avoid_ Culprit, offending application

### Applications and attribution

**Process**  
One running instance of a program, from start to exit. A later process that reuses its numeric identifier has a different identity.  
_Avoid_ Application, window

**Application**  
A program the user recognises as a unit of work. One application can have several independent instances, helper processes or windows.  
_Avoid_ Process

**Application group**  
The set of processes attributed to one running application instance for resource accounting. Two instances with the same display name can belong to different groups.  
_Avoid_ Process group, window group

**Unassigned process**  
A process without enough evidence to associate it with an application group. A process can lack a visible window and still belong to a known group.  
_Avoid_ Orphan process, background application

**Workspace**  
A desktop location that contains windows. An application can be present on several workspaces through its windows.  
_Avoid_ Monitor, screen

**Workspace attribution**  
The association of measured activity with the workspace or workspaces of an application's windows. A window's location alone does not establish its individual resource consumption.  
_Avoid_ Window ownership

**Shared usage**  
Resource usage associated with multiple workspaces that cannot be reliably divided between them. A shared group's full usage can appear under multiple filters while contributing only once to the overall total.  
_Avoid_ Per-workspace usage, shared memory

### Inspection and action

**Inspection**  
A view of a selected subject's measurements and associations at a particular moment. The subject may change or disappear while the user examines that evidence.  
_Avoid_ Live selection

**Focus target**  
One specific application window the user intends to bring forward. An application group can have zero, one or several focus targets.  
_Avoid_ Target process, target workspace

**Verified focus**  
Confirmation that the chosen focus target became the active window. Arriving on the intended workspace alone does not establish success.  
_Avoid_ Workspace switch, focus request
