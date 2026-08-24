#include "peek.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdbool.h>

#define CHUNK_SIZE 4096

typedef struct {
    char *text;
    bool is_non_empty;
} Line;

static void print_lines(Line *lines, size_t count, bool show_numbers, bool reverse) {
    int line_num = 1;
    if (reverse) {
        for (size_t i = 0; i < count; i++) {
            if (lines[i].is_non_empty) line_num++;
        }
        int cur_num = line_num - 1;
        for (ssize_t i = (ssize_t)count - 1; i >= 0; i--) {
            if (show_numbers && lines[i].is_non_empty) {
                printf("%d %s\n", cur_num--, lines[i].text);
            } else {
                printf("%s\n", lines[i].text);
            }
        }
    } else {
        for (size_t i = 0; i < count; i++) {
            if (show_numbers && lines[i].is_non_empty) {
                printf("%d %s\n", line_num++, lines[i].text);
            } else {
                printf("%s\n", lines[i].text);
            }
        }
    }
}

static void process_stream(FILE *fp, bool show_numbers, bool reverse) {
    char *line_buf = NULL;
    size_t line_cap = 0;
    ssize_t read_bytes;

    Line *lines = NULL;
    size_t count = 0;
    size_t cap = 0;

    while ((read_bytes = getline(&line_buf, &line_cap, fp)) != -1) {
        if (read_bytes > 0 && line_buf[read_bytes - 1] == '\n') {
            line_buf[read_bytes - 1] = '\0';
        }
        if (count >= cap) {
            cap = cap == 0 ? 32 : cap * 2;
            lines = realloc(lines, cap * sizeof(Line));
        }
        lines[count].text = strdup(line_buf);
        lines[count].is_non_empty = (line_buf[0] != '\0');
        count++;
    }
    free(line_buf);

    print_lines(lines, count, show_numbers, reverse);

    for (size_t i = 0; i < count; i++) {
        free(lines[i].text);
    }
    free(lines);
}

static void peek_file_backward(int fd, bool show_numbers) {
    off_t file_size = lseek(fd, 0, SEEK_END);
    if (file_size <= 0) return;

    off_t pos = file_size;
    char buffer[CHUNK_SIZE + 1];
    char *remainder = NULL;

    Line *lines = NULL;
    size_t count = 0;
    size_t cap = 0;

    while (pos > 0) {
        size_t to_read = (pos >= CHUNK_SIZE) ? CHUNK_SIZE : pos;
        pos -= to_read;
        lseek(fd, pos, SEEK_SET);

        ssize_t bytes_read = read(fd, buffer, to_read);
        if (bytes_read <= 0) break;
        buffer[bytes_read] = '\0';

        char *chunk = buffer;
        if (remainder) {
            size_t rem_len = strlen(remainder);
            char *combined = malloc(bytes_read + rem_len + 1);
            memcpy(combined, buffer, bytes_read);
            memcpy(combined + bytes_read, remainder, rem_len + 1);
            free(remainder);
            remainder = NULL;
            chunk = combined;
            bytes_read += rem_len;
        }

        ssize_t right = bytes_read - 1;
        while (right >= 0) {
            if (pos == 0 && right == 0) {
                char *line_str = strndup(chunk, right + 1);
                if (count >= cap) {
                    cap = cap == 0 ? 32 : cap * 2;
                    lines = realloc(lines, cap * sizeof(Line));
                }
                lines[count].text = line_str;
                lines[count].is_non_empty = (line_str[0] != '\0');
                count++;
                break;
            }

            ssize_t left = right;
            while (left >= 0 && chunk[left] != '\n') {
                left--;
            }

            if (left < 0) {
                remainder = strndup(chunk, right + 1);
                break;
            } else {
                size_t len = right - left;
                char *line_str = malloc(len + 1);
                memcpy(line_str, chunk + left + 1, len);
                line_str[len] = '\0';

                if (count >= cap) {
                    cap = cap == 0 ? 32 : cap * 2;
                    lines = realloc(lines, cap * sizeof(Line));
                }
                lines[count].text = line_str;
                lines[count].is_non_empty = (line_str[0] != '\0');
                count++;
                right = left - 1;
            }
        }
        if (chunk != buffer) free(chunk);
    }

    if (remainder) {
        if (count >= cap) {
            cap = cap == 0 ? 32 : cap * 2;
            lines = realloc(lines, cap * sizeof(Line));
        }
        lines[count].text = remainder;
        lines[count].is_non_empty = (remainder[0] != '\0');
        count++;
    }

    int total_non_empty = 0;
    for (size_t i = 0; i < count; i++) {
        if (lines[i].is_non_empty) total_non_empty++;
    }
    int cur_num = total_non_empty;
    for (size_t i = 0; i < count; i++) {
        if (show_numbers && lines[i].is_non_empty) {
            printf("%d %s\n", cur_num--, lines[i].text);
        } else {
            printf("%s\n", lines[i].text);
        }
        free(lines[i].text);
    }
    free(lines);
}

int execute_peek(int argc, char **argv) {
    bool show_numbers = false;
    bool reverse = false;
    char *files[256];
    int file_count = 0;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] != '\0' && strcmp(argv[i], "-") != 0) {
            for (size_t j = 1; argv[i][j] != '\0'; j++) {
                if (argv[i][j] == 'n') show_numbers = true;
                else if (argv[i][j] == 'r') reverse = true;
                else {
                    printf("peek: invalid syntax\n");
                    return -1;
                }
            }
        } else {
            files[file_count++] = argv[i];
        }
    }

    if (file_count == 0) {
        process_stream(stdin, show_numbers, reverse);
        return 0;
    }

    for (int i = 0; i < file_count; i++) {
        if (strcmp(files[i], "-") == 0) {
            process_stream(stdin, show_numbers, reverse);
            continue;
        }

        struct stat st;
        if (stat(files[i], &st) != 0) {
            printf("peek: no such file or directory\n");
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            printf("peek: is a directory\n");
            continue;
        }

        if (reverse) {
            int fd = open(files[i], O_RDONLY);
            if (fd >= 0) {
                peek_file_backward(fd, show_numbers);
                close(fd);
            }
        } else {
            FILE *fp = fopen(files[i], "r");
            if (fp) {
                process_stream(fp, show_numbers, false);
                fclose(fp);
            }
        }
    }

    return 0;
}
