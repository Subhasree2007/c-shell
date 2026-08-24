#include "hop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>
#include <time.h>
#include <stdbool.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

typedef struct {
    char path[PATH_MAX];
    int count;
    time_t last_accessed;
} FrecencyEntry;

static char prev_dir[PATH_MAX] = "";
static char shell_home[PATH_MAX] = "";

void init_hop(void) {
    if (getcwd(shell_home, sizeof(shell_home)) == NULL) {
        shell_home[0] = '\0';
    }
}

const char *get_hop_shell_home(void) {
    return shell_home;
}

const char *get_hop_prev_dir(void) {
    return prev_dir[0] != '\0' ? prev_dir : NULL;
}

static void get_frecency_file_path(char *dest, size_t size) {
    snprintf(dest, size, "%s/.cshell_frecency", shell_home);
}

static void update_frecency(const char *resolved_path) {
    char filepath[PATH_MAX];
    get_frecency_file_path(filepath, sizeof(filepath));

    FILE *f = fopen(filepath, "r");
    FrecencyEntry entries[256];
    int count = 0;
    bool found = false;
    time_t now = time(NULL);

    if (f) {
        while (count < 256 && fscanf(f, "%4095s %d %ld\n", entries[count].path, &entries[count].count, &entries[count].last_accessed) == 3) {
            if (strcmp(entries[count].path, resolved_path) == 0) {
                entries[count].count++;
                entries[count].last_accessed = now;
                found = true;
            }
            count++;
        }
        fclose(f);
    }

    if (!found && count < 256) {
        strncpy(entries[count].path, resolved_path, sizeof(entries[count].path) - 1);
        entries[count].path[sizeof(entries[count].path) - 1] = '\0';
        entries[count].count = 1;
        entries[count].last_accessed = now;
        count++;
    }

    f = fopen(filepath, "w");
    if (f) {
        for (int i = 0; i < count; i++) {
            fprintf(f, "%s %d %ld\n", entries[i].path, entries[i].count, entries[i].last_accessed);
        }
        fclose(f);
    }
}

static bool frecency_lookup(const char *query, char *result) {
    char filepath[PATH_MAX];
    get_frecency_file_path(filepath, sizeof(filepath));

    FILE *f = fopen(filepath, "r");
    if (!f) return false;

    FrecencyEntry entries[256];
    int count = 0;
    while (count < 256 && fscanf(f, "%4095s %d %ld\n", entries[count].path, &entries[count].count, &entries[count].last_accessed) == 3) {
        count++;
    }
    fclose(f);

    time_t now = time(NULL);
    double best_score = -1.0;
    int best_idx = -1;

    for (int i = 0; i < count; i++) {
        if (strstr(entries[i].path, query) != NULL) {
            struct stat st;
            if (stat(entries[i].path, &st) == 0 && S_ISDIR(st.st_mode)) {
                double dt = difftime(now, entries[i].last_accessed);
                if (dt < 0) dt = 0;
                // frequency / (1 + decay)
                double score = (double)entries[i].count / (1.0 + (dt / 3600.0));
                if (score > best_score) {
                    best_score = score;
                    best_idx = i;
                }
            }
        }
    }

    if (best_idx != -1) {
        strncpy(result, entries[best_idx].path, PATH_MAX - 1);
        result[PATH_MAX - 1] = '\0';
        return true;
    }
    return false;
}

static int hop_to(const char *target) {
    char current_cwd[PATH_MAX];
    if (getcwd(current_cwd, sizeof(current_cwd)) == NULL) {
        return -1;
    }

    char target_path[PATH_MAX];

    if (strcmp(target, "~") == 0) {
        strncpy(target_path, shell_home, sizeof(target_path) - 1);
        target_path[sizeof(target_path) - 1] = '\0';
    } else if (strcmp(target, ".") == 0) {
        return 0;
    } else if (strcmp(target, "..") == 0) {
        strncpy(target_path, "..", sizeof(target_path) - 1);
        target_path[sizeof(target_path) - 1] = '\0';
    } else if (strcmp(target, "-") == 0) {
        if (prev_dir[0] == '\0') {
            return 0;
        }
        strncpy(target_path, prev_dir, sizeof(target_path) - 1);
        target_path[sizeof(target_path) - 1] = '\0';
    } else {
        struct stat st;
        if (stat(target, &st) == 0 && S_ISDIR(st.st_mode)) {
            strncpy(target_path, target, sizeof(target_path) - 1);
            target_path[sizeof(target_path) - 1] = '\0';
        } else {
            if (!frecency_lookup(target, target_path)) {
                printf("hop: no such directory\n");
                return -1;
            }
        }
    }

    if (chdir(target_path) != 0) {
        printf("hop: no such directory\n");
        return -1;
    }

    strncpy(prev_dir, current_cwd, sizeof(prev_dir) - 1);
    prev_dir[sizeof(prev_dir) - 1] = '\0';

    char new_cwd[PATH_MAX];
    if (getcwd(new_cwd, sizeof(new_cwd)) != NULL) {
        update_frecency(new_cwd);
    }

    return 0;
}

int execute_hop(int argc, char **argv) {
    if (argc == 1) {
        return hop_to("~");
    }
    for (int i = 1; i < argc; i++) {
        if (hop_to(argv[i]) == -1) {
            return -1;
        }
    }
    return 0;
}
