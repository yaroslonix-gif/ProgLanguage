#pragma once

#include "base.h"
#include "atom.h"

//#define SPY_DEBUG_TOKENS

typedef struct Token {
    Atom   atom;
    size_t line;
    size_t col;
} Token;

typedef struct TokenizedCode {
    Token* tokens;
    size_t len;
    size_t cap;

    size_t line;
    size_t col;
    int    err_cnt;
} TokenizedCode;


void InitTokenizedCode(TokenizedCode* tc);
void FreeTokenizedCode(TokenizedCode* tc);
void TokenizeCode(TokenizedCode* tc, const char* code, size_t len);

void TokenPrint(const Token* tok, size_t idx, FILE* out);
void TokenizedCodePrint(const TokenizedCode* tc, FILE* out);