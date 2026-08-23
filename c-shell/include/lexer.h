#ifndef LEXER_H
#define LEXER_H

#include "token.h"

int tokenize(const char *input, TokenList *token_list);

void free_tokens(TokenList *token_list);

#endif
