#include "input.h"
#include "lexer.h"
#include "parser.h"
#include "prompt.h"
#include "hop.h"
#include "reveal.h"
#include "peek.h"
#include "locate.h"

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

        if (token_list.count > 0) {
            char *argv[token_list.count + 1];
            for (size_t i = 0; i < token_list.count; i++) {
                argv[i] = token_list.tokens[i].value;
            }
            argv[token_list.count] = NULL;

            if (strcmp(argv[0], "hop") == 0) {
                execute_hop((int)token_list.count, argv);
            } else if (strcmp(argv[0], "reveal") == 0) {
                execute_reveal((int)token_list.count, argv);
            } else if (strcmp(argv[0], "peek") == 0) {
                execute_peek((int)token_list.count, argv);
            } else if (strcmp(argv[0], "locate") == 0) {
                execute_locate((int)token_list.count, argv);
            }
        }

        free_tokens(&token_list);
    }

    return 0;
}
