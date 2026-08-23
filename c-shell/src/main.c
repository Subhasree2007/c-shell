#include "input.h"
#include "lexer.h"
#include "parser.h"
#include "prompt.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    char input[1026];
    init_prompt();

    while (1) {
        print_prompt();

        if (!read_input(input, sizeof(input))) {
            break;
        }

        size_t len = strlen(input);
        if (len > 0 && input[len - 1] == '\n') {
            input[len - 1] = '\0';
        }

        TokenList token_list;
        if (tokenize(input, &token_list) == -1) {
            printf("cshell: invalid syntax\n");
            continue;
        }

        if (!validate_grammar(&token_list)) {
            printf("cshell: invalid syntax\n");
            free_tokens(&token_list);
            continue;
        }

        free_tokens(&token_list);
    }

    return 0;
}
