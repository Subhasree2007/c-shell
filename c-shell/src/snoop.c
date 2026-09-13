#include "snoop.h"
#include "resolve.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <sys/syscall.h>
#include <time.h>
#include <errno.h>
#include <stdbool.h>

typedef struct {
    long syscall_num;
    char name[64];
    int count;
    double total_time;
    int first_seen_order;
} SyscallStat;

#define MAX_TRACKED_SYSCALLS 512

static const char *get_x86_64_syscall_name(long num) {
    switch (num) {
        case 0: return "read";
        case 1: return "write";
        case 2: return "open";
        case 3: return "close";
        case 4: return "stat";
        case 5: return "fstat";
        case 6: return "lstat";
        case 7: return "poll";
        case 8: return "lseek";
        case 9: return "mmap";
        case 10: return "mprotect";
        case 11: return "munmap";
        case 12: return "brk";
        case 13: return "rt_sigaction";
        case 14: return "rt_sigprocmask";
        case 15: return "rt_sigreturn";
        case 16: return "ioctl";
        case 17: return "pread64";
        case 21: return "access";
        case 22: return "pipe";
        case 32: return "dup";
        case 33: return "dup2";
        case 35: return "nanosleep";
        case 39: return "getpid";
        case 56: return "clone";
        case 57: return "fork";
        case 59: return "execve";
        case 60: return "exit";
        case 61: return "wait4";
        case 62: return "kill";
        case 72: return "fcntl";
        case 79: return "getcwd";
        case 80: return "chdir";
        case 89: return "readlink";
        case 158: return "arch_prctl";
        case 218: return "set_tid_address";
        case 230: return "clock_nanosleep";
        case 231: return "exit_group";
        case 257: return "openat";
        case 262: return "newfstatat";
        case 273: return "set_robust_list";
        case 302: return "prlimit64";
        case 318: return "getrandom";
        case 334: return "rseq";
        default: return NULL;
    }
}

static SyscallStat stats[MAX_TRACKED_SYSCALLS];
static int stats_count = 0;
static int global_order = 0;

static SyscallStat *get_or_create_stat(long num) {
    for (int i = 0; i < stats_count; i++) {
        if (stats[i].syscall_num == num) return &stats[i];
    }
    if (stats_count >= MAX_TRACKED_SYSCALLS) return NULL;

    SyscallStat *entry = &stats[stats_count++];
    entry->syscall_num = num;
    entry->count = 0;
    entry->total_time = 0.0;
    entry->first_seen_order = global_order++;

    const char *n = get_x86_64_syscall_name(num);
    if (n) {
        strncpy(entry->name, n, sizeof(entry->name) - 1);
        entry->name[sizeof(entry->name) - 1] = '\0';
    } else {
        snprintf(entry->name, sizeof(entry->name), "syscall_%ld", num);
    }
    return entry;
}

static int compare_stats(const void *a, const void *b) {
    const SyscallStat *sa = (const SyscallStat *)a;
    const SyscallStat *sb = (const SyscallStat *)b;

    if (sb->count != sa->count) {
        return sb->count - sa->count; // Descending by call count
    }
    return sa->first_seen_order - sb->first_seen_order; // Tie-break by first seen order
}

int execute_snoop(int argc, char **argv) {
    if (argc < 2) {
        printf("snoop: invalid syntax\n");
        return -1;
    }

    pid_t target_pid = -1;
    bool attached = false;

    if (strcmp(argv[1], "-p") == 0) {
        if (argc != 3) {
            printf("snoop: invalid syntax\n");
            return -1;
        }
        target_pid = (pid_t)atoi(argv[2]);
        if (target_pid <= 0) {
            printf("snoop: no such process\n");
            return -1;
        }

        if (ptrace(PTRACE_ATTACH, target_pid, NULL, NULL) < 0) {
            printf("snoop: no such process\n");
            return -1;
        }
        attached = true;
    } else {
        char *exec_path = resolve_executable_path(argv[1]);
        if (!exec_path) {
            printf("snoop: command not found\n");
            return -1;
        }

        target_pid = fork();
        if (target_pid < 0) {
            perror("snoop: fork failed");
            return -1;
        }

        if (target_pid == 0) {
            ptrace(PTRACE_TRACEME, 0, NULL, NULL);
            raise(SIGSTOP);

            char **sub_argv = &argv[1];
            execv(exec_path, sub_argv);
            exit(127);
        }
    }

    stats_count = 0;
    global_order = 0;

    int status;
    waitpid(target_pid, &status, 0);

    ptrace(PTRACE_SETOPTIONS, target_pid, 0, PTRACE_O_TRACESYSGOOD);

    bool in_syscall = false;
    long current_syscall = -1;
    struct timespec start_ts = {0, 0};

    while (1) {
        if (ptrace(PTRACE_SYSCALL, target_pid, 0, 0) < 0) break;

        if (waitpid(target_pid, &status, 0) < 0) break;

        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            break;
        }

        if (WIFSTOPPED(status) && (WSTOPSIG(status) & 0x80)) {
            struct user_regs_struct regs;
            if (ptrace(PTRACE_GETREGS, target_pid, 0, &regs) < 0) break;

            if (!in_syscall) {
                current_syscall = (long)regs.orig_rax;
                clock_gettime(CLOCK_MONOTONIC, &start_ts);
                in_syscall = true;
            } else {
                struct timespec end_ts;
                clock_gettime(CLOCK_MONOTONIC, &end_ts);
                double elapsed = (double)(end_ts.tv_sec - start_ts.tv_sec) +
                                 (double)(end_ts.tv_nsec - start_ts.tv_nsec) / 1e9;

                SyscallStat *entry = get_or_create_stat(current_syscall);
                if (entry) {
                    entry->count++;
                    entry->total_time += elapsed;
                }
                in_syscall = false;
            }
        }
    }

    if (attached) {
        ptrace(PTRACE_DETACH, target_pid, NULL, NULL);
    }

    qsort(stats, stats_count, sizeof(SyscallStat), compare_stats);

    printf("%-12s %-7s %s\n", "syscall", "calls", "time");
    for (int i = 0; i < stats_count; i++) {
        printf("%-12s %-7d %.3fs\n", stats[i].name, stats[i].count, stats[i].total_time);
    }
    fflush(stdout);

    return 0;
}