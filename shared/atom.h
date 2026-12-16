#pragma once

#include "base.h"

typedef enum {
    ATOM_UNKNOWN = 0,
    ATOM_NUM,      // целый литерал
    ATOM_VAR,      // имя переменной (leaf)
    ATOM_OP,       // оператор: + - * / = < > <= >= == != && ||
    ATOM_KW,       // ключевое слово: if, while, int, else
    ATOM_PUNCT,    // пунктуация: ( ) { } ; ,
    ATOM_EOF,
} AtomKind;

enum OpCode {
    OP_UNKNOWN = 0,
    OP_ADD,   // +
    OP_SUB,   // -
    OP_MUL,   // *
    OP_DIV,   // /
    OP_ASSIGN,// =
    OP_LT,    // <
    OP_GT,    // >
    OP_LE,    // <=
    OP_GE,    // >=
    OP_EQ,    // ==
    OP_NE,    // !=
    OP_AND,   // &&
    OP_OR,    // ||
    OP_SQRT,  // sqrt
};

enum KeywordCode {
    KW_UNKNOWN = 0,
    KW_IF,
    KW_WHILE,
    KW_INT,
    KW_ELSE,
    KW_PRINT,
    KW_INPUT,
    KW_RETURN,
    KW_FUNC,
    KW_CALL,
    KW_SQRT,
};

typedef struct {
    AtomKind kind;
    union {
        long long num;      // ATOM_NUM
        char*     var_name; // ATOM_VAR
        int       op_code;  // ATOM_OP
        int       kw;       // ATOM_KW
        char      punct;    // ATOM_PUNCT
    } value;
} Atom;

Atom  AtomMakeNum(long long v);
Atom  AtomMakeVar(const char* name);
Atom  AtomMakeOp(int op_code);
Atom  AtomMakeKw(int kw);
Atom  AtomMakePunct(char c);
Atom  AtomMakeEof(void);

Atom  AtomClone(const Atom* a);
void  AtomFree(Atom* a);

const char* OpCodeName(int op);