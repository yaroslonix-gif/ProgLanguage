#pragma once

#include "base.h"
#include "tree.h"
#include "tokenizer.h"
#include "symtab.h"
#include "functab.h"


typedef struct {
    TokenizedCode* tc;
    VarTable* vt;
    FuncTable* ft;
    size_t pos;
    int err_cnt;
    int cur_func_id;
} Parser;

//=============================================================================
void InitParser(Parser* ps, TokenizedCode* tc, VarTable* vt, FuncTable* ft);
void DownloadTreeG(struct bin_tree* tree, const char* filename, VarTable* vt, FuncTable* ft);

//=============================================================================
Node* ParseProgram(Parser* ps);
Node* ParseStatement(Parser* ps);
Node* ParseBlock(Parser* ps);
Node* ParseDecl(Parser* ps);
Node* ParseIf(Parser* ps);
Node* ParseWhile(Parser* ps);
Node* ParsePrint(Parser* ps);
Node* ParseInput(Parser* ps);
Node* ParseAssign(Parser* ps);

Node* ParseFuncDecl(Parser* ps);
Node* ParseReturn(Parser* ps);
Node* ParseCallStmt(Parser* ps);
Node* ParesArgList(Parser* ps);


//=============================================================================
Node* ParseExpr(Parser* ps);
Node* ParseLogicalOr(Parser* ps);
Node* ParseLogicalAnd(Parser* ps);
Node* ParseEquality(Parser* ps);
Node* ParseRelational(Parser* ps);
Node* ParseAdditive(Parser* ps);
Node* ParseMultiply(Parser* ps);
Node* ParseUnary(Parser* ps);
Node* ParseSqrt(Parser* ps);
Node* ParsePrimary(Parser* ps);

//=============================================================================
void SyntaxError(Parser* ps, const char* msg);