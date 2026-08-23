#include "lexer.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
} StringBuffer;

static void init_string_buffer(StringBuffer *buffer)
{
    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
}

static int ensure_string_capacity(StringBuffer *buffer)
{
    if (buffer->length + 1 < buffer->capacity) {
        return 0;
    }

    size_t new_capacity;

    if (buffer->capacity == 0) {
        new_capacity = 16;
    } else {
        new_capacity = buffer->capacity * 2;
    }

    char *new_data = realloc(buffer->data, new_capacity);

    if (new_data == NULL) {
        return -1;
    }

    buffer->data = new_data;
    buffer->capacity = new_capacity;

    return 0;
}

static int append_char(StringBuffer *buffer, char character)
{
    if (ensure_string_capacity(buffer) == -1) {
        return -1;
    }

    buffer->data[buffer->length] = character;
    buffer->length++;

    return 0;
}

static void free_string_buffer(StringBuffer *buffer)
{
    free(buffer->data);

    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
}

static int ensure_capacity(TokenList *token_list)
{
    if (token_list->count < token_list->capacity) {
        return 0;
    }

    size_t new_capacity;

    if (token_list->capacity == 0) {
        new_capacity = 8;
    } else {
        new_capacity = token_list->capacity * 2;
    }

    Token *new_tokens = realloc(
        token_list->tokens,
        new_capacity * sizeof(Token)
    );

    if (new_tokens == NULL) {
        return -1;
    }

    token_list->tokens = new_tokens;
    token_list->capacity = new_capacity;

    return 0;
}

static int add_token(TokenList *token_list,
                     TokenType type,
                     const char *value,
                     size_t length)
{
    if (ensure_capacity(token_list) == -1) {
        return -1;
    }

    char *token_value = malloc(length + 1);

    if (token_value == NULL) {
        return -1;
    }

    memcpy(token_value, value, length);
    token_value[length] = '\0';

    token_list->tokens[token_list->count].type = type;
    token_list->tokens[token_list->count].value = token_value;

    token_list->count++;

    return 0;
}

static int add_operator_token(TokenList *token_list,
                              TokenType type,
                              const char *value,
                              size_t length)
{
    return add_token(token_list, type, value, length);
}

void free_tokens(TokenList *token_list)
{
    for (size_t i = 0; i < token_list->count; i++) {
        free(token_list->tokens[i].value);
    }

    free(token_list->tokens);

    token_list->tokens = NULL;
    token_list->count = 0;
    token_list->capacity = 0;
}

int tokenize(const char *input, TokenList *token_list)
{
    token_list->tokens = NULL;
    token_list->count = 0;
    token_list->capacity = 0;

    size_t i = 0;

    while (input[i] != '\0') {

        /* Ignore whitespace */
        if (input[i] == ' ' ||
            input[i] == '\t' ||
            input[i] == '\n' ||
            input[i] == '\r') {

            i++;
            continue;
        }

        /* >> must be checked before > */
        if (input[i] == '>' && input[i + 1] == '>') {
            if (add_operator_token(
                    token_list,
                    TOKEN_GTGT,
                    input + i,
                    2
                ) == -1) {

                free_tokens(token_list);
                return -1;
            }

            i += 2;
            continue;
        }

        /* Single-character operators */
        TokenType operator_type;
        int is_operator = 1;

        switch (input[i]) {
            case '|':
                operator_type = TOKEN_PIPE;
                break;

            case '&':
                operator_type = TOKEN_AMP;
                break;

            case ';':
                operator_type = TOKEN_SEMI;
                break;

            case '<':
                operator_type = TOKEN_LT;
                break;

            case '>':
                operator_type = TOKEN_GT;
                break;

            default:
                is_operator = 0;
                break;
        }

        if (is_operator) {
            if (add_operator_token(
                    token_list,
                    operator_type,
                    input + i,
                    1
                ) == -1) {

                free_tokens(token_list);
                return -1;
            }

            i++;
            continue;
        }

        /* Read a WORD */
        StringBuffer buffer;
        init_string_buffer(&buffer);

        while (input[i] != '\0' &&
               input[i] != ' ' &&
               input[i] != '\t' &&
               input[i] != '\n' &&
               input[i] != '\r' &&
               input[i] != '|' &&
               input[i] != '&' &&
               input[i] != ';' &&
               input[i] != '<' &&
               input[i] != '>') {

            if (append_char(&buffer, input[i]) == -1) {
                free_string_buffer(&buffer);
                free_tokens(token_list);
                return -1;
            }

            i++;
        }

        if (append_char(&buffer, '\0') == -1) {
            free_string_buffer(&buffer);
            free_tokens(token_list);
            return -1;
        }

        if (add_token(
                token_list,
                TOKEN_WORD,
                buffer.data,
                buffer.length - 1
            ) == -1) {

            free_string_buffer(&buffer);
            free_tokens(token_list);
            return -1;
        }

        free_string_buffer(&buffer);
    }

    return 0;
}
