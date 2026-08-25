#include "resolve.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <stdbool.h>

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

    // 2. Search Current Working Directory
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
