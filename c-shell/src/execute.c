#include "execute.h"
#include "hop.h"
#include "reveal.h"
#include "peek.h"
#include "locate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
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
