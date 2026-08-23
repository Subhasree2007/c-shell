#include "pipeline.h"

#include <stdlib.h>

void init_pipeline(Pipeline *pipeline)
{
    pipeline->commands = NULL;
    pipeline->count = 0;
    pipeline->capacity = 0;
}

int add_command(Pipeline *pipeline, Command *command)
{
    if (pipeline->count >= pipeline->capacity) {
        size_t new_capacity;

        if (pipeline->capacity == 0) {
            new_capacity = 4;
        } else {
            new_capacity = pipeline->capacity * 2;
        }

        Command *new_commands = realloc(
            pipeline->commands,
            new_capacity * sizeof(Command)
        );

        if (new_commands == NULL) {
            return -1;
        }

        pipeline->commands = new_commands;
        pipeline->capacity = new_capacity;
    }

    pipeline->commands[pipeline->count] = *command;
    pipeline->count++;

    init_command(command);

    return 0;
}

void free_pipeline(Pipeline *pipeline)
{
    for (size_t i = 0; i < pipeline->count; i++) {
        free_command(&pipeline->commands[i]);
    }

    free(pipeline->commands);

    pipeline->commands = NULL;
    pipeline->count = 0;
    pipeline->capacity = 0;
}
