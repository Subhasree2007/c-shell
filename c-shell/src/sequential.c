#include "sequential.h"
#include "pipe.h"

#include <stddef.h>

typedef struct {
    size_t start;
    size_t end;
} CommandRange;

int execute_sequential_commands(const TokenList *tokens) {
    if (tokens->count == 0) return 0;

    // Segment token stream by ';'
    CommandRange ranges[128];
    int count = 0;
    size_t start = 0;

    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->tokens[i].type == TOKEN_SEMI) {
            if (i > start) {
                ranges[count++] = (CommandRange){.start = start, .end = i};
            }
            start = i + 1;
        }
    }

    if (start < tokens->count) {
        ranges[count++] = (CommandRange){.start = start, .end = tokens->count};
    }

    // Execute each pipeline sequentially
    for (int i = 0; i < count; i++) {
        // Construct temporary sub-TokenList for this slice
        TokenList sub_tokens;
        sub_tokens.tokens = &tokens->tokens[ranges[i].start];
        sub_tokens.count = ranges[i].end - ranges[i].start;
        sub_tokens.capacity = sub_tokens.count;

        int ret = execute_pipeline(&sub_tokens);

        // If a command fails to execute (command not found returns negative or 127),
        // stop executing the rest of the sequence
        if (ret != 0) {
            return ret;
        }
    }

    return 0;
}
