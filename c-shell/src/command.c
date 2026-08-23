#include "command.h"

#include <stdlib.h>
#include <string.h>

void init_command(Command *command)
{
    command->argv = NULL;
    command->argc = 0;
    command->capacity = 0;
}

int add_argument(Command *command, const char *argument)
{
    if (command->argc + 1 >= command->capacity) {
        size_t new_capacity;

        if (command->capacity == 0) {
            new_capacity = 8;
        } else {
            new_capacity = command->capacity * 2;
        }

        char **new_argv = realloc(
            command->argv,
            new_capacity * sizeof(char *)
        );

        if (new_argv == NULL) {
            return -1;
        }

        command->argv = new_argv;
        command->capacity = new_capacity;
    }

    size_t length = strlen(argument);

    char *argument_copy = malloc(length + 1);

    if (argument_copy == NULL) {
        return -1;
    }

    memcpy(argument_copy, argument, length + 1);

    command->argv[command->argc] = argument_copy;
    command->argc++;

    command->argv[command->argc] = NULL;

    return 0;
}

void free_command(Command *command)
{
    for (size_t i = 0; i < command->argc; i++) {
        free(command->argv[i]);
    }

    free(command->argv);

    command->argv = NULL;
    command->argc = 0;
    command->capacity = 0;
}
