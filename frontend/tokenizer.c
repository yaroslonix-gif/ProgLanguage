#include "tokenizer.h"

typedef struct {
    const char* text;
    size_t      len;
    int         kw;
} KeywordEntry;

static const KeywordEntry KEYWORDS[] = {
    { "if",     2, KW_IF     },
    { "while",  5, KW_WHILE  },
    { "int",    3, KW_INT    },
    { "else",   4, KW_ELSE   },
    { "print",  5, KW_PRINT  },
    { "input",  5, KW_INPUT  },
    { "return", 6, KW_RETURN },
    { "func",   4, KW_FUNC   },
    { "call",   4, KW_CALL   },
    { "sqrt",   4, KW_SQRT   }
};

static const size_t KEYWORDS_COUNT = sizeof(KEYWORDS) / sizeof(KEYWORDS[0]);

static const char* KwName(int kw) {
    switch (kw) {
        case KW_IF:     return "if";
        case KW_WHILE:  return "while";
        case KW_INT:    return "int";
        case KW_ELSE:   return "else";
        case KW_PRINT:  return "print";
        case KW_INPUT:  return "input";
        case KW_RETURN: return "return";
        case KW_FUNC:   return "func";
        case KW_CALL:   return "call";
        case KW_SQRT:   return "sqrt";
        default:        return "?";
    }
}

// ==============================================================================================================================

static void PushToken(TokenizedCode* tc, Token t) {
    if (tc->len == tc->cap) {
        size_t new_cap = tc->cap ? tc->cap * 2 : 256;
        Token* p_tokens = (Token*)realloc(tc->tokens, new_cap * sizeof(Token));
        HARD_VERIFY(p_tokens != NULL, NULL_MEMORY_ERR);
        tc->tokens = p_tokens;
        tc->cap = new_cap;
    }
    tc->tokens[tc->len++] = t;
}

static Token MakeToken(AtomKind kind, size_t line, size_t col) {
    Token t = {};
    t.atom.kind = kind;
    t.line = line;
    t.col = col;
    return t;
}

static int KeywordFromSlice(const char* s, size_t sz) {
    HARD_ASSERT(s != NULL, NULL_ERROR);

    for (size_t i = 0; i < KEYWORDS_COUNT; i++) {
        if (KEYWORDS[i].len != sz) continue;
        if (memcmp(KEYWORDS[i].text, s, sz) == 0)
            return KEYWORDS[i].kw;
    }
    return KW_UNKNOWN;
}

static void LexErr(TokenizedCode* tc, size_t line, size_t col, const char* msg) {
    tc->err_cnt++;
    fprintf(stderr, "lexer error at %zu:%zu: %s\n", line, col, msg);
}

// ==============================================================================================================================

void InitTokenizedCode(TokenizedCode* tc) {
    HARD_ASSERT(tc != NULL, NULL_ERROR);

    tc->tokens = NULL;
    tc->len = 0;
    tc->cap = 0;
    tc->line = 1;
    tc->col = 1;
    tc->err_cnt = 0;
}

void FreeTokenizedCode(TokenizedCode* tc) {
    HARD_ASSERT(tc != NULL, NULL_ERROR);
    for (size_t i = 0; i < tc->len; i++)
        AtomFree(&tc->tokens[i].atom);
    
    free(tc->tokens);
    tc->tokens = NULL;
    tc->len = tc->cap = 0;
    tc->line = tc->col = 1;
    tc->err_cnt = 0;
}

// ==============================================================================================================================
static size_t LexOpOrPunct(TokenizedCode* tc, const char* code, size_t len, size_t pos, int* matched);

static size_t LexNumber(TokenizedCode* tc, const char* code, size_t len, size_t pos);

static size_t LexIdentOrKeyword(TokenizedCode* tc, const char* code, size_t len, size_t pos);

static size_t LexComment(TokenizedCode* tc, const char* code, size_t len, size_t pos);

// ==============================================================================================================================

