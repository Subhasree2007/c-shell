#ifndef PIPE_H
#define PIPE_H

#include "token.h"
#include <stdbool.h>

int execute_pipeline(const TokenList *tokens, bool is_background);

#endif
