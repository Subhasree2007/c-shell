#ifndef REDIRECT_H
#define REDIRECT_H

#include "token.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *path;
    bool append;
} OutRedirect;

typedef struct {
    char **argv;
    int argc;
    char **in_files;
    int in_count;
    OutRedirect *out_files;
    int out_count;
} ParsedCommand;

void parse_redirections(const TokenList *tokens, size_t start, size_t end, ParsedCommand *cmd);
void free_parsed_command(ParsedCommand *cmd);
int setup_input_stream(char **in_files, int in_count);
int create_output_files(OutRedirect *out_files, int out_count, int *out_fds);
void distribute_output_stream(int read_fd, int *out_fds, int out_count);

#endif
