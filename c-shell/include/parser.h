#ifndef PARSER_H
#define PARSER_H

#include "pipeline.h"
#include "token.h"

int parse_pipeline(const TokenList *token_list, Pipeline *pipeline);

#endif
