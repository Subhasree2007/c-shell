#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NUM_PROCS 5

static void cpu_bound_work(int iterations) {
  volatile int x = 0;
  for (volatile int i = 0; i < iterations * 20000000; i++) {
    x += 1;
  }
}

int main(int argc, char *argv[]) {
  printf("Starting schedulertest with %d processes...\n", NUM_PROCS);

  for (int i = 0; i < NUM_PROCS; i++) {
    int pid = fork();
    if (pid < 0) {
      printf("fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      if (i % 2 == 0) {
        // CPU-bound
        for (int k = 0; k < 10; k++) {
          cpu_bound_work(4);
        }
      } else {
        // I/O-bound (interleaved pause)
        for (int k = 0; k < 10; k++) {
          cpu_bound_work(1);
          pause(3);
        }
      }
      exit(0);
    }
  }

  for (int i = 0; i < NUM_PROCS; i++) {
    wait(0);
  }

  printf("schedulertest completed successfully.\n");
  exit(0);
}
