#include "execute.h"
#include "resolve.h"
#include "redirect.h"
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
#include <sys/wait.h>

int execute_simple_command(int argc, char **argv) {
    if (argc == 0 || !argv || !argv[0]) return 0;

    if (strcmp(argv[0], "hop") == 0) return execute_hop(argc, argv);
    if (strcmp(argv[0], "reveal") == 0) return execute_reveal(argc, argv);
    if (strcmp(argv[0], "peek") == 0) return execute_peek(argc, argv);
    if (strcmp(argv[0], "locate") == 0) return execute_locate(argc, argv);
    if (strcmp(argv[0], "activities") == 0) return execute_activities_cmd(argc, argv);
    if (strcmp(argv[0], "resume") == 0) return execute_resume(argc, argv);
    if (strcmp(argv[0], "ping") == 0) return execute_ping(argc, argv);
    if (strcmp(argv[0], "spy") == 0) return execute_spy(argc, argv);
    if (strcmp(argv[0], "snoop") == 0) return execute_snoop(argc, argv);

    char *exec_path = resolve_executable_path(argv[0]);
    if (!exec_path) {
        const char *display_name = argv[0][0] == '%' ? argv[0] + 1 : argv[0];
        printf("cshell: command not found (%s)\n", display_name);
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("cshell: fork failed");
        free(exec_path);
        return -1;
    }

    if (pid == 0) {
        execv(exec_path, argv);
        perror("cshell: execv failed");
        exit(127);
    }

    int status;
    waitpid(pid, &status, 0);
    free(exec_path);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int execute_command_with_redirection(const TokenList *tokens, size_t start, size_t end) {
    ParsedCommand cmd;
    parse_redirections(tokens, start, end, &cmd);

    if (cmd.argc == 0) {
        free_parsed_command(&cmd);
        return 0;
    }

    if (cmd.in_count == 0 && cmd.out_count == 0) {
        int ret = execute_simple_command(cmd.argc, cmd.argv);
        free_parsed_command(&cmd);
        return ret;
    }

    int in_stream_fd = -1;
    if (cmd.in_count > 0) {
        in_stream_fd = setup_input_stream(cmd.in_files, cmd.in_count);
        if (in_stream_fd == -2) {
            free_parsed_command(&cmd);
            return -1;
        }
    }

    int out_fds[cmd.out_count > 0 ? cmd.out_count : 1];
    if (cmd.out_count > 0) {
        if (create_output_files(cmd.out_files, cmd.out_count, out_fds) < 0) {
            if (in_stream_fd != -1) close(in_stream_fd);
            free_parsed_command(&cmd);
            return -1;
        }
    }

    int out_pipe[2] = {-1, -1};
    if (cmd.out_count > 0 && pipe(out_pipe) < 0) {
        perror("cshell: pipe failed");
        if (in_stream_fd != -1) close(in_stream_fd);
        for (int i = 0; i < cmd.out_count; i++) close(out_fds[i]);
        free_parsed_command(&cmd);
        return -1;
    }

    bool is_builtin = (strcmp(cmd.argv[0], "hop") == 0 ||
                       strcmp(cmd.argv[0], "reveal") == 0 ||
                       strcmp(cmd.argv[0], "peek") == 0 ||
                       strcmp(cmd.argv[0], "locate") == 0);

    char *exec_path = NULL;
    if (!is_builtin) {
        exec_path = resolve_executable_path(cmd.argv[0]);
        if (!exec_path) {
            const char *display_name = cmd.argv[0][0] == '%' ? cmd.argv[0] + 1 : cmd.argv[0];
            printf("cshell: command not found (%s)\n", display_name);
            if (in_stream_fd != -1) close(in_stream_fd);
            if (out_pipe[0] != -1) { close(out_pipe[0]); close(out_pipe[1]); }
            for (int i = 0; i < cmd.out_count; i++) close(out_fds[i]);
            free_parsed_command(&cmd);
            return -1;
        }
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("cshell: fork failed");
        if (exec_path) free(exec_path);
        if (in_stream_fd != -1) close(in_stream_fd);
        if (out_pipe[0] != -1) { close(out_pipe[0]); close(out_pipe[1]); }
        for (int i = 0; i < cmd.out_count; i++) close(out_fds[i]);
        free_parsed_command(&cmd);
        return -1;
    }

    if (pid == 0) {
        if (in_stream_fd != -1) {
            dup2(in_stream_fd, STDIN_FILENO);
            close(in_stream_fd);
        }
        if (out_pipe[1] != -1) {
            close(out_pipe[0]);
            dup2(out_pipe[1], STDOUT_FILENO);
            close(out_pipe[1]);
        }

        if (is_builtin) {
            int ret = 0;
            if (strcmp(cmd.argv[0], "hop") == 0) ret = execute_hop(cmd.argc, cmd.argv);
            else if (strcmp(cmd.argv[0], "reveal") == 0) ret = execute_reveal(cmd.argc, cmd.argv);
            else if (strcmp(cmd.argv[0], "peek") == 0) ret = execute_peek(cmd.argc, cmd.argv);
            else if (strcmp(cmd.argv[0], "locate") == 0) ret = execute_locate(cmd.argc, cmd.argv);
            exit(ret);
        } else {
            execv(exec_path, cmd.argv);
            perror("cshell: execv failed");
            exit(127);
        }
    }

    if (exec_path) free(exec_path);
    if (in_stream_fd != -1) close(in_stream_fd);

    if (cmd.out_count > 0) {
        close(out_pipe[1]);
        distribute_output_stream(out_pipe[0], out_fds, cmd.out_count);
        close(out_pipe[0]);
        for (int i = 0; i < cmd.out_count; i++) close(out_fds[i]);
    }

    int status;
    waitpid(pid, &status, 0);
    free_parsed_command(&cmd);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
