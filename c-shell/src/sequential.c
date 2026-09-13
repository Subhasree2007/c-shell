#include "sequential.h"
#include "pipe.h"

#include <stdbool.h>

typedef struct {
    size_t start;
    size_t end;
    bool is_background;
} CommandBlock;

int execute_sequential_commands(const TokenList *tokens) {
    if (tokens->count == 0) return 0;

    CommandBlock blocks[128];
    int count = 0;
    size_t start = 0;

    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->tokens[i].type == TOKEN_SEMI) {
            if (i > start) {
                blocks[count++] = (CommandBlock){.start = start, .end = i, .is_background = false};
            }
            start = i + 1;
        } else if (tokens->tokens[i].type == TOKEN_AMP) {
            if (i > start) {
                blocks[count++] = (CommandBlock){.start = start, .end = i, .is_background = true};
            }
            start = i + 1;
        }
    }

    if (start < tokens->count) {
        blocks[count++] = (CommandBlock){.start = start, .end = tokens->count, .is_background = false};
    }

    for (int i = 0; i < count; i++) {
        TokenList sub_tokens;
        sub_tokens.tokens = &tokens->tokens[blocks[i].start];
        sub_tokens.count = blocks[i].end - blocks[i].start;
        sub_tokens.capacity = sub_tokens.count;

        int ret = execute_pipeline(&sub_tokens, blocks[i].is_background);

        // Failure isolation: if a foreground command fails (non-zero), halt subsequent commands
        if (!blocks[i].is_background && ret != 0) {
            break;
        }
    }

    return 0;
}
