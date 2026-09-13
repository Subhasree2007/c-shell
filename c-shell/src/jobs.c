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

pid_t shell_pgid = 0;

static volatile sig_atomic_t term_count = 0;
static TerminatedInfo terminated[MAX_JOBS];

static void handle_sigint_prompt(int sig) {
    (void)sig;
    const char nl = '\n';
    ssize_t ret = write(STDOUT_FILENO, &nl, 1);
    (void)ret;
}

void handle_sigchld(int sig) {
    (void)sig;
    int saved_errno = errno;
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
        if (WIFSTOPPED(status)) {
            for (int j = 0; j < job_count; j++) {
                for (int k = 0; k < jobs[j].proc_count; k++) {
                    if (jobs[j].procs[k].pid == pid) {
                        jobs[j].procs[k].state = JOB_STOPPED;
                    }
                }
                if (jobs[j].procs[0].pid == pid) {
                    jobs[j].state = JOB_STOPPED;
                }
            }
        } else if (WIFEXITED(status) || WIFSIGNALED(status)) {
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

void init_signals_and_terminal(void) {
    // Catch Ctrl-C to reprint prompt on newline when sitting idle
    struct sigaction sa_int;
    sa_int.sa_handler = handle_sigint_prompt;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;
    sigaction(SIGINT, &sa_int, NULL);

    // Shell ignores Ctrl-Z and terminal output signals
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);

    // Save shell foreground group
    shell_pgid = getpgrp();
    tcsetpgrp(STDIN_FILENO, shell_pgid);

    // Asynchronous SIGCHLD reaper
    struct sigaction sa;
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);
}

void init_jobs(void) {
    init_signals_and_terminal();
}

Job *get_job_by_pgid(pid_t pgid) {
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].pgid == pgid && jobs[i].state != JOB_DONE) {
            return &jobs[i];
        }
    }
    return NULL;
}

Job *get_job_by_id(int job_id) {
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].job_id == job_id && jobs[i].state != JOB_DONE) {
            return &jobs[i];
        }
    }
    return NULL;
}

Job *get_most_recent_job(void) {
    for (int i = job_count - 1; i >= 0; i--) {
        if (jobs[i].state != JOB_DONE) {
            return &jobs[i];
        }
    }
    return NULL;
}

static int next_job_id = 1;

int add_job_with_procs(pid_t pgid, const ProcessInfo *procs, int count, const char *full_cmd, JobState state) {
    // If process group is already tracked (e.g. stopped previously), update it
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].pgid == pgid) {
            jobs[i].state = state;
            for (int k = 0; k < count; k++) {
                jobs[i].procs[k] = procs[k];
            }
            jobs[i].proc_count = count;
            return jobs[i].job_id;
        }
    }

    if (job_count >= MAX_JOBS) return -1;

    int assigned_id = next_job_id++; // Strictly monotonic: 1, 2, 3, 4...
    int idx = job_count++;

    jobs[idx].job_id = assigned_id;
    jobs[idx].pgid = pgid;
    jobs[idx].proc_count = count;
    for (int i = 0; i < count; i++) {
        jobs[idx].procs[i] = procs[i];
    }
    strncpy(jobs[idx].full_cmd, full_cmd, sizeof(jobs[idx].full_cmd) - 1);
    jobs[idx].full_cmd[sizeof(jobs[idx].full_cmd) - 1] = '\0';
    jobs[idx].state = state;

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

                if (jobs[j].procs[0].pid == pid && jobs[j].state != JOB_DONE) {
                    jobs[j].state = JOB_DONE;

                    // Extract base command (first word only)
                    char base_cmd[64];
                    strncpy(base_cmd, jobs[j].procs[0].name, sizeof(base_cmd) - 1);
                    base_cmd[sizeof(base_cmd) - 1] = '\0';
                    char *space = strchr(base_cmd, ' ');
                    if (space) *space = '\0';

                    // Notice: NO trailing period per assignment specs
                    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                        printf("%s with pid %d exited normally\n", base_cmd, pid);
                    } else {
                        printf("%s with pid %d exited abnormally\n", base_cmd, pid);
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