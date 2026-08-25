#include "execute.h"
#include "hop.h"
#include "reveal.h"
#include "peek.h"
#include "locate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

char *resolve_executable_path(const char *cmd_name) {
    if (!cmd_name || cmd_name[0] == '\0') return NULL;

    bool skip_cwd = false;
    const char *lookup_name = cmd_name;

    if (cmd_name[0] == '%') {
        skip_cwd = true;
        lookup_name = cmd_name + 1;
        if (lookup_name[0] == '\0') return NULL;
    }

    // 1. Literal path containing '/'
    if (!skip_cwd && strchr(lookup_name, '/') != NULL) {
        if (access(lookup_name, X_OK) == 0) {
            return strdup(lookup_name);
        }
        return NULL;
    }

    // 2. Check current working directory first (unless '%' was prefixed)
    if (!skip_cwd) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) != NULL) {
            char candidate[PATH_MAX * 2];
            snprintf(candidate, sizeof(candidate), "%s/%s", cwd, lookup_name);
            if (access(candidate, X_OK) == 0) {
                return strdup(candidate);
            }
        }
    }

    // 3. Search PATH
    const char *path_env = getenv("PATH");
    if (path_env) {
        char *path_copy = strdup(path_env);
        if (path_copy) {
            char *dir = strtok(path_copy, ":");
            while (dir != NULL) {
                char candidate[PATH_MAX * 2];
                snprintf(candidate, sizeof(candidate), "%s/%s", dir, lookup_name);
                if (access(candidate, X_OK) == 0) {
                    char *res = strdup(candidate);
                    free(path_copy);
                    return res;
                }
                dir = strtok(NULL, ":");
            }
            free(path_copy);
        }
    }

    return NULL;
}

int execute_simple_command(int argc, char **argv) {
    if (argc == 0 || !argv || !argv[0]) return 0;

    // Check Part B Builtins
    if (strcmp(argv[0], "hop") == 0) {
        return execute_hop(argc, argv);
    } else if (strcmp(argv[0], "reveal") == 0) {
        return execute_reveal(argc, argv);
    } else if (strcmp(argv[0], "peek") == 0) {
        return execute_peek(argc, argv);
    } else if (strcmp(argv[0], "locate") == 0) {
        return execute_locate(argc, argv);
    }

    // Resolve external executable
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
        // Child
        execv(exec_path, argv);
        perror("cshell: execv failed");
        exit(127);
    }

    // Parent waits
    int status;
    waitpid(pid, &status, 0);
    free(exec_path);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// PART C2 AND C3: Command Execution with Redirection
typedef struct {
    char *path;
    bool append;
} OutRedirect;