void TokenizeCode(TokenizedCode* tc, const char* code, size_t len) {
    HARD_ASSERT(tc != NULL, NULL_ERROR);
    HARD_ASSERT(code != NULL, NULL_ERROR);

    size_t pos = 0;

    while (pos < len) {
        char c = code[pos];
        switch (c) {
            case ' ':
            case '\t':
                pos++;
                tc->col++;
                break;

            case '\r':
                pos++;
                break;

            case '\n':
                pos++;
                tc->line++;
                tc->col = 1;
                break;
            
            case '(': case ')':
            case '{': case '}':
            case ';': case ',': {
                Token t = MakeToken(ATOM_PUNCT, tc->line, tc->col);
                t.atom.value.punct = c;
                PushToken(tc, t);
                pos++;
                tc->col++;
                break;
            }

            case '+': case '-': case '*': case '/':
            case '=': case '<': case '>':
            case '!': case '&': case '|': {
                int matched = 0;
                pos = LexOpOrPunct(tc, code, len, pos, &matched);
                if (!matched) {
                    char msg[64] = {};
                    snprintf(msg, sizeof(msg),"unexpected character '%c' (0x%02X)", c, (unsigned char)c);
                    LexErr(tc, tc->line, tc->col, msg);
                    pos++;
                    tc->col++;
                }
                break;
            }

            case '@': 
                pos = LexComment(tc, code, len, pos);
                break;

            default:
                if (isdigit(c)) {
                    pos = LexNumber(tc, code, len, pos);
                } else if (isalpha(c) || c == '_') {
                    pos = LexIdentOrKeyword(tc, code, len, pos);
                } else {
                    char msg[64] = {};
                    snprintf(msg, sizeof(msg), "unexpected character '%c' (0x%02X)", c, (unsigned char)c);
                    LexErr(tc, tc->line, tc->col, msg);
                    pos++;
                    tc->col++;
                }
                break;
        }
    }
    PushToken(tc, MakeToken(ATOM_EOF, tc->line, tc->col));
}

// =================================================================================

static size_t LexOpOrPunct(TokenizedCode* tc, const char* code, size_t len, size_t pos, int* matched) {
    char c = code[pos];
    size_t line = tc->line;
    size_t col = tc->col;

    // двухсимвольные операторы
    if (pos + 1 < len) {
        char b = code[pos + 1];
        int op = OP_UNKNOWN;
        if      (c == '=' && b == '=') op = OP_EQ;
        else if (c == '!' && b == '=') op = OP_NE;
        else if (c == '<' && b == '=') op = OP_LE;
        else if (c == '>' && b == '=') op = OP_GE;
        else if (c == '&' && b == '&') op = OP_AND;
        else if (c == '|' && b == '|') op = OP_OR;

        if (op != OP_UNKNOWN) {
            Token t = MakeToken(ATOM_OP, line, col);
            t.atom.value.op_code = op;
            PushToken(tc, t);
            tc->col += 2;
            *matched = 1;
            return pos + 2;
        }
    }

    // односимвольный оператор
    int op = OP_UNKNOWN;
    switch (c) {
        case '+': op = OP_ADD; break;
        case '-': op = OP_SUB; break;
        case '*': op = OP_MUL; break;
        case '/': op = OP_DIV; break;
        case '=': op = OP_ASSIGN; break;
        case '<': op = OP_LT; break;
        case '>': op = OP_GT; break;
    }

    if (op != OP_UNKNOWN) {
        Token t = MakeToken(ATOM_OP, line, col);
        t.atom.value.op_code = op;
        PushToken(tc, t);
        tc->col++;
        *matched = 1;
        return pos + 1;
    }

    *matched = 0;
    return pos;
}

static size_t LexNumber(TokenizedCode* tc, const char* code, size_t len, size_t pos) {
    size_t start = pos;
    size_t line = tc->line;
    size_t col = tc->col;

    while (pos < len && isdigit(code[pos])) pos++;

    if (pos < len && (isalpha(code[pos]) || code[pos] == '_')) {
        LexErr(tc, line, col, "identifier cannot start right after a number");
        while (pos < len && (isalnum(code[pos]) || code[pos] == '_')) pos++;
        tc->col += pos - start;
        return pos;
    }

    errno = 0;
    char* end = NULL;
    long long val = strtoll(code + start, &end, 10);
    if (errno == ERANGE)
        LexErr(tc, line, col, "integer literal out of range for long long");

    Token t = MakeToken(ATOM_NUM, line, col);
    t.atom.value.num = val;
    PushToken(tc, t);

    tc->col += pos - start;
    return pos;
}

