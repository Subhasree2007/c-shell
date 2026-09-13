#include "ping.h"
#include "jobs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <ctype.h>
#include <stdbool.h>

static bool is_valid_positive_number(const char *str) {
    if (!str || *str == '\0') return false;
    for (int i = 0; str[i] != '\0'; i++) {
        if (!isdigit((unsigned char)str[i])) return false;
    }
    return true;
}

int execute_ping(int argc, char **argv) {
    if (argc != 3) {
        printf("ping: invalid syntax\n");
        return -1;
    }

    // 1. Validate signal number (must be non-negative integer digits only)
    if (!is_valid_positive_number(argv[2])) {
        printf("ping: invalid syntax\n");
        return -1;
    }

    int raw_sig = atoi(argv[2]);
    int sig = raw_sig % 32;

    // 2. Target specified via %job_number
    if (argv[1][0] == '%') {
        if (!is_valid_positive_number(argv[1] + 1)) {
            printf("ping: invalid syntax\n");
            return -1;
        }

        int job_id = atoi(argv[1] + 1);
        Job *job = get_job_by_id(job_id);
        if (!job || job->state == JOB_DONE) {
            printf("ping: no such process found\n");
            return -1;
        }

        // Send to process group
        if (kill(-job->pgid, sig) < 0) {
            printf("ping: no such process found\n");
            return -1;
        }

        printf("Sent signal %d to %%%d\n", raw_sig, job_id);
        fflush(stdout);
        return 0;
    }

    // 3. Target specified via PID
    if (!is_valid_positive_number(argv[1])) {
        printf("ping: invalid syntax\n");
        return -1;
    }

    pid_t target_pid = (pid_t)atoi(argv[1]);
    if (target_pid <= 0) {
        printf("ping: no such process found\n");
        return -1;
    }

    if (kill(target_pid, sig) < 0) {
        printf("ping: no such process found\n");
        return -1;
    }

    printf("Sent signal %d to %d\n", raw_sig, target_pid);
    fflush(stdout);
    return 0;
}