int execute_command_with_redirection(const TokenList *tokens, size_t start, size_t end) {
    char *argv[end - start + 1];
    int argc = 0;

    char *in_files[end - start + 1];
    int in_count = 0;

    OutRedirect out_files[end - start + 1];
    int out_count = 0;

    for (size_t i = start; i < end; i++) {
        if (tokens->tokens[i].type == TOKEN_WORD) {
            argv[argc++] = tokens->tokens[i].value;
        } else if (tokens->tokens[i].type == TOKEN_LT) {
            i++;
            if (i < end) in_files[in_count++] = tokens->tokens[i].value;
        } else if (tokens->tokens[i].type == TOKEN_GT) {
            i++;
            if (i < end) {
                out_files[out_count++] = (OutRedirect){.path = tokens->tokens[i].value, .append = false};
            }
        } else if (tokens->tokens[i].type == TOKEN_GTGT) {
            i++;
            if (i < end) {
                out_files[out_count++] = (OutRedirect){.path = tokens->tokens[i].value, .append = true};
            }
        }
    }
    argv[argc] = NULL;

    if (argc == 0) return 0;

    // Validate Input Redirection files
    if (in_count > 0) {
        for (int i = 0; i < in_count; i++) {
            int fd = open(in_files[i], O_RDONLY);
            if (fd < 0) {
                printf("cshell: no such file or directory\n");
                return -1;
            }
            close(fd);
        }
    }

    // Validate and prepare Output Redirection files
    int out_fds[out_count > 0 ? out_count : 1];
    for (int i = 0; i < out_count; i++) {
        int flags = O_WRONLY | O_CREAT | (out_files[i].append ? O_APPEND : O_TRUNC);
        out_fds[i] = open(out_files[i].path, flags, 0644);
        if (out_fds[i] < 0) {
            printf("cshell: unable to create file for writing\n");
            for (int j = 0; j < i; j++) close(out_fds[j]);
            return -1;
        }
    }

    // If no redirections, run directly
    if (in_count == 0 && out_count == 0) {
        return execute_simple_command(argc, argv);
    }

    // Create stream pipe for multi-file input redirection
    int in_pipe[2] = {-1, -1};
    if (in_count > 0) {
        if (pipe(in_pipe) < 0) {
            perror("cshell: pipe failed");
            for (int i = 0; i < out_count; i++) close(out_fds[i]);
            return -1;
        }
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
        close(in_pipe[1]); // Close write end so reader hits EOF
    }

    // Create stream pipe for multi-file output redirection
    int out_pipe[2] = {-1, -1};
    if (out_count > 0) {
        if (pipe(out_pipe) < 0) {
            perror("cshell: pipe failed");
            if (in_pipe[0] != -1) close(in_pipe[0]);
            for (int i = 0; i < out_count; i++) close(out_fds[i]);
            return -1;
        }
    }

    // Check builtins vs external command execution
    bool is_builtin = (strcmp(argv[0], "hop") == 0 ||
                       strcmp(argv[0], "reveal") == 0 ||
                       strcmp(argv[0], "peek") == 0 ||
                       strcmp(argv[0], "locate") == 0);

    char *exec_path = NULL;
    if (!is_builtin) {
        exec_path = resolve_executable_path(argv[0]);
        if (!exec_path) {
            const char *display_name = argv[0][0] == '%' ? argv[0] + 1 : argv[0];
            printf("cshell: command not found (%s)\n", display_name);
            if (in_pipe[0] != -1) close(in_pipe[0]);
            if (out_pipe[0] != -1) { close(out_pipe[0]); close(out_pipe[1]); }
            for (int i = 0; i < out_count; i++) close(out_fds[i]);
            return -1;
        }
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("cshell: fork failed");
        if (exec_path) free(exec_path);
        if (in_pipe[0] != -1) close(in_pipe[0]);
        if (out_pipe[0] != -1) { close(out_pipe[0]); close(out_pipe[1]); }
        for (int i = 0; i < out_count; i++) close(out_fds[i]);
        return -1;
    }

    if (pid == 0) {
        // Child: set up input redirection
        if (in_pipe[0] != -1) {
            dup2(in_pipe[0], STDIN_FILENO);
            close(in_pipe[0]);
        }

        // Child: set up output redirection
        if (out_pipe[1] != -1) {
            close(out_pipe[0]);
            dup2(out_pipe[1], STDOUT_FILENO);
            close(out_pipe[1]);
        }

        if (is_builtin) {
            int ret = 0;
            if (strcmp(argv[0], "hop") == 0) ret = execute_hop(argc, argv);
            else if (strcmp(argv[0], "reveal") == 0) ret = execute_reveal(argc, argv);
            else if (strcmp(argv[0], "peek") == 0) ret = execute_peek(argc, argv);
            else if (strcmp(argv[0], "locate") == 0) ret = execute_locate(argc, argv);
            exit(ret);
        } else {
            execv(exec_path, argv);
            perror("cshell: execv failed");
            exit(127);
        }
    }

    // Parent
    if (exec_path) free(exec_path);
    if (in_pipe[0] != -1) close(in_pipe[0]);

    // Parent distributes output to all redirected files
    if (out_count > 0) {
        close(out_pipe[1]);
        char buf[4096];
        ssize_t n;
        while ((n = read(out_pipe[0], buf, sizeof(buf))) > 0) {
            for (int i = 0; i < out_count; i++) {
                ssize_t written = 0;
                while (written < n) {
                    ssize_t w = write(out_fds[i], buf + written, n - written);
                    if (w <= 0) break;
                    written += w;
                }
            }
        }
        close(out_pipe[0]);
        for (int i = 0; i < out_count; i++) close(out_fds[i]);
    }

    int status;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
