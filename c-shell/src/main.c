#include "input.h"
#include "lexer.h"
#include "parser.h"
#include "prompt.h"
#include "hop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    char input[1026];
    init_prompt();
    init_hop();

    while (1) {
        print_prompt();

        if (!read_input(input, sizeof(input))) {
            printf("\n");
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

        if (token_list.count > 0 && strcmp(token_list.tokens[0].value, "hop") == 0) {
            char *argv[token_list.count + 1];
            for (size_t i = 0; i < token_list.count; i++) {
                argv[i] = token_list.tokens[i].value;
            }
            argv[token_list.count] = NULL;
            execute_hop((int)token_list.count, argv);
        }

        free_tokens(&token_list);
    }

    return 0;
}
