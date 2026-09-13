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

int add_job_with_procs(pid_t pgid, const ProcessInfo *procs, int count, const char *full_cmd, JobState state) {
    if (job_count >= MAX_JOBS) return -1;

    int assigned_id = next_job_id++;
    jobs[job_count].job_id = assigned_id;
    jobs[job_count].pgid = pgid;
    jobs[job_count].proc_count = count;
    for (int i = 0; i < count; i++) {
        jobs[job_count].procs[i] = procs[i];
    }
    strncpy(jobs[job_count].full_cmd, full_cmd, sizeof(jobs[job_count].full_cmd) - 1);
    jobs[job_count].full_cmd[sizeof(jobs[job_count].full_cmd) - 1] = '\0';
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
                for (int k = 0; k < jobs[j].proc_count; k++) {
                    if (jobs[j].procs[k].pid == pid) {
                        jobs[j].procs[k].state = JOB_DONE;
                    }
                }

                // Check if lead pid terminated
                if (jobs[j].procs[0].pid == pid && jobs[j].state != JOB_DONE) {
                    jobs[j].state = JOB_DONE;
                    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                        printf("%s with pid %d exited normally.\n", jobs[j].procs[0].name, pid);
                    } else {
                        printf("%s with pid %d exited abnormally.\n", jobs[j].procs[0].name, pid);
                    }
                    fflush(stdout);
                }
            }
            terminated[i].reported = true;
        }
    }
}

int execute_activities(int argc, char **argv) {
    (void)argc;
    (void)argv;

    // Prune status across all tracked processes
    for (int i = 0; i < job_count; i++) {
        bool all_done = true;
        for (int k = 0; k < jobs[i].proc_count; k++) {
            int status;
            pid_t res = waitpid(jobs[i].procs[k].pid, &status, WNOHANG | WUNTRACED | WCONTINUED);
            if (res > 0) {
                if (WIFEXITED(status) || WIFSIGNALED(status)) {
                    jobs[i].procs[k].state = JOB_DONE;
                } else if (WIFSTOPPED(status)) {
                    jobs[i].procs[k].state = JOB_STOPPED;
                } else if (WIFCONTINUED(status)) {
                    jobs[i].procs[k].state = JOB_RUNNING;
                }
            }
            if (jobs[i].procs[k].state != JOB_DONE) {
                all_done = false;
            }
        }
        if (all_done) {
            jobs[i].state = JOB_DONE;
        }
    }

    // Print active groups
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].state == JOB_DONE) continue;

        printf("[%d] pgid %d\n", jobs[i].job_id, jobs[i].pgid);
        for (int k = 0; k < jobs[i].proc_count; k++) {
            if (jobs[i].procs[k].state == JOB_DONE) continue;

            const char *state_str = (jobs[i].procs[k].state == JOB_STOPPED) ? "Stopped" : "Running";
            printf("  %d %s   %s\n", jobs[i].procs[k].pid, jobs[i].procs[k].name, state_str);
        }
    }
    fflush(stdout);
    return 0;
}