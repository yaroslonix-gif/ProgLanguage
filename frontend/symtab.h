#pragma once

#include "base.h"
#include "tree.h"

#define MAX_FUNCS 64

typedef struct {
    char* name;       
    int   slot;
    int   func_id;
    int   use_count;
    size_t decl_line;
    size_t decl_col;
} VarSymbol;

typedef struct {
    VarSymbol* data;
    size_t     count;
    size_t     cap;
    int        func_slot_counter[MAX_FUNCS];
} VarTable;


void VarTableInit(VarTable* vt);
void VarTableFree(VarTable* vt);

int  VarTableFind(const VarTable* vt, const char* name, int func_id);
int  VarTableAdd(VarTable* vt, const char* name, int func_id, size_t line, size_t col);
void VarTableUse(VarTable* vt, const char* name, int func_id, size_t line, size_t col);
void VarTableReportUnused(const VarTable* vt);
void VarTablePrint(const VarTable* vt, FILE* out);
int  VarTableFrameSize(const VarTable* vt, int func_id);
const char* FuncName(int func_id);