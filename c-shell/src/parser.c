#include "parser.h"

int parse_pipeline(const TokenList *token_list, Pipeline *pipeline)
{
    Command current_command;

    init_pipeline(pipeline);
    init_command(&current_command);

    for (size_t i = 0; i < token_list->count; i++) {

        if (token_list->tokens[i].type == TOKEN_WORD) {

            if (add_argument(
                    &current_command,
                    token_list->tokens[i].value
                ) == -1) {

                free_command(&current_command);
                free_pipeline(pipeline);
                return -1;
            }

        } else if (token_list->tokens[i].type == TOKEN_PIPE) {

            if (current_command.argc == 0) {
                free_command(&current_command);
                free_pipeline(pipeline);
                return -1;
            }

            if (add_command(
                    pipeline,
                    &current_command
                ) == -1) {

                free_command(&current_command);
                free_pipeline(pipeline);
                return -1;
            }

            init_command(&current_command);

        } else {

            free_command(&current_command);
            free_pipeline(pipeline);
            return -1;
        }
    }

    if (current_command.argc == 0) {
        free_command(&current_command);
        free_pipeline(pipeline);
        return -1;
    }

    if (add_command(pipeline, &current_command) == -1) {
        free_command(&current_command);
        free_pipeline(pipeline);
        return -1;
    }

    return 0;
}
