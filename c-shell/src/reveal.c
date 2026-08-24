#include "reveal.h"
#include "hop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdbool.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static int compare_strings(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

static void list_directory(const char *path, const char *display_prefix, bool show_all, bool recursive) {
    DIR *dir = opendir(path);
    if (!dir) return;

    struct dirent *entry;
    char **entries = NULL;
    size_t count = 0;
    size_t cap = 0;

    while ((entry = readdir(dir)) != NULL) {
        if (!show_all && entry->d_name[0] == '.') {
            continue;
        }
        if (count >= cap) {
            cap = cap == 0 ? 32 : cap * 2;
            entries = realloc(entries, cap * sizeof(char *));
        }
        entries[count++] = strdup(entry->d_name);
    }
    closedir(dir);

    if (count > 0) {
        qsort(entries, count, sizeof(char *), compare_strings);
    }

    for (size_t i = 0; i < count; i++) {
        char full_path[PATH_MAX];
        snprintf(full_path, sizeof(full_path), "%s/%s", path, entries[i]);

        struct stat st;
        bool is_dir = (stat(full_path, &st) == 0 && S_ISDIR(st.st_mode));

        if (display_prefix && display_prefix[0] != '\0') {
            printf("%s/%s\n", display_prefix, entries[i]);
        } else {
            printf("%s\n", entries[i]);
        }

        if (recursive && is_dir && strcmp(entries[i], ".") != 0 && strcmp(entries[i], "..") != 0) {
            char next_prefix[PATH_MAX];
            if (display_prefix && display_prefix[0] != '\0') {
                snprintf(next_prefix, sizeof(next_prefix), "%s/%s", display_prefix, entries[i]);
            } else {
                snprintf(next_prefix, sizeof(next_prefix), "%s", entries[i]);
            }
            list_directory(full_path, next_prefix, show_all, recursive);
        }
        free(entries[i]);
    }
    free(entries);
}

int execute_reveal(int argc, char **argv) {
    bool show_all = false;
    bool recursive = false;
    const char *target = NULL;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] != '\0' && strcmp(argv[i], "-") != 0) {
            for (size_t j = 1; argv[i][j] != '\0'; j++) {
                if (argv[i][j] == 'a') {
                    show_all = true;
                } else if (argv[i][j] == 't') {
                    recursive = true;
                } else {
                    printf("reveal: invalid syntax\n");
                    return -1;
                }
            }
        } else {
            if (target != NULL) {
                printf("reveal: invalid syntax\n");
                return -1;
            }
            target = argv[i];
        }
    }

    char resolved_path[PATH_MAX];
    if (target == NULL || strcmp(target, ".") == 0) {
        if (getcwd(resolved_path, sizeof(resolved_path)) == NULL) return -1;
    } else if (strcmp(target, "~") == 0) {
        strncpy(resolved_path, get_hop_shell_home(), sizeof(resolved_path) - 1);
        resolved_path[sizeof(resolved_path) - 1] = '\0';
    } else if (strcmp(target, "..") == 0) {
        strncpy(resolved_path, "..", sizeof(resolved_path) - 1);
        resolved_path[sizeof(resolved_path) - 1] = '\0';
    } else if (strcmp(target, "-") == 0) {
        const char *prev = get_hop_prev_dir();
        if (!prev) {
            printf("reveal: no such directory\n");
            return -1;
        }
        strncpy(resolved_path, prev, sizeof(resolved_path) - 1);
        resolved_path[sizeof(resolved_path) - 1] = '\0';
    } else {
        strncpy(resolved_path, target, sizeof(resolved_path) - 1);
        resolved_path[sizeof(resolved_path) - 1] = '\0';
    }

    struct stat st;
    if (stat(resolved_path, &st) != 0 || !S_ISDIR(st.st_mode)) {
        printf("reveal: no such directory\n");
        return -1;
    }

    list_directory(resolved_path, "", show_all, recursive);
    return 0;
}
