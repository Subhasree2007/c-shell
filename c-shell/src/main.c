#include "input.h"
#include "lexer.h"
#include "parser.h"
#include "pipeline.h"
#include "prompt.h"

#include <stdio.h>

int main(void)
{
    char input[1025];

    init_prompt();

    while (1) {
        TokenList token_list;
        Pipeline pipeline;

        print_prompt();

        if (!read_input(input, sizeof(input))) {
            break;
        }

        if (tokenize(input, &token_list) == -1) {
            fprintf(stderr, "cshell: failed to tokenize input\n");
            continue;
        }

        if (parse_pipeline(&token_list, &pipeline) == -1) {
            fprintf(stderr, "cshell: failed to parse pipeline\n");
            free_tokens(&token_list);
            continue;
        }

        for (size_t i = 0; i < pipeline.count; i++) {

            printf("COMMAND %zu:\n", i);

            for (size_t j = 0;
                 j < pipeline.commands[i].argc;
                 j++) {

                printf(
                    "ARG[%zu]: %s\n",
                    j,
                    pipeline.commands[i].argv[j]
                );
            }
        }

        free_pipeline(&pipeline);
        free_tokens(&token_list);
    }

    return 0;
}
