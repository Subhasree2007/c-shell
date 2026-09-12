#include "jobs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

#define MAX_JOBS 256

typedef struct {
    pid_t pid;
    int status;
    bool reported;
} TerminatedInfo;

static Job jobs[MAX_JOBS];
static int job_count = 0;
static int next_job_id = 1;

static volatile sig_atomic_t term_count = 0;
static TerminatedInfo terminated[MAX_JOBS];

void handle_sigchld(int sig) {
    (void)sig;
    int saved_errno = errno;
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            if (term_count < MAX_JOBS) {
                terminated[term_count].pid = pid;
                terminated[term_count].status = status;
                terminated[term_count].reported = false;
                term_count++;
            }
        }
    }
    errno = saved_errno;
}

void init_jobs(void) {
    struct sigaction sa;
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);
}

int add_job(pid_t pgid, pid_t first_pid, const char *cmd, JobState state) {
    if (job_count >= MAX_JOBS) return -1;

    int assigned_id = next_job_id++;
    jobs[job_count].job_id = assigned_id;
    jobs[job_count].pgid = pgid;
    jobs[job_count].first_pid = first_pid;
    strncpy(jobs[job_count].command, cmd, sizeof(jobs[job_count].command) - 1);
    jobs[job_count].command[sizeof(jobs[job_count].command) - 1] = '\0';
    jobs[job_count].state = state;
    job_count++;

    return assigned_id;
}

void print_completed_jobs(void) {
    for (int i = 0; i < term_count; i++) {
        if (!terminated[i].reported) {
            pid_t pid = terminated[i].pid;
            int status = terminated[i].status;

            for (int j = 0; j < job_count; j++) {
                if (jobs[j].first_pid == pid && jobs[j].state != JOB_DONE) {
                    jobs[j].state = JOB_DONE;
                    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                        printf("%s with pid %d exited normally.\n", jobs[j].command, pid);
                    } else {
                        printf("%s with pid %d exited abnormally.\n", jobs[j].command, pid);
                    }
                    fflush(stdout);
                    break;
                }
            }
            terminated[i].reported = true;
        }
    }
}
