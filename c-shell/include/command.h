#ifndef COMMAND_H
#define COMMAND_H

#include <stddef.h>

typedef struct {
    char **argv;
    size_t argc;
    size_t capacity;
} Command;

void init_command(Command *command);

int add_argument(Command *command, const char *argument);

void free_command(Command *command);

#endif
