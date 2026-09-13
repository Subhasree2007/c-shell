#include "spy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <ctype.h>
#include <stdbool.h>

#define MAX_MEM_FILES 512

static const char *get_file_type(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) {
        if (S_ISDIR(st.st_mode)) return "DIR";
        if (S_ISCHR(st.st_mode)) return "CHR";
        if (S_ISBLK(st.st_mode)) return "BLK";
        if (S_ISFIFO(st.st_mode)) return "FIFO";
        if (S_ISSOCK(st.st_mode)) return "SOCK";
        if (S_ISREG(st.st_mode)) return "REG";
    }
    return "REG";
}

static bool is_numeric(const char *s) {
    if (!s || *s == '\0') return false;
    for (int i = 0; s[i]; i++) {
        if (!isdigit((unsigned char)s[i])) return false;
    }
    return true;
}

int execute_spy(int argc, char **argv) {
    if (argc > 2) {
        printf("spy: invalid syntax\n");
        return -1;
    }

    pid_t target_pid = getpid();
    if (argc == 2) {
        if (!is_numeric(argv[1])) {
            printf("spy: invalid syntax\n");
            return -1;
        }
        target_pid = (pid_t)atoi(argv[1]);
    }

    char proc_dir[64];
    snprintf(proc_dir, sizeof(proc_dir), "/proc/%d", target_pid);

    struct stat st_dir;
    if (stat(proc_dir, &st_dir) != 0 || !S_ISDIR(st_dir.st_mode)) {
        printf("spy: no such process\n");
        return -1;
    }

    printf("PID  FD   TYPE  PATH\n");

    // 1. cwd
    char cwd_link[128], cwd_path[1024];
    snprintf(cwd_link, sizeof(cwd_link), "/proc/%d/cwd", target_pid);
    ssize_t len = readlink(cwd_link, cwd_path, sizeof(cwd_path) - 1);
    if (len != -1) {
        cwd_path[len] = '\0';
        printf("%-4d cwd  DIR   %s\n", target_pid, cwd_path);
    }

    // 2. txt (executable file)
    char exe_link[128], exe_path[1024];
    snprintf(exe_link, sizeof(exe_link), "/proc/%d/exe", target_pid);
    len = readlink(exe_link, exe_path, sizeof(exe_path) - 1);
    if (len != -1) {
        exe_path[len] = '\0';
        printf("%-4d txt  %-5s %s\n", target_pid, get_file_type(exe_path), exe_path);
    }

    // 3. mem (memory mapped files from /proc/<pid>/maps)
    char maps_file[128];
    snprintf(maps_file, sizeof(maps_file), "/proc/%d/maps", target_pid);
    FILE *fp = fopen(maps_file, "r");
    if (fp) {
        char line[2048];
        char seen_paths[MAX_MEM_FILES][512];
        int seen_count = 0;

        while (fgets(line, sizeof(line), fp)) {
            char *slash = strchr(line, '/');
            if (!slash) continue;

            // Strip trailing newline
            size_t p_len = strlen(slash);
            if (p_len > 0 && slash[p_len - 1] == '\n') {
                slash[p_len - 1] = '\0';
            }

            // Skip pseudo devices like deleted references
            char *del = strstr(slash, " (deleted)");
            if (del) *del = '\0';

            bool exists = false;
            for (int i = 0; i < seen_count; i++) {
                if (strcmp(seen_paths[i], slash) == 0) {
                    exists = true;
                    break;
                }
            }

            if (!exists && seen_count < MAX_MEM_FILES) {
                strncpy(seen_paths[seen_count], slash, sizeof(seen_paths[seen_count]) - 1);
                seen_paths[seen_count][sizeof(seen_paths[seen_count]) - 1] = '\0';
                printf("%-4d mem  %-5s %s\n", target_pid, get_file_type(slash), slash);
                seen_count++;
            }
        }
        fclose(fp);
    }

    // 4. Open numeric file descriptors (/proc/<pid>/fd)
    char fd_dir_path[128];
    snprintf(fd_dir_path, sizeof(fd_dir_path), "/proc/%d/fd", target_pid);
    DIR *dir = opendir(fd_dir_path);
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (!is_numeric(entry->d_name)) continue;

            char symlink_path[512], target_buf[1024];
            snprintf(symlink_path, sizeof(symlink_path), "%s/%s", fd_dir_path, entry->d_name);
            len = readlink(symlink_path, target_buf, sizeof(target_buf) - 1);
            if (len != -1) {
                target_buf[len] = '\0';
                printf("%-4d %-4s %-5s %s\n", target_pid, entry->d_name, get_file_type(target_buf), target_buf);
            }
        }
        closedir(dir);
    }

    fflush(stdout);
    return 0;
}
