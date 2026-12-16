#pragma once

#include "base.h"
#include "tree.h"
#include "symtab.h"
#include "functab.h"
#include <stdarg.h>

typedef struct Codegen_t {
    FILE* out;
    int   label_counter;
    int   error_count;
    int   cur_func_id;
    int   cur_ep_label;
} Codegen;


void CodegenInit(Codegen* cg, FILE* out);
void CodegenDestroy(Codegen* cg);

int GenerateAssembly(Codegen* cg, const Node* root, const VarTable* vt, const FuncTable* ft);
int GenerateAssemblyToFile(const Node* root, const VarTable* vt, const FuncTable* ft, const char* filename);