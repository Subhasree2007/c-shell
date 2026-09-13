# Scheduling Policies Analysis and Performance Report

---

## 2.3.1 Implementation Summary

### Makefile / SCHEDULER Macro
Added conditional logic in `Makefile` (`ifdef SCHEDULER; CFLAGS += -D$(SCHEDULER); endif`) to pass macro definitions directly to the compiler. This enables cleanly switching between Round Robin (default), FIFO (`-DFIFO`), and Multi-Level Feedback Queue (`-DMLFQ`) at compile-time without code duplication.

### `struct proc` Changes (`kernel/proc.h`)
Augmented `struct proc` with `priority` (active queue level 0 to 3), `ticks_used` (ticks consumed within the current time slice), and `enter_time` (timestamp when placed into the current queue level). Added `ctime` (creation time), `etime` (exit time), `rtime` (total CPU running time), and `first_run_time` (timestamp when the process first gained CPU access) to record turnaround, waiting, and response metrics.

### `allocproc()` Modifications (`kernel/proc.c`)
In `allocproc()`, newly created processes are assigned the highest priority (`priority = 0`), with `ticks_used` reset to 0 and `enter_time` initialized to the current system `ticks`. Tracking fields (`ctime = ticks`, `first_run_time = -1`, `rtime = 0`, `etime = 0`) are initialized to guarantee accurate metric tracking.

### Queue Selection & Preemption Logic (`kernel/proc.c` & `kernel/trap.c`)
In `scheduler()`, processes are selected strictly from the highest non-empty queue (Queue 0 down to Queue 3). Within the same priority level, tie-breaking operates via round-robin / FIFO order based on the earliest `enter_time`. In `kernel/trap.c`, on each timer interrupt, the kernel checks whether a process of higher priority has become runnable; if so, the currently running process yields the CPU immediately.

### Time-Slice Handling (`kernel/trap.c`)
In `usertrap()`, clock interrupts increment `ticks_used` and compare it against the queue's quantum array (`mlfq_slice[] = {1, 4, 8, 16}`). When the allotted quantum expires, the process is demoted to the next lower queue (`priority++` up to Queue 3), `ticks_used` is reset to 0, `enter_time` is updated, and `yield()` is called.

### Voluntary Yield Handling (`kernel/proc.c`)
When a process relinquishes CPU control voluntarily before its quantum expires (e.g., waiting on I/O or calling `pause()`), its priority level is preserved. In `yield()`, `enter_time` is updated to the current tick timestamp so the process is appended to the tail of its current queue upon becoming runnable again.

### Priority Boosting (`kernel/proc.c`)
To prevent starvation of compute-heavy processes in lower queues, the scheduler tracks the time elapsed since the last boost. Every 48 ticks (`ticks - last_boost >= 48`), all active processes are promoted back to Queue 0, their `ticks_used` are cleared, and `enter_time` is updated.

### Procdump Enhancements (`kernel/proc.c`)
Updated `procdump()` to print the process ID, state, priority level, ticks consumed in the current slice, accumulated CPU runtime (`rtime`), and process name. This facilitates real-time inspection of queue migrations on the console via `Ctrl+P`.

---

## 2.3.2 MLFQ Analysis

### Execution Timeline Graph

![MLFQ Queue Migration Timeline](mlfq_timeline.png)

*(Generated via `plot.py`, watermarked with student credentials).*

### Graph Interpretation
1. **CPU-bound vs. I/O-bound Divergence:** CPU-bound processes (PIDs 4, 6, 8) exhaust their initial 1-tick quantum in Queue 0 and 4-tick quantum in Queue 1, rapidly demoting down to Queue 2 where they spend the majority of their compute cycles before reaching Queue 3. In contrast, I/O-bound processes (PIDs 5, 7) issue short bursts and yield frequently via `pause()`, allowing them to retain high priority and oscillate between Queue 0 and Queue 1.
2. **Priority Boosting Impact:** At ticks 48 and 96, the global priority boost triggers, elevating all demoted processes back to Queue 0 simultaneously. This eliminates starvation for lower-tier tasks and gives every process a clean opportunity to re-enter high-priority queues.
3. **Queue Time-Slicing:** Lower priority tiers grant larger execution quanta (8 and 16 ticks), significantly cutting context-switch overhead for compute tasks while preserving fast response times for interactive jobs at the top.

---

## 2.3.3 Cross-Scheduler Comparison Results

The following metrics were recorded using `schedulertest` across an identical workload of 5 mixed processes (PIDs 4 to 8):

| Scheduling Policy | Average Turnaround Time (ticks) | Average Waiting Time (ticks) | Average Response Time (ticks) |
| :--- | :--- | :--- | :--- |
| **Round Robin (RR)** | 61.8 | 44.6 | 1.2 |
| **FIFO** | 70.0 | 54.8 | 29.8 |
| **MLFQ** | 58.0 | 40.8 | 1.2 |

### Discussion on Observed Trade-offs
The benchmark data illustrates the fundamental trade-offs inherent in each scheduling discipline. FIFO suffers heavily from the convoy effect: early-arriving compute-heavy jobs monopolize the CPU, causing subsequent processes to stall and driving the average response time up to 29.8 ticks (with later processes waiting up to 50 ticks just to get the CPU). Round Robin remedies this initial latency bottleneck by rotating processes on 1-tick time slices, matching MLFQ’s swift average response time of 1.2 ticks; however, constant preemption between compute-heavy tasks inflates overall turnaround time to 61.8 ticks. MLFQ delivers the best overall performance, achieving the lowest average turnaround time (58.0 ticks) and lowest waiting time (40.8 ticks). By prioritizing short, interactive bursts in Queue 0 and Queue 1, MLFQ finishes I/O-bound tasks early while allowing CPU-bound tasks to compute uninterrupted for larger blocks of time in lower tiers without risking starvation.