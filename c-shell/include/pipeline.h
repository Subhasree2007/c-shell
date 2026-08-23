#ifndef PIPELINE_H
#define PIPELINE_H

#include "command.h"

#include <stddef.h>

typedef struct {
    Command *commands;
    size_t count;
    size_t capacity;
} Pipeline;

void init_pipeline(Pipeline *pipeline);

int add_command(Pipeline *pipeline, Command *command);

void free_pipeline(Pipeline *pipeline);

#endif
