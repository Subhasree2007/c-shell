#include "pipe.h"
#include "resolve.h"
#include "redirect.h"
#include "execute.h"
#include "jobs.h"
#include "hop.h"
#include "reveal.h"
#include "peek.h"
#include "locate.h"
#include "activities.h"
#include "resume.h"
#include "ping.h"
#include "spy.h"
#include "snoop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>

typedef struct {
    size_t start;
    size_t end;
} Segment;

static void execute_child_stage(const TokenList *tokens, size_t start, size_t end, int in_fd, int out_fd, pid_t pgid, bool is_bg) {
    if (pgid == 0) pgid = getpid();
    setpgid(0, pgid);

    // Default signal dispositions for child processes
    signal(SIGINT, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
    signal(SIGTTOU, SIG_DFL);
    signal(SIGTTIN, SIG_DFL);


    ParsedCommand cmd;
    parse_redirections(tokens, start, end, &cmd);

    if (cmd.argc == 0) exit(0);

    // 1. Pipe Input
    if (in_fd != -1) {
        dup2(in_fd, STDIN_FILENO);
        close(in_fd);
    }

    // 2. Explicit Input Redirection (<, <<)
    if (cmd.in_count > 0) {
        int stream_in = setup_input_stream(cmd.in_files, cmd.in_count);
        if (stream_in < 0) exit(1);
        dup2(stream_in, STDIN_FILENO);
        close(stream_in);
    }

    // 3. Pipe Output
    if (out_fd != -1) {
        dup2(out_fd, STDOUT_FILENO);
        close(out_fd);
    }

    // 4. Explicit Output Redirection (>, >>)
    if (cmd.out_count > 0) {
        int stream_pipe[2];
        if (pipe(stream_pipe) < 0) exit(1);

        pid_t tee_pid = fork();
        if (tee_pid == 0) {
            dup2(stream_pipe[1], STDOUT_FILENO);
            close(stream_pipe[0]);
            close(stream_pipe[1]);

            // --- BLOCK 1: Built-in execution with output redirection ---
            bool is_builtin = (strcmp(cmd.argv[0], "hop") == 0 ||
                               strcmp(cmd.argv[0], "reveal") == 0 ||
                               strcmp(cmd.argv[0], "peek") == 0 ||
                               strcmp(cmd.argv[0], "locate") == 0 ||
                               strcmp(cmd.argv[0], "activities") == 0 ||
                               strcmp(cmd.argv[0], "resume") == 0 ||
                               strcmp(cmd.argv[0], "ping") == 0 ||
                               strcmp(cmd.argv[0], "spy") == 0 ||
                               strcmp(cmd.argv[0], "snoop") == 0);
            if (is_builtin) {
                int ret = 0;
                if (strcmp(cmd.argv[0], "hop") == 0) ret = execute_hop(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "reveal") == 0) ret = execute_reveal(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "peek") == 0) ret = execute_peek(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "locate") == 0) ret = execute_locate(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "activities") == 0) ret = execute_activities(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "resume") == 0) ret = execute_resume(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "ping") == 0) ret = execute_ping(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "spy") == 0) ret = execute_ping(cmd.argc, cmd.argv);
                else if (strcmp(cmd.argv[0], "snoop") == 0) ret = execute_ping(cmd.argc, cmd.argv);
                exit(ret);
            } else {
                char *exec_path = resolve_executable_path(cmd.argv[0]);
                if (!exec_path) {
                    const char *display_name = cmd.argv[0][0] == '%' ? cmd.argv[0] + 1 : cmd.argv[0];
                    printf("cshell: command not found (%s)\n", display_name);
                    exit(127);
                }
                execv(exec_path, cmd.argv);
                perror("cshell: execv failed");
                exit(127);
            }
        }

        close(stream_pipe[1]);
        int out_fds[cmd.out_count];
        create_output_files(cmd.out_files, cmd.out_count, out_fds);
        distribute_output_stream(stream_pipe[0], out_fds, cmd.out_count);
        close(stream_pipe[0]);
        for (int i = 0; i < cmd.out_count; i++) {
            if (out_fds[i] >= 0) close(out_fds[i]);
        }
        waitpid(tee_pid, NULL, 0);
        exit(0);
    }

    // --- BLOCK 2: Built-in execution without output redirection ---
    bool is_builtin = (strcmp(cmd.argv[0], "hop") == 0 ||
                       strcmp(cmd.argv[0], "reveal") == 0 ||
                       strcmp(cmd.argv[0], "peek") == 0 ||
                       strcmp(cmd.argv[0], "locate") == 0 ||
                       strcmp(cmd.argv[0], "activities") == 0 ||
                       strcmp(cmd.argv[0], "resume") == 0 ||
                       strcmp(cmd.argv[0], "ping") == 0 ||
                       strcmp(cmd.argv[0], "spy") == 0 ||
                       strcmp(cmd.argv[0], "snoop") == 0);
    if (is_builtin) {
        int ret = 0;
        if (strcmp(cmd.argv[0], "hop") == 0) ret = execute_hop(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "reveal") == 0) ret = execute_reveal(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "peek") == 0) ret = execute_peek(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "locate") == 0) ret = execute_locate(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "activities") == 0) ret = execute_activities(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "resume") == 0) ret = execute_resume(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "ping") == 0) ret = execute_ping(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "spy") == 0) ret = execute_ping(cmd.argc, cmd.argv);
        else if (strcmp(cmd.argv[0], "snoop") == 0) ret = execute_ping(cmd.argc, cmd.argv);
        exit(ret);
    }

    char *exec_path = resolve_executable_path(cmd.argv[0]);
    if (!exec_path) {
        const char *display_name = cmd.argv[0][0] == '%' ? cmd.argv[0] + 1 : cmd.argv[0];
        printf("cshell: command not found (%s)\n", display_name);
        exit(127);
    }

    execv(exec_path, cmd.argv);
    perror("cshell: execv failed");
    exit(127);
}

