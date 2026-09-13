#include "resume.h"
#include "jobs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <stdbool.h>
#include <time.h>

int execute_resume(int argc, char **argv) {
    bool is_bg = false;
    int job_id = -1;
    int timeout_sec = -1;

    // Parse arguments: resume [%job_id | job_id] [fg|bg] [--timeout sec]
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "fg") == 0) {
            is_bg = false;
        } else if (strcmp(argv[i], "bg") == 0) {
            is_bg = true;
        } else if (strcmp(argv[i], "--timeout") == 0) {
            if (i + 1 < argc) {
                timeout_sec = atoi(argv[++i]);
            }
        } else if (argv[i][0] == '%') {
            int val = atoi(argv[i] + 1);
            if (val > 0) job_id = val;
        } else {
            int val = atoi(argv[i]);
            if (val > 0) job_id = val;
        }
    }

    Job *target_job = NULL;
    if (job_id > 0) {
        target_job = get_job_by_id(job_id);
    } else {
        target_job = get_most_recent_job();
    }

    if (!target_job || target_job->state == JOB_DONE) {
        printf("cshell: no such job\n");
        return -1;
    }

    // Wake up process group
    if (kill(-target_job->pgid, SIGCONT) < 0) {
        perror("cshell: resume failed to send SIGCONT");
        return -1;
    }

    for (int i = 0; i < target_job->proc_count; i++) {
        if (target_job->procs[i].state == JOB_STOPPED) {
            target_job->procs[i].state = JOB_RUNNING;
        }
    }
    target_job->state = JOB_RUNNING;

    // Background resumption output
    if (is_bg) {
        printf("[%d] + Running    %s\n", target_job->job_id, target_job->procs[0].name);
        fflush(stdout);
        return 0;
    }

    // Foreground resumption: print command name per manual trace
    printf("%s\n", target_job->procs[0].name);
    fflush(stdout);

    // Hand terminal to target process group
    tcsetpgrp(STDIN_FILENO, target_job->pgid);

    bool stopped = false;
    bool signaled = false;

    if (timeout_sec > 0) {
        time_t start_time = time(NULL);
        bool all_done = false;

        while (difftime(time(NULL), start_time) < timeout_sec) {
            all_done = true;
            for (int i = 0; i < target_job->proc_count; i++) {
                if (target_job->procs[i].state == JOB_DONE) continue;

                int status;
                pid_t res = waitpid(target_job->procs[i].pid, &status, WNOHANG | WUNTRACED);
                if (res > 0) {
                    if (WIFSTOPPED(status)) {
                        stopped = true;
                        target_job->procs[i].state = JOB_STOPPED;
                    } else if (WIFSIGNALED(status)) {
                        signaled = true;
                        target_job->procs[i].state = JOB_DONE;
                    } else if (WIFEXITED(status)) {
                        target_job->procs[i].state = JOB_DONE;
                    }
                } else if (res == 0) {
                    all_done = false;
                }
            }

            if (stopped || all_done) break;

            struct timespec ts = {.tv_sec = 0, .tv_nsec = 20000000L}; // 20ms
            nanosleep(&ts, NULL);
        }

        // Handle timeout
        if (!all_done && !stopped) {
            kill(-target_job->pgid, SIGKILL);
            for (int i = 0; i < target_job->proc_count; i++) {
                int status;
                waitpid(target_job->procs[i].pid, &status, 0);
                target_job->procs[i].state = JOB_DONE;
            }
            target_job->state = JOB_DONE;
            tcsetpgrp(STDIN_FILENO, shell_pgid);
            printf("resume: job timed out\n");
            fflush(stdout);
            return 0;
        }
    } else {
        for (int i = 0; i < target_job->proc_count; i++) {
            if (target_job->procs[i].state == JOB_DONE) continue;

            int status;
            waitpid(target_job->procs[i].pid, &status, WUNTRACED);
            if (WIFSTOPPED(status)) {
                stopped = true;
                target_job->procs[i].state = JOB_STOPPED;
            } else if (WIFSIGNALED(status)) {
                signaled = true;
                target_job->procs[i].state = JOB_DONE;
            } else if (WIFEXITED(status)) {
                target_job->procs[i].state = JOB_DONE;
            }
        }
    }

    // Reclaim terminal control back to shell
    tcsetpgrp(STDIN_FILENO, shell_pgid);

    if (signaled) {
        printf("\n");
        fflush(stdout);
    }

    if (stopped) {
        target_job->state = JOB_STOPPED;
        printf("\n[%d] + Stopped    %s\n", target_job->job_id, target_job->procs[0].name);
        fflush(stdout);
    } else {
        bool any_alive = false;
        for (int i = 0; i < target_job->proc_count; i++) {
            if (target_job->procs[i].state != JOB_DONE) {
                any_alive = true;
                break;
            }
        }
        if (!any_alive) {
            target_job->state = JOB_DONE;
        }
    }

    return 0;
}
