#include "parser.h"

typedef struct {
    const TokenList *list;
    size_t pos;
} Cursor;

static TokenType peek_type(Cursor *c) {
    if (c->pos < c->list->count) {
        return c->list->tokens[c->pos].type;
    }
    return (TokenType)-1;
}

static bool match_and_advance(Cursor *c, TokenType type) {
    if (c->pos < c->list->count && c->list->tokens[c->pos].type == type) {
        c->pos++;
        return true;
    }
    return false;
}

static bool parse_arg(Cursor *c);
static bool parse_cmd(Cursor *c);
static bool parse_tgt(Cursor *c);
static bool parse_bg(Cursor *c);

static bool parse_arg(Cursor *c) {
    if (c->pos >= c->list->count) return true; // epsilon

    TokenType t = peek_type(c);
    if (t == TOKEN_WORD) {
        c->pos++;
        return parse_arg(c);
    }
    if (t == TOKEN_LT || t == TOKEN_GT || t == TOKEN_GTGT) {
        c->pos++;
        return parse_tgt(c);
    }
    if (t == TOKEN_PIPE || t == TOKEN_SEMI) {
        c->pos++;
        return parse_cmd(c);
    }
    if (t == TOKEN_AMP) {
        c->pos++;
        return parse_bg(c);
    }
    return false;
}

static bool parse_cmd(Cursor *c) {
    if (!match_and_advance(c, TOKEN_WORD)) return false;
    return parse_arg(c);
}

static bool parse_tgt(Cursor *c) {
    if (!match_and_advance(c, TOKEN_WORD)) return false;
    return parse_arg(c);
}

static bool parse_bg(Cursor *c) {
    if (c->pos >= c->list->count) return true; // epsilon
    if (match_and_advance(c, TOKEN_WORD)) {
        return parse_arg(c);
    }
    return false;
}

bool validate_grammar(const TokenList *token_list) {
    if (token_list->count == 0) return true; // empty LINE -> epsilon
    Cursor c = {.list = token_list, .pos = 0};

    if (match_and_advance(&c, TOKEN_WORD)) {
        if (parse_arg(&c) && c.pos == token_list->count) {
            return true;
        }
    }
    return false;
}
