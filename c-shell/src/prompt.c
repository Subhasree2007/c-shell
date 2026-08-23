#include "prompt.h"

#include <limits.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

static char shell_home[PATH_MAX];

void init_prompt(void){
    if (getcwd(shell_home, sizeof(shell_home)) == NULL) {
        perror("cshell: getcwd failed");
        return;
    }
}

void print_prompt(void)
{
    char cwd[PATH_MAX];
    char hostname[HOST_NAME_MAX];
    const char *username = getenv("USER");

    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("cshell: getcwd failed");
        return;
    }

    if (gethostname(hostname, sizeof(hostname)) != 0) {
        perror("cshell: gethostname failed");
        return;
    }

    const char *display_path = cwd;
    size_t home_length = strlen(shell_home);

    if (strncmp(cwd, shell_home, home_length) == 0 &&
        (cwd[home_length] == '\0' || cwd[home_length] == '/')) {
        display_path = cwd + home_length;

        if (*display_path == '\0') {
            display_path = "~";
        }
    }

    printf("<%s@%s:%s> ",
           username,
           hostname,
           display_path);

    fflush(stdout);
}
