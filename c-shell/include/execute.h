#ifndef EXECUTE_H
#define EXECUTE_H

#include "token.h"
#include <stddef.h>

int execute_simple_command(int argc, char **argv);
int execute_command_with_redirection(const TokenList *tokens, size_t start, size_t end);

#endif
