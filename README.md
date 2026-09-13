To run:

c-shell:
make all
./shell.out

xv6 schedulers:
Round Robin:
cd xv6
make clean && make qemu
FIFO:
cd xv6
make clean && make qemu SCHEDULER=FIFO
MLFQ:
cd xv6
make clean && make qemu SCHEDULER=MLFQ

Inside the xv6 Environment:
schedulertest

Generating MLFQ Timeline Plot:
cd xv6
python3 plot.py


Directory structure:
mini-project1/
├── c-shell/
│   ├── include/
│   ├── src/
│   └── Makefile
├── xv6/ 
│   ├── kernel/
│   ├── user/
|   |── mkfs/
│   ├── Makefile
│   ├── data.txt
│   ├── mlfq_timeline.png
│   └── report.md
├── AI-usage.pdf
└── README.md

Design Choices:
Build-Time Choice: You choose the scheduler when compiling using make, avoiding any extra slowdown while the system runs.

4 Priority Lanes: New and quick tasks get fast in Lane 0 (1 tick)

Line Cutting: If an important task in a higher lane is ready, it immediately pauses whatever lower-priority task is currently running.

Fair Turns: Tasks waiting in the same lane take turns fairly based on who arrived first.

Periodic Reset: Every 48 ticks, every active task gets pushed back to the top lane so heavy tasks never get completely forgotten.


AI chats:
https://chatgpt.com/share/6a8d9619-7b54-83ee-ba15-68f269b2e053
https://drive.google.com/file/d/1zFejB0IngJL6TDyQXRl9UJzPWLod7jee/view?usp=drive_link
