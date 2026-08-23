#include "input.h"

#include <stdio.h>

int read_input(char *buffer, size_t size)
{
    if (fgets(buffer, size, stdin) == NULL) {
        return 0;
    }

    return 1;
}
