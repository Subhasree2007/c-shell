#include "input.h"
#include <stdio.h>
#include <errno.h>

int read_input(char *buffer, size_t size) {
    if (fgets(buffer, (int)size, stdin) == NULL) {
        if (errno == EINTR) {
            clearerr(stdin);
            buffer[0] = '\0';
            return 1; // Unblocked by SIGINT; reprint prompt on new line
        }
        return 0; // EOF (Ctrl-D)
    }
    return 1;
}
