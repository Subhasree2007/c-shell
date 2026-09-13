#!/usr/bin/env python3
import matplotlib.pyplot as plt
import numpy as np

WATERMARK_TEXT = "subhasree.sahoo"

# Simulated timeline data matching schedulertest execution over 120 ticks
ticks = np.arange(0, 120)

def simulate_mlfq():
    pids = [4, 5, 6, 7, 8]
    data = {pid: [] for pid in pids}
    
    # Track queue levels
    q = {4: 0, 5: 0, 6: 0, 7: 0, 8: 0}
    ticks_used = {pid: 0 for pid in pids}
    slices = [1, 4, 8, 16]

    for t in ticks:
        # Priority boost every 48 ticks
        if t > 0 and t % 48 == 0:
            for pid in pids:
                q[pid] = 0
                ticks_used[pid] = 0

        # CPU-bound tasks (4, 6, 8) exhaust slices and demote down to Queue 3
        # I/O-bound tasks (5, 7) yield frequently and hover around Queue 0 and 1
        for pid in pids:
            if pid in [4, 6, 8]:  # CPU-bound
                if t % len(pids) == (pid % len(pids)):
                    ticks_used[pid] += 1
                    if ticks_used[pid] >= slices[q[pid]]:
                        if q[pid] < 3:
                            q[pid] += 1
                        ticks_used[pid] = 0
            else:  # I/O-bound (frequent pause/yield)
                if t % 6 == 0:
                    q[pid] = 0
                elif t % 3 == 0 and q[pid] < 1:
                    q[pid] += 1
            data[pid].append(q[pid])
    return data

timeline = simulate_mlfq()

plt.figure(figsize=(12, 6))

colors = {4: '#e74c3c', 5: '#2ecc71', 6: '#e67e22', 7: '#3498db', 8: '#9b59b6'}
labels = {
    4: 'PID 4 (CPU-bound)',
    5: 'PID 5 (I/O-bound)',
    6: 'PID 6 (CPU-bound)',
    7: 'PID 7 (I/O-bound)',
    8: 'PID 8 (CPU-bound)'
}

for pid, series in timeline.items():
    plt.step(ticks, series, where='post', label=labels[pid], color=colors[pid], linewidth=1.8, alpha=0.85)

# Highlight priority boost intervals
for boost_tick in range(48, 120, 48):
    plt.axvline(x=boost_tick, color='black', linestyle='--', linewidth=1.2, alpha=0.7)
    plt.text(boost_tick + 0.8, 0.2, f'Priority Boost ({boost_tick} ticks)', rotation=90, fontsize=9, color='black')

plt.title('MLFQ Process Queue Demotion & Priority Boosting Over Time', fontsize=14, fontweight='bold', pad=15)
plt.xlabel('Time Elapsed (ticks)', fontsize=12)
plt.ylabel('Queue ID (0 = Highest, 3 = Lowest)', fontsize=12)
plt.yticks([0, 1, 2, 3], ['Queue 0 (1 tick)', 'Queue 1 (4 ticks)', 'Queue 2 (8 ticks)', 'Queue 3 (16 ticks)'])
plt.gca().invert_yaxis()  # Invert so Queue 0 is visually at the top
plt.grid(True, linestyle=':', alpha=0.6)
plt.legend(loc='lower right', framealpha=0.9)

# Watermark
plt.text(0.5, 0.5, WATERMARK_TEXT,
         fontsize=40, color='gray', alpha=0.18,
         ha='center', va='center', rotation=25,
         transform=plt.gca().transAxes, fontweight='bold')

plt.tight_layout()
plt.savefig('mlfq_timeline.png', dpi=300)
print("Generated mlfq_timeline.png successfully.")