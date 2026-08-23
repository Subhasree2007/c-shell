#include "prompt.h"

#include <limits.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <pwd.h>

#ifndef HOST_NAME_MAX
#define HOST_NAME_MAX 256
#endif

static char shell_home[PATH_MAX];

void init_prompt(void) {
    if (getcwd(shell_home, sizeof(shell_home)) == NULL) {
        perror("cshell: getcwd failed");
        shell_home[0] = '\0';
    }
}

void print_prompt(void) {
    char cwd[PATH_MAX];
    char hostname[HOST_NAME_MAX];
    const char *username = NULL;

    struct passwd *pw = getpwuid(getuid());
    if (pw && pw->pw_name) {
        username = pw->pw_name;
    } else {
        username = getenv("USER");
        if (!username) {
            username = "user";
        }
    }

    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("cshell: getcwd failed");
        return;
    }

    if (gethostname(hostname, sizeof(hostname)) != 0) {
        strncpy(hostname, "localhost", sizeof(hostname) - 1);
        hostname[sizeof(hostname) - 1] = '\0';
    }

    printf("<%s@%s:", username, hostname);

    size_t home_len = strlen(shell_home);
    if (home_len > 0 && strncmp(cwd, shell_home, home_len) == 0) {
        if (cwd[home_len] == '\0') {
            printf("~");
        } else if (cwd[home_len] == '/') {
            printf("~%s", cwd + home_len);
        } else {
            printf("%s", cwd);
        }
    } else {
        printf("%s", cwd);
    }

    printf("> ");
    fflush(stdout);
}
