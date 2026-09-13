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
    pid_t pid;
    char name[64];
    JobState state;
} ProcessInfo;

typedef struct {
    int job_id;
    pid_t pgid;
    ProcessInfo procs[16];
    int proc_count;
    char full_cmd[256];
    JobState state;
} Job;

extern pid_t shell_pgid;

void init_jobs(void);
void init_signals_and_terminal(void);
int add_job_with_procs(pid_t pgid, const ProcessInfo *procs, int count, const char *full_cmd, JobState state);
void print_completed_jobs(void);
void handle_sigchld(int sig);
int execute_activities(int argc, char **argv);

Job *get_job_by_pgid(pid_t pgid);
Job *get_job_by_id(int job_id);
Job *get_most_recent_job(void);

#endif