#ifndef PARSER_H
#define PARSER_H

#include "token.h"
#include <stdbool.h>

bool validate_grammar(const TokenList *token_list);

#endif
