#include "redirect.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

void parse_redirections(const TokenList *tokens, size_t start, size_t end, ParsedCommand *cmd) {
    size_t cap = end - start + 1;
    cmd->argv = malloc(cap * sizeof(char *));
    cmd->in_files = malloc(cap * sizeof(char *));
    cmd->out_files = malloc(cap * sizeof(OutRedirect));
    cmd->argc = 0;
    cmd->in_count = 0;
    cmd->out_count = 0;

    for (size_t i = start; i < end; i++) {
        if (tokens->tokens[i].type == TOKEN_WORD) {
            cmd->argv[cmd->argc++] = tokens->tokens[i].value;
        } else if (tokens->tokens[i].type == TOKEN_LT) {
            i++;
            if (i < end) cmd->in_files[cmd->in_count++] = tokens->tokens[i].value;
        } else if (tokens->tokens[i].type == TOKEN_GT) {
            i++;
            if (i < end) {
                cmd->out_files[cmd->out_count++] = (OutRedirect){.path = tokens->tokens[i].value, .append = false};
            }
        } else if (tokens->tokens[i].type == TOKEN_GTGT) {
            i++;
            if (i < end) {
                cmd->out_files[cmd->out_count++] = (OutRedirect){.path = tokens->tokens[i].value, .append = true};
            }
        }
    }
    cmd->argv[cmd->argc] = NULL;
}

void free_parsed_command(ParsedCommand *cmd) {
    free(cmd->argv);
    free(cmd->in_files);
    free(cmd->out_files);
}

int setup_input_stream(char **in_files, int in_count) {
    if (in_count == 0) return -1;

    for (int i = 0; i < in_count; i++) {
        int fd = open(in_files[i], O_RDONLY);
        if (fd < 0) {
            printf("cshell: no such file or directory\n");
            return -2;
        }
        close(fd);
    }

    int in_pipe[2];
    if (pipe(in_pipe) < 0) return -2;

    for (int i = 0; i < in_count; i++) {
        int fd = open(in_files[i], O_RDONLY);
        if (fd >= 0) {
            char buf[4096];
            ssize_t n;
            while ((n = read(fd, buf, sizeof(buf))) > 0) {
                ssize_t written = 0;
                while (written < n) {
                    ssize_t w = write(in_pipe[1], buf + written, n - written);
                    if (w <= 0) break;
                    written += w;
                }
            }
            close(fd);
        }
    }
    close(in_pipe[1]);
    return in_pipe[0];
}

int create_output_files(OutRedirect *out_files, int out_count, int *out_fds) {
    for (int i = 0; i < out_count; i++) {
        int flags = O_WRONLY | O_CREAT | (out_files[i].append ? O_APPEND : O_TRUNC);
        out_fds[i] = open(out_files[i].path, flags, 0644);
        if (out_fds[i] < 0) {
            printf("cshell: unable to create file for writing\n");
            for (int j = 0; j < i; j++) close(out_fds[j]);
            return -1;
        }
    }
    return 0;
}

void distribute_output_stream(int read_fd, int *out_fds, int out_count) {
    char buf[4096];
    ssize_t n;
    while ((n = read(read_fd, buf, sizeof(buf))) > 0) {
        for (int i = 0; i < out_count; i++) {
            if (out_fds[i] >= 0) {
                ssize_t written = 0;
                while (written < n) {
                    ssize_t w = write(out_fds[i], buf + written, n - written);
                    if (w <= 0) break;
                    written += w;
                }
            }
        }
    }
}
