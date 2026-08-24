#include "locate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <stdbool.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

int execute_locate(int argc, char **argv) {
    if (argc < 2) {
        printf("locate: invalid syntax\n");
        return -1;
    }

    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        cwd[0] = '\0';
    }

    for (int i = 1; i < argc; i++) {
        const char *name = argv[i];
        bool found = false;

        // 1. Check Current Working Directory
        if (cwd[0] != '\0') {
            char candidate[PATH_MAX * 2];
            snprintf(candidate, sizeof(candidate), "%s/%s", cwd, name);
            if (access(candidate, X_OK) == 0) {
                printf("%s\n", candidate);
                found = true;
            }
        }

        // 2. Search PATH directories in order
        const char *path_env = getenv("PATH");
        if (path_env) {
            char *path_copy = strdup(path_env);
            if (path_copy) {
                char *dir = strtok(path_copy, ":");
                while (dir != NULL) {
                    char candidate[PATH_MAX * 2];
                    snprintf(candidate, sizeof(candidate), "%s/%s", dir, name);
                    if (access(candidate, X_OK) == 0) {
                        printf("%s\n", candidate);
                        found = true;
                    }
                    dir = strtok(NULL, ":");
                }
                free(path_copy);
            }
        }

        if (!found) {
            printf("locate: command not found (%s)\n", name);
        }
    }

    return 0;
}
