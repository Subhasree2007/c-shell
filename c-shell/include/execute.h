#ifndef EXECUTE_H
#define EXECUTE_H

#include <stddef.h>
#include <stdbool.h>

char *resolve_executable_path(const char *cmd_name);
int execute_simple_command(int argc, char **argv);

#endif