int execute_pipeline(const TokenList *tokens, bool is_background) {
    if (tokens->count == 0) return 0;

    Segment segments[64];
    int num_cmds = 0;
    size_t start = 0;

    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->tokens[i].type == TOKEN_PIPE) {
            segments[num_cmds++] = (Segment){.start = start, .end = i};
            start = i + 1;
        }
    }
    segments[num_cmds++] = (Segment){.start = start, .end = tokens->count};

    // Shell builtins without redirection run directly in parent shell
    if (num_cmds == 1 && !is_background) {
        ParsedCommand single_cmd;
        parse_redirections(tokens, segments[0].start, segments[0].end, &single_cmd);
        if (single_cmd.argc > 0) {
            bool is_builtin = (strcmp(single_cmd.argv[0], "hop") == 0 ||
                               strcmp(single_cmd.argv[0], "reveal") == 0 ||
                               strcmp(single_cmd.argv[0], "peek") == 0 ||
                               strcmp(single_cmd.argv[0], "locate") == 0 ||
                               strcmp(single_cmd.argv[0], "activities") == 0 ||
                               strcmp(single_cmd.argv[0], "resume") == 0 ||
                               strcmp(single_cmd.argv[0], "ping") == 0 ||
                               strcmp(single_cmd.argv[0], "spy") == 0 ||
                               strcmp(single_cmd.argv[0], "snoop") == 0);
            if (is_builtin && single_cmd.in_count == 0 && single_cmd.out_count == 0) {
                int ret = execute_simple_command(single_cmd.argc, single_cmd.argv);
                free_parsed_command(&single_cmd);
                return ret;
            }
        }
        free_parsed_command(&single_cmd);
    }

    int pipes[num_cmds > 1 ? num_cmds - 1 : 1][2];
    for (int i = 0; i < num_cmds - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("cshell: pipe failed");
            return -1;
        }
    }

    pid_t pids[num_cmds];
    pid_t pgid = 0;

    for (int i = 0; i < num_cmds; i++) {
        pids[i] = fork();
        if (pids[i] == 0) {
            int in_fd = (i > 0) ? pipes[i - 1][0] : -1;
            int out_fd = (i < num_cmds - 1) ? pipes[i][1] : -1;

            for (int j = 0; j < num_cmds - 1; j++) {
                if (pipes[j][0] != in_fd) close(pipes[j][0]);
                if (pipes[j][1] != out_fd) close(pipes[j][1]);
            }

            execute_child_stage(tokens, segments[i].start, segments[i].end, in_fd, out_fd, pgid, is_background);
        }

        if (i == 0) {
            pgid = pids[0];
        }
        setpgid(pids[i], pgid);
    }

    for (int i = 0; i < num_cmds - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    // Populate process metadata
    ProcessInfo procs[num_cmds];
    for (int i = 0; i < num_cmds; i++) {
        procs[i].pid = pids[i];
        procs[i].state = JOB_RUNNING;
        procs[i].name[0] = '\0';

        // Reconstruct the full command string for this stage (e.g., "sleep 100")
        size_t current_len = 0;
        for (size_t s = segments[i].start; s < segments[i].end; s++) {
            if (tokens->tokens[s].type == TOKEN_WORD) {
                const char *val = tokens->tokens[s].value;
                size_t val_len = strlen(val);

                if (current_len > 0 && current_len + 1 < sizeof(procs[i].name)) {
                    procs[i].name[current_len++] = ' ';
                    procs[i].name[current_len] = '\0';
                }

                if (current_len + val_len < sizeof(procs[i].name)) {
                    strncpy(procs[i].name + current_len, val, sizeof(procs[i].name) - current_len - 1);
                    current_len += val_len;
                    procs[i].name[sizeof(procs[i].name) - 1] = '\0';
                }
            }
        }
    }

    if (is_background) {
        int job_id = add_job_with_procs(pgid, procs, num_cmds, procs[0].name, JOB_RUNNING);
        printf("[%d] %d\n", job_id, pids[0]);
        fflush(stdout);
        return 0;
    }

    // Give foreground terminal access to child group
    tcsetpgrp(STDIN_FILENO, pgid);

    bool stopped = false;
    bool signaled = false;
    for (int i = 0; i < num_cmds; i++) {
        int status;
        waitpid(pids[i], &status, WUNTRACED);
        if (WIFSTOPPED(status)) {
            stopped = true;
            procs[i].state = JOB_STOPPED;
        } else if (WIFSIGNALED(status)) {
            signaled = true;
            procs[i].state = JOB_DONE;
        } else if (WIFEXITED(status)) {
            procs[i].state = JOB_DONE;
        }
    }

    // Reclaim terminal control back to shell
    tcsetpgrp(STDIN_FILENO, shell_pgid);

    if (signaled) {
        printf("\n");
        fflush(stdout);
    }

    if (stopped) {
        int job_id = add_job_with_procs(pgid, procs, num_cmds, procs[0].name, JOB_STOPPED);
        // Format matches: [1] + Stopped    sleep 100
        printf("\n[%d] + Stopped    %s\n", job_id, procs[0].name);
        fflush(stdout);
    }

    return 0;
}