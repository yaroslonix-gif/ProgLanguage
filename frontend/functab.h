#pragma once

#include "base.h"
#include "tree.h"

#define MAX_FUNCS 64

typedef struct {
    char*  name;       
    int    arg_count;
    size_t decl_line;
    size_t decl_col;
} FuncEntry;

typedef struct {
    FuncEntry* data;
    size_t     count;
    size_t     cap;
} FuncTable;


void FuncTableInit(FuncTable* ft);
void FuncTableFree(FuncTable* ft);

int  FuncTableAdd(FuncTable* ft, const char* name, size_t line, size_t col);
void FuncTableSetArgCount(FuncTable* ft, int func_id, int argc);
int FuncTableGetId(const FuncTable* ft, const char* name);
const FuncEntry* FuncTableGet(const FuncTable* ft, int func_id);
void FuncTablePrint(const FuncTable* ft, FILE* out);
