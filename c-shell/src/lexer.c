#include "lexer.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
} StringBuffer;

static void init_string_buffer(StringBuffer *buffer) {
    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
}

static int append_char(StringBuffer *buffer, char character) {
    if (buffer->length + 1 >= buffer->capacity) {
        size_t new_capacity = buffer->capacity == 0 ? 32 : buffer->capacity * 2;
        char *new_data = realloc(buffer->data, new_capacity);
        if (new_data == NULL) return -1;
        buffer->data = new_data;
        buffer->capacity = new_capacity;
    }
    buffer->data[buffer->length++] = character;
    return 0;
}

static void free_string_buffer(StringBuffer *buffer) {
    free(buffer->data);
    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
}

static int ensure_capacity(TokenList *token_list) {
    if (token_list->count < token_list->capacity) return 0;
    size_t new_capacity = token_list->capacity == 0 ? 16 : token_list->capacity * 2;
    Token *new_tokens = realloc(token_list->tokens, new_capacity * sizeof(Token));
    if (new_tokens == NULL) return -1;
    token_list->tokens = new_tokens;
    token_list->capacity = new_capacity;
    return 0;
}

static int add_token(TokenList *token_list, TokenType type, const char *value, size_t length) {
    if (ensure_capacity(token_list) == -1) return -1;
    char *token_value = malloc(length + 1);
    if (token_value == NULL) return -1;
    memcpy(token_value, value, length);
    token_value[length] = '\0';
    token_list->tokens[token_list->count].type = type;
    token_list->tokens[token_list->count].value = token_value;
    token_list->count++;
    return 0;
}

void free_tokens(TokenList *token_list) {
    for (size_t i = 0; i < token_list->count; i++) {
        free(token_list->tokens[i].value);
    }
    free(token_list->tokens);
    token_list->tokens = NULL;
    token_list->count = 0;
    token_list->capacity = 0;
}

int tokenize(const char *input, TokenList *token_list) {
    token_list->tokens = NULL;
    token_list->count = 0;
    token_list->capacity = 0;

    size_t i = 0;
    while (input[i] != '\0') {
        // Skip whitespace
        if (input[i] == ' ' || input[i] == '\t' || input[i] == '\n' || input[i] == '\r') {
            i++;
            continue;
        }

        // Maximal munch check for >>
        if (input[i] == '>' && input[i + 1] == '>') {
            if (add_token(token_list, TOKEN_GTGT, ">>", 2) == -1) {
                free_tokens(token_list);
                return -1;
            }
            i += 2;
            continue;
        }

        // Single-character operators
        TokenType op;
        int is_op = 1;
        switch (input[i]) {
            case '|': op = TOKEN_PIPE; break;
            case '&': op = TOKEN_AMP;  break;
            case ';': op = TOKEN_SEMI; break;
            case '<': op = TOKEN_LT;   break;
            case '>': op = TOKEN_GT;   break;
            default:  is_op = 0;       break;
        }

        if (is_op) {
            char op_str[2] = {input[i], '\0'};
            if (add_token(token_list, op, op_str, 1) == -1) {
                free_tokens(token_list);
                return -1;
            }
            i++;
            continue;
        }

        // WORD Token Parsing
        StringBuffer buffer;
        init_string_buffer(&buffer);

        while (input[i] != '\0' &&
               input[i] != ' ' && input[i] != '\t' && input[i] != '\n' && input[i] != '\r' &&
               input[i] != '|' && input[i] != '&' && input[i] != ';' &&
               input[i] != '<' && input[i] != '>') {

            if (input[i] == '\\') {
                i++;
                if (input[i] == '\0') { // Trailing backslash error
                    free_string_buffer(&buffer);
                    free_tokens(token_list);
                    return -1;
                }
                if (append_char(&buffer, input[i++]) == -1) {
                    free_string_buffer(&buffer);
                    free_tokens(token_list);
                    return -1;
                }
            } else if (input[i] == '\'') {
                i++;
                while (input[i] != '\'' && input[i] != '\0') {
                    if (append_char(&buffer, input[i++]) == -1) {
                        free_string_buffer(&buffer);
                        free_tokens(token_list);
                        return -1;
                    }
                }
                if (input[i] == '\0') { // Unclosed single quote
                    free_string_buffer(&buffer);
                    free_tokens(token_list);
                    return -1;
                }
                i++; // Skip closing '
            } else if (input[i] == '"') {
                i++;
                while (input[i] != '"' && input[i] != '\0') {
                    if (input[i] == '\\') {
                        if (input[i + 1] == '\0') { // Trailing backslash in quote
                            free_string_buffer(&buffer);
                            free_tokens(token_list);
                            return -1;
                        }
                        if (input[i + 1] == '"' || input[i + 1] == '\\') {
                            i++;
                            if (append_char(&buffer, input[i++]) == -1) {
                                free_string_buffer(&buffer);
                                free_tokens(token_list);
                                return -1;
                            }
                        } else {
                            if (append_char(&buffer, input[i++]) == -1 ||
                                append_char(&buffer, input[i++]) == -1) {
                                free_string_buffer(&buffer);
                                free_tokens(token_list);
                                return -1;
                            }
                        }
                    } else {
                        if (append_char(&buffer, input[i++]) == -1) {
                            free_string_buffer(&buffer);
                            free_tokens(token_list);
                            return -1;
                        }
                    }
                }
                if (input[i] == '\0') { // Unclosed double quote
                    free_string_buffer(&buffer);
                    free_tokens(token_list);
                    return -1;
                }
                i++; // Skip closing "
            } else {
                if (append_char(&buffer, input[i++]) == -1) {
                    free_string_buffer(&buffer);
                    free_tokens(token_list);
                    return -1;
                }
            }
        }

        if (append_char(&buffer, '\0') == -1 ||
            add_token(token_list, TOKEN_WORD, buffer.data, buffer.length - 1) == -1) {
            free_string_buffer(&buffer);
            free_tokens(token_list);
            return -1;
        }
        free_string_buffer(&buffer);
    }

    return 0;
}
