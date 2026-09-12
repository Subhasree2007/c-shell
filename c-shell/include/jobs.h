#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>
#include <stdbool.h>

typedef enum {
    JOB_RUNNING,
    JOB_STOPPED,
    JOB_DONE
} JobState;

typedef struct {
    int job_id;
    pid_t pgid;
    pid_t first_pid;
    char command[256];
    JobState state;
} Job;

void init_jobs(void);
int add_job(pid_t pgid, pid_t first_pid, const char *cmd, JobState state);
void print_completed_jobs(void);
void handle_sigchld(int sig);

#endif