static size_t LexIdentOrKeyword(TokenizedCode* tc, const char* code, size_t len, size_t pos) {
    size_t start = pos;
    size_t line = tc->line;
    size_t col = tc->col;

    while (pos < len && (isalnum(code[pos]) || code[pos] == '_')) pos++;
    size_t sz = pos - start;

    int kw = KeywordFromSlice(code + start, sz);
    if (kw != KW_UNKNOWN) {
        Token t = MakeToken(ATOM_KW, line, col);
        t.atom.value.kw = kw;
        PushToken(tc, t);
    } else {
        char* name = (char*)malloc(sz + 1);
        HARD_VERIFY(name != NULL, NULL_MEMORY_ERR);
        memcpy(name, code + start, sz);
        name[sz] = '\0';

        Token t = MakeToken(ATOM_VAR, line, col);
        t.atom.value.var_name = name;
        PushToken(tc, t);
    }

    tc->col += sz;
    return pos;
}

static size_t LexComment(TokenizedCode* tc, const char* code, size_t len, size_t pos) {
    HARD_ASSERT(tc != NULL, NULL_ERROR);
    HARD_ASSERT(code != NULL, NULL_ERROR);
    size_t start_line = tc->line;
    size_t start_col  = tc->col;
    
    pos++;
    tc->col++;

    while (pos < len && code[pos] != '@') {
        if (code[pos] == '\n') {
            tc->line++;
            tc->col = 1;
        } else if (code[pos] == '\r') {
        } else {
            tc->col++;
        }
        pos++;
    }

    if (pos >= len) {
        LexErr(tc, start_line, start_col, "unterminated comment (missing closing '@')");
        return len;
    }

    pos++;
    tc->col++;
    return pos;
}





static const char* AtomKindStr(AtomKind kind) {
    switch (kind) {
        case ATOM_NUM:   return "NUM  ";
        case ATOM_VAR:   return "VAR  ";
        case ATOM_OP:    return "OP   ";
        case ATOM_KW:    return "KW   ";
        case ATOM_PUNCT: return "PUNCT";
        case ATOM_EOF:   return "EOF  ";
        default:         return "?    ";
    }
}

void TokenPrint(const Token* tok, size_t idx, FILE* out) {
    HARD_ASSERT(tok != NULL, NULL_ERROR);
    HARD_ASSERT(out != NULL, NULL_ERROR);

    fprintf(out, "[%3zu] %3zu:%-3zu %s  ", idx, tok->line, tok->col, AtomKindStr(tok->atom.kind));

    switch (tok->atom.kind) {
        case ATOM_NUM:
            fprintf(out, "num = %lld\n", tok->atom.value.num);
            break;
        case ATOM_VAR:
            fprintf(out, "var = \"%s\" (len=%zu)\n",
                    tok->atom.value.var_name ? tok->atom.value.var_name : "(null)",
                    tok->atom.value.var_name ? strlen(tok->atom.value.var_name) : 0);
            break;
        case ATOM_OP:
            fprintf(out, "op  = %2d (%s)\n", tok->atom.value.op_code, OpCodeName(tok->atom.value.op_code));
            break;
        case ATOM_KW:
            fprintf(out, "kw  = %2d (%s)\n", tok->atom.value.kw, KwName(tok->atom.value.kw));
            break;
        case ATOM_PUNCT:
            fprintf(out, "punct = '%c' (0x%02X)\n", tok->atom.value.punct, (unsigned char)tok->atom.value.punct);
            break;
        case ATOM_EOF:
            fprintf(out, "EOF\n");
            break;
        default:
            fprintf(out, "?\n");
            break;
    }
}

void TokenizedCodePrint(const TokenizedCode* tc, FILE* out) {
    #ifndef SPY_DEBUG_TOKENS
        return;
    #endif
    
    HARD_ASSERT(tc != NULL, NULL_ERROR);
    HARD_ASSERT(out != NULL, NULL_ERROR);

    fprintf(out, "=== TokenizedCode: %zu token(s), err_cnt=%d ===\n", tc->len, tc->err_cnt);

    for (size_t i = 0; i < tc->len; i++)
        TokenPrint(&tc->tokens[i], i, out);

    fprintf(out, "=== end (%zu tokens) ===\n", tc->len);
}