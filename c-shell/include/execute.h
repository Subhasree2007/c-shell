#ifndef EXECUTE_H
#define EXECUTE_H

#include "token.h"
#include <stddef.h>
#include <stdbool.h>

char *resolve_executable_path(const char *cmd_name);
int execute_simple_command(int argc, char **argv);
int execute_command_with_redirection(const TokenList *tokens, size_t start, size_t end);
int execute_pipeline(const TokenList *tokens);

#endif